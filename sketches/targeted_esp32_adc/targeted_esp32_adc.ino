// Targeted test of the current sense of the library on the ESP32 (suite/targeted.py, docs/targeted.md): src/current_sense/
// hardware_specific/esp32, its PWM code and the drivers of Espressif run as they are on the simulated registers of sim/esp32/mcu.cpp.
// The currents are given (no motor). An in-line amplifier shows the current of its phase all the time, a low-side one only while the
// low side conducts.
//   use: number of a line of USES
// Every check runs:  CHECK <ok|FAIL> <name> [<board>] | <detail>
#include <SimpleFOC.h>
#include <stdarg.h>
#include "sim_truth.h"
#if defined(SIM_ESP32S3)
#define SIM_BOARD_NAME "ESP32-S3"
static const int PWM_PINS[2][6] = {{4, 5, 6, 7, 15, 16}, {17, 18, 21, 38, 39, 40}}, SENSE[2][3] = {{1, 2, 3}, {8, 9, 11}}, OTHER = 10, OTHER2 = 12, ENC_A = 41, ENC_B = 42;
#elif defined(SIM_ESP32C3)  // five inputs on its ADC1; the sixth one is on the ADC2
#define SIM_BOARD_NAME "ESP32-C3"
static const int PWM_PINS[2][6] = {{6, 7, 10, 18, 19, 20}, {18, 19, 20, -1, -1, -1}}, OTHER = 4, OTHER2 = 5, ENC_A = 8, ENC_B = 9;
static int SENSE[2][3] = {{0, 1, 2}, {3, -1, -1}};
#elif defined(SIM_ESP32C6)
#define SIM_BOARD_NAME "ESP32-C6"
static const int PWM_PINS[2][6] = {{18, 19, 20, 21, 22, 23}, {21, 22, 23, -1, -1, -1}}, SENSE[2][3] = {{0, 1, 2}, {3, 4, 5}}, OTHER = 6, OTHER2 = -1, ENC_A = 10, ENC_B = 11;
#else
#define SIM_BOARD_NAME "ESP32"
static const int PWM_PINS[2][6] = {{16, 17, 18, 19, 21, 22}, {23, 13, 12, 14, 5, 2}}, SENSE[2][3] = {{36, 39, 34}, {35, 32, 25}}, OTHER = 33, OTHER2 = 26, ENC_A = 27, ENC_B = 4;
#endif
#ifdef SIMPLEFOC_ESP32_USELEDC
#define BOARD SIM_BOARD_NAME ", LEDC"
#elif defined(SIMPLEFOC_ESP32_HW_DEADTIME)
#define BOARD SIM_BOARD_NAME ", dead time by the program"
#else
#define BOARD SIM_BOARD_NAME
#endif

static void check(bool ok, const char* name, const char* fmt, ...) {
  char detail[400], line[600];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s [%s] | %s", ok ? "ok" : "FAIL", name, BOARD, detail);
  Serial.println(line);
}

// ---------------------------------------------------------------- what the program is
enum Other { NOTHING, READ, READ_ADC2, SENSOR, ENCODER };  // what it does with another analog pin
struct Motor { bool low_side; int pwm; long f; };  // number of PWM outputs (3 or 6), frequency [Hz]
struct Use { const char* name; Motor m[2]; Other other; };
static const Use USES[] = {
    {"in-line", {{false, 3, 25000}}, NOTHING},
    {"two in-line", {{false, 3, 25000}, {false, 3, 25000}}, NOTHING},
    {"low-side, 10 kHz", {{true, 3, 10000}}, NOTHING},
    {"low-side, 25 kHz", {{true, 3, 25000}}, NOTHING},
    {"low-side, 50 kHz", {{true, 3, 50000}}, NOTHING},
    {"low-side with 6PWM", {{true, 6, 25000}}, NOTHING},
    {"two low-side", {{true, 3, 25000}, {true, 3, 25000}}, NOTHING},
    {"low-side and in-line", {{true, 3, 25000}, {false, 3, 25000}}, NOTHING},
    {"low-side and a pin read", {{true, 3, 25000}}, READ},
    {"low-side and a pin of the ADC2 read", {{true, 3, 25000}}, READ_ADC2},
    {"low-side and an analog sensor", {{true, 3, 25000}}, SENSOR},
    {"low-side and an encoder", {{true, 3, 25000}}, ENCODER},
    {"low-side at 10 kHz and a pin read", {{true, 3, 10000}}, READ},
    {"in-line, phase C on the ADC2", {{false, 3, 25000}}, NOTHING},
    {"low-side at 10 kHz and an encoder", {{true, 3, 10000}}, ENCODER},
};
static const Use* use;
static int motors;

// ---------------------------------------------------------------- what is wired to the ADC
static const double MID = 1.65, VOLT_PER_A = 0.05, LSB = 3.3 / 4095;
static double current[2][3], other = 1.0;
static bool lowSideOn(int m, int k) { return use->m[m].pwm == 6 ? simPinHigh(PWM_PINS[m][2 * k + 1]) : !simPinHigh(PWM_PINS[m][k]); }
static double analog(int pin, double) {
  if (pin == OTHER || pin == OTHER2) return other;
  for (int m = 0; m < 2; m++)
    for (int k = 0; k < 3; k++)
      if (pin == SENSE[m][k]) return MID + (use->m[m].low_side && !lowSideOn(m, k) ? 0 : current[m][k] * VOLT_PER_A);
  return 0;
}

// ---------------------------------------------------------------- the program
static BLDCDriver* driver[2];
static CurrentSense* sense[2];
static bool start(int m) {
  const Motor& x = use->m[m];
#ifdef SIM_ESP32C3
  const bool adc2 = use == &USES[13];
  if (adc2) SENSE[0][2] = OTHER2;
#endif
  const int* p = PWM_PINS[m];
  if (x.pwm == 6) driver[m] = new BLDCDriver6PWM(p[0], p[1], p[2], p[3], p[4], p[5]);
  else driver[m] = new BLDCDriver3PWM(p[0], p[1], p[2]);
  driver[m]->voltage_power_supply = 12;
  driver[m]->pwm_frequency = x.f;
  if (x.low_side) sense[m] = new LowsideCurrentSense((float)VOLT_PER_A, 1, SENSE[m][0], SENSE[m][1], SENSE[m][2]);
  else sense[m] = new InlineCurrentSense((float)VOLT_PER_A, 1, SENSE[m][0], SENSE[m][1], SENSE[m][2]);
  if (m) delayMicroseconds((unsigned)sim_cfg("wait_us", 0));  // moves the PWM periods of the second motor against those of the first
  const bool ok = driver[m]->init();
  sense[m]->linkDriver(driver[m]);
  if (ok) driver[m]->enable();
  const bool ok2 = ok && sense[m]->init();
  if (ok) driver[m]->setPwm(4.8, 7.2, 6);
#ifdef SIM_LEDC
  if (x.low_side) {  // the library has none with this peripheral
    check(ok && !ok2, "refused", "low-side current sense, which the library does not have with LEDC: driver.init() %s, current_sense.init() %s", ok ? "right" : "failed",
          ok2 ? "says it is right" : "refuses");
    return false;
  }
#endif
#ifdef SIM_ESP32C3
  if (adc2 && !ok2) {
    check(ok, "refused", "the driver of Espressif does not read the ADC2 of this chip: current_sense.init() refuses");
    return false;
  }
#endif
#ifdef SIM_ESP32C6
  if (m && use->m[0].low_side) {  // six comparators in all: three phases and the instant of the reading, two are left
    check(!ok, "refused", "no room for a second motor on this chip next to a low-side current sense: driver.init() %s", ok ? "says it is right" : "refuses");
    return false;
  }
#endif
  check(ok && ok2, "starts", "%s current sense of motor %d: driver.init() %s, current_sense.init() %s", x.low_side ? "low-side" : "in-line", m + 1, ok ? "right" : "failed",
        ok2 ? "right" : "failed");
  return ok && ok2;
}
static void waitS(double s) { delayMicroseconds((unsigned)(s * 1e6 + 0.5)); }
static const double SETS[4][3] = {{4, -9, 5}, {-12, 3, 9}, {7.5, 7.5, -15}, {0.5, -20, 19.5}};
static void follow(const char* name, void (*between)() = nullptr) {  // largest error of getPhaseCurrents() over the sets of currents
  double worst = 0, got = 0, truth = 0;
  int wm = 0, wk = 0;
  for (int s = 0; s < 4; s++) {
    for (int m = 0; m < motors; m++) for (int k = 0; k < 3; k++) current[m][k] = SETS[(s + m) % 4][k];
    for (int n = 0; n < 5; n++) {
      if (between) for (int i = 0; i < 20; i++) between();
      waitS((n ? 3 + 0.37 * n : 5) / use->m[0].f);  // each phase is read again every third period
      for (int m = 0; m < motors; m++) {
        const PhaseCurrent_s c = sense[m]->getPhaseCurrents();
        const double v[3] = {c.a, c.b, c.c};
        for (int k = 0; k < 3; k++)
          if (!(fabs(v[k] - current[m][k]) <= fabs(worst))) { worst = v[k] - current[m][k]; wm = m; wk = k; got = v[k]; truth = current[m][k]; }
      }
    }
  }
  const double tol = 2.5 * LSB / VOLT_PER_A;  // two and a half steps: the reading and the zero are both rounded
  check(fabs(worst) <= tol, name, "largest error %.2f A: phase %c of motor %d, %.2f A read for %.2f A (tolerance %.2f)", worst, 'A' + wk, wm + 1, got, truth, tol);
}
static void zero(int m) {
  const float o[3] = {sense[m]->offset_ia, sense[m]->offset_ib, sense[m]->offset_ic};
  double w = 0;
  for (int k = 0; k < 3; k++) if (fabs(o[k] - MID) > fabs(w)) w = o[k] - MID;
  check(fabs(w) < 1.5 * LSB, "zero", "zero of the calibration of motor %d off by %.2f steps of the ADC", m + 1, w / LSB);
}
// where the samples of a low-side current sense fall, and what its interrupts cost
static void instants(int m) {
  sim_samples.clear();
  const double T = 1.0 / use->m[m].f, t0 = simMcuTime(), isr = simIsrTime();
  // the middle of the time when the low side of phase A conducts, once
  double from = -1, to = -1;
  for (double t = t0; to < 0 && t < t0 + 4 * T; t = simMcuTime()) {
    simAdvance(fmax(simPinNext() - t, 1e-9));
    const bool on = lowSideOn(m, 0);
    if (on && from < 0 && simMcuTime() > t0 + T) from = simMcuTime();
    if (!on && from >= 0) to = simMcuTime();
  }
  simAdvance(t0 + 60 * T - simMcuTime());
  if (from < 0 || to < 0) { check(false, "instant", "the low side of motor %d never conducts", m + 1); return; }
  int n = 0, count[3] = {0, 0, 0};
  double early = 1, late = -1;
  for (const SimSample& x : sim_samples)
    for (int k = 0; k < 3; k++) if (x.pin == SENSE[m][k]) {
      const double e = fmod(x.t1 - (from + to) / 2 + 100.5 * T, T) - 0.5 * T;
      early = fmin(early, e); late = fmax(late, e);
      n++; count[k]++;
    }
  check(n >= 58 && count[0] >= 19 && count[1] >= 19 && count[2] >= 19, "one phase per period", "%d samples in 60 periods: %d, %d, %d for the phases", n, count[0], count[1], count[2]);
  if (n) check(true, "instant", "noted: sampled %.1f to %.1f us from the middle of the time when the low side conducts; interrupts take %.0f %% of the processor",
        early * 1e6, late * 1e6, 100 * (simIsrTime() - isr) / (60 * T));
}
static double g_seen = 0;
static int g_wrong = 0;
static void readPin() {
  const int pin = use->other == READ_ADC2 ? OTHER2 : OTHER;
  g_seen = analogRead(pin) * 3.3 / 4095;
  if (fabs(g_seen - other) > 2 * LSB) g_wrong++;
}
// the same, the currents read at once after the pin, as a program does that reads a potentiometer in loop()
static void rightAfter() {
  const double tol = 2.5 * LSB / VOLT_PER_A;
  for (int k = 0; k < 3; k++) current[0][k] = SETS[0][k];
  waitS(5.0 / use->m[0].f);
  int wrong = 0;
  double worst = 0;
  for (int n = 0; n < 300; n++) {
    waitS(7.3e-6 * (n % 14));
    readPin();
    const PhaseCurrent_s c = sense[0]->getPhaseCurrents();
    const double e[3] = {c.a - current[0][0], c.b - current[0][1], c.c - current[0][2]};
    bool bad = false;
    for (double x : e) { bad |= fabs(x) > tol; if (fabs(x) > fabs(worst)) worst = x; }
    wrong += bad;
  }
  check(!wrong, "currents right after the pin", "%d of 300 readings wrong, largest error %.1f A", wrong, worst);
}
static MagneticSensorAnalog* magnet;
static double g_angle_err = 0;
static void readMagnet() {
  other = fmod(other + 0.31, 3.3);
  magnet->update();
  const double e = magnet->getMechanicalAngle() - other / 3.3 * _2PI;
  if (fabs(e) > fabs(g_angle_err)) g_angle_err = e;
}

// an encoder of 2048 pulses turns for 50 ms, then stops: the angle that the library finds
static Encoder encoder(ENC_A, ENC_B, 2048);
static void doA() { encoder.handleA(); }
static void doB() { encoder.handleB(); }
static void turn(double rpm) {
  static long edges = 0;  // of the two pins, since the start
  const double each = 60 / rpm / (4 * 2048), t0 = simMcuTime() + 1e-3;
  const long n = lround(0.05 / each);
  for (long k = 0; k < n; k++, edges++) simPinAt(edges & 1 ? ENC_B : ENC_A, t0 + k * each, !(edges & 2));
  waitS(0.055);
  encoder.update();
  const double e = encoder.getAngle() - edges / (4 * 2048.0) * _2PI;
  check(fabs(e) < 0.01, "encoder", "2048 pulses per turn, %.0f rpm, an edge each %.1f us: angle %.3f rad off after %.2f turns", rpm, each * 1e6, e, edges / (4 * 2048.0));
}

void setup() {
  SimpleFOCDebug::enable(&Serial);
  sim_analog = analog;
  use = &USES[(int)sim_cfg("use", 0)];
  for (; motors < 2 && use->m[motors].pwm; motors++) if (!start(motors)) return;
  for (int m = 0; m < motors; m++) zero(m);
  follow("currents");
  if (use->m[0].low_side) for (int m = 0; m < motors; m++) if (use->m[m].low_side) instants(m);
  if (!use->m[0].low_side) {
    const double t0 = simMcuTime();
    sim_samples.clear();
    sense[0]->getPhaseCurrents();
    check(sim_samples.size() == 3, "duration", "noted: getPhaseCurrents() takes %.1f us", (simMcuTime() - t0) * 1e6);
    use->m[1].pwm ? (void)0 : follow("currents, another pin read", readPin);
    check(!g_wrong, "other pin", "1.0 V on another pin read with analogRead() between the currents: %d readings wrong, last one %.3f V", g_wrong, g_seen);
  }
  if (use->other == READ || use->other == READ_ADC2) {
    follow("currents, another pin read", readPin);
    check(!g_wrong, "other pin", "1.0 V on another pin read with analogRead() between the currents: %d of 400 readings wrong, last one %.3f V", g_wrong, g_seen);
    if (use->m[0].f == 10000) rightAfter();
  } else if (use->other == ENCODER) {
    encoder.init();
    encoder.enableInterrupts(doA, doB);
    turn(300);
    turn(720);
  } else if (use->other == SENSOR) {
    magnet = new MagneticSensorAnalog(OTHER, 0, 4095);
    magnet->init();
    follow("currents, analog sensor read", readMagnet);
    check(fabs(g_angle_err) < 0.01, "angle", "MagneticSensorAnalog read between the currents: largest error %.3f rad", g_angle_err);
  }
}
void loop() {
  Serial.println("DONE");
  sim_end();
}
