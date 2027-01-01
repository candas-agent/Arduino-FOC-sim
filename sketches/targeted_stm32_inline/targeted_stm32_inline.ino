// Targeted test of analogRead() on STM32 (suite/targeted.py, docs/targeted.md): the in-line current sense, which reads its
// pins with it, and what it does to a low-side current sense on the same processor. The library, the analogRead() of the
// STM32 Arduino core and the drivers of ST run as they are on the simulated registers of sim/stm32/board/mcu.cpp.
// The currents are given (no motor). An in-line amplifier shows the current of its phase all the time, a low-side one only
// while the low side conducts.
//   use: 0 in-line, 1 in-line on two motors, 2 low-side and a pin read with analogRead(), 3 low-side and MagneticSensorAnalog,
//        4 low-side on a motor and in-line on another, 5 in-line and _readRegularADCVoltage(),
//        6 low-side on a processor for which the library has none (F0, G0, F3): init() must refuse
// Every check runs:  CHECK <ok|FAIL> <name> [<board>] | <detail>
#include <SimpleFOC.h>
#include <stdarg.h>
#include "sim_truth.h"
#if !defined(STM32F0xx) && !defined(STM32G0xx) && !defined(STM32F3xx)
#include "current_sense/hardware_specific/stm32/stm32_adc_utils.h"
#endif
#ifdef STM32F0xx
#define BOARD "F072"
#elif defined(STM32G0xx)
#define BOARD "G071"
#elif defined(STM32F1xx)
#define BOARD "F103"
#elif defined(STM32F4xx)
#define BOARD "F446"
#elif defined(STM32F7xx)
#define BOARD "F746"
#elif defined(STM32L4xx)
#define BOARD "L476"
#elif defined(STM32H723xx)
#define BOARD "H723"
#elif defined(STM32H7xx)
#define BOARD "H743"
#else
#define BOARD "G431"
#endif
#include "other_chips.h"

static const int PWM_PINS[2][3] = {{PA8, PA9, PA10}, {PB6, PB7, PB8}};  // TIM1, TIM4
#if defined(STM32G4xx) || defined(STM32G0xx) || defined(STM32F0xx)
static const int SENSE[2][3] = {{PA0, PA1, PA2}, {PA4, PA5, PA6}}, OTHER = PA3;
#elif defined(STM32F103xB)
static const int SENSE[2][3] = {{PA1, PA2, PA3}, {PA5, PA6, PA7}}, OTHER = PA4;
#elif defined(STM32H7xx)
static const int SENSE[2][3] = {{PC0, PC1, PA3}, {PA4, PA5, PA7}}, OTHER = PC4;
#else
static const int SENSE[2][3] = {{PC0, PC1, PC2}, {PA1, PA2, PA3}}, OTHER = PC3;
#endif

static const char* step = "starts";
static void check(bool ok, const char* name, const char* fmt, ...) {
  char detail[400], line[600];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s [%s] | %s", ok ? "ok" : "FAIL", name, BOARD, detail);
  Serial.println(line);
}
static void onError(const char* text, int value) {
  check(false, step, "the program stops for ever in the error handler of the core: %s (%d)", text, value);
  sim_end();
}

// ---------------------------------------------------------------- what is wired to the ADC
static const double T = 1 / 25000.0, MID = 1.65, VOLT_PER_A = 0.05, LSB10 = 3.3 / 1024, OTHER_V = 1.0;
static double current[2][3];
static bool low_side[2];
static double other = OTHER_V;
static double analog(int adc, int channel, double t) {
  const PinName pin = simAdcPin(adc, channel);
  if (pin == digitalPinToPinName(OTHER)) return other;
  for (int m = 0; m < 2; m++)
    for (int k = 0; k < 3; k++)
      if (pin == digitalPinToPinName(SENSE[m][k]))
        return MID + (low_side[m] && simPinHigh(digitalPinToPinName(PWM_PINS[m][k]), t) ? 0 : current[m][k] * VOLT_PER_A);
  return 0;
}

// ---------------------------------------------------------------- the program
static BLDCDriver3PWM* driver[2];
static CurrentSense* sense[2];
static bool start(int m, bool low) {
  driver[m] = new BLDCDriver3PWM(PWM_PINS[m][0], PWM_PINS[m][1], PWM_PINS[m][2]);
  driver[m]->voltage_power_supply = 12;
  driver[m]->pwm_frequency = 25000;
  low_side[m] = low;
  if (low) sense[m] = new LowsideCurrentSense((float)VOLT_PER_A, 1, SENSE[m][0], SENSE[m][1], SENSE[m][2]);
  else sense[m] = new InlineCurrentSense((float)VOLT_PER_A, 1, SENSE[m][0], SENSE[m][1], SENSE[m][2]);
  const bool ok = driver[m]->init();
  sense[m]->linkDriver(driver[m]);
  driver[m]->enable();
  const bool ok2 = sense[m]->init();
  driver[m]->setPwm(4, 6, 5);
  check(ok && ok2, "starts", "%s current sense of motor %d: driver.init() %s, current_sense.init() %s", low ? "low-side" : "in-line", m + 1,
        ok ? "right" : "failed", ok2 ? "right" : "failed");
  return ok && ok2;
}
static void waitS(double s) { delayMicroseconds((unsigned)(s * 1e6 + 0.5)); }
static const double SETS[4][3] = {{4, -9, 5}, {-12, 3, 9}, {7.5, 7.5, -15}, {0.5, -20, 19.5}};
// largest error of getPhaseCurrents() over the sets of currents [A]; prepare: what the program does before each reading
static void follow(int motors, const char* name, void (*before)() = nullptr) {
  double worst = 0, got = 0, truth = 0;
  int wm = 0, wk = 0;
  for (int s = 0; s < 4; s++) {
    for (int m = 0; m < motors; m++) for (int k = 0; k < 3; k++) current[m][k] = SETS[(s + m) % 4][k];
    waitS(4 * T);
    for (int n = 0; n < 5; n++) {
      if (before) before();
      waitS((3 + 0.37 * n) * T);
      for (int m = 0; m < motors; m++) {
        const PhaseCurrent_s c = sense[m]->getPhaseCurrents();
        const double v[3] = {c.a, c.b, c.c};
        for (int k = 0; k < 3; k++)
          if (!(fabs(v[k] - current[m][k]) <= fabs(worst))) { worst = v[k] - current[m][k]; wm = m; wk = k; got = v[k]; truth = current[m][k]; }
      }
    }
  }
  const double tol = 2.5 * LSB10 / VOLT_PER_A;  // two and a half steps of 10 bits: the reading and the zero are both rounded
  check(fabs(worst) <= tol, name, "largest error %.2f A: phase %c of motor %d, %.2f A read for %.2f A (tolerance %.2f)", worst, 'A' + wk, wm + 1, got, truth, tol);
}
static void zero(int m) {
  const float o[3] = {sense[m]->offset_ia, sense[m]->offset_ib, sense[m]->offset_ic};
  double w = 0;
  for (int k = 0; k < 3; k++) if (fabs(o[k] - MID) > fabs(w)) w = o[k] - MID;
  check(fabs(w) < 1.5 * LSB10, "zero", "zero of the calibration of motor %d off by %.2f steps of 10 bits", m + 1, w / LSB10);
}
static double g_seen = 0;
static int g_wrong = 0;
static void readOther() {
  g_seen = analogRead(OTHER) * 3.3 / 1024;
  if (fabs(g_seen - other) > 2 * LSB10) g_wrong++;
}
static void readRegular() {
#if !defined(STM32F0xx) && !defined(STM32G0xx) && !defined(STM32F3xx)
  g_seen = _readRegularADCVoltage(OTHER);
#endif
  if (fabs(g_seen - other) > 2 * LSB10) g_wrong++;
}
static MagneticSensorAnalog* magnet;
static double g_angle_err = 0;
static void readMagnet() {
  other = fmod(other + 0.31, 3.3);
  magnet->update();
  const double e = magnet->getMechanicalAngle() - other / 3.3 * _2PI;
  if (fabs(e) > fabs(g_angle_err)) g_angle_err = e;
}
static void duration() {  // one reading of the three phases, and the time between the samples of the first and the last
  sim_samples.clear();
  const double t0 = simMcuTime();
  sense[0]->getPhaseCurrents();
  const double t = simMcuTime() - t0;
  const size_t n = sim_samples.size();
  check(n == 3, "duration", "noted: getPhaseCurrents() takes %.1f us, %.1f us between the instants of the first and the last phase (%d conversions)",
        t * 1e6, n > 1 ? (sim_samples[n - 1].t1 - sim_samples[0].t1) * 1e6 : 0.0, (int)n);
}

void setup() {
  SimpleFOCDebug::enable(&Serial);
  sim_analog = analog;
  sim_on_error = onError;
  sim_adc_no_clock_ok = true;  // what it does to the currents is checked here
  const int use = (int)sim_cfg("use", 0);
  if (use == 0) {
    if (!start(0, false)) return;
    zero(0);
    follow(1, "currents");
    duration();
    step = "other pin";
    follow(1, "currents, other pin read", readOther);
    check(!g_wrong, "other pin", "1.0 V on another pin read with analogRead() between the currents: %d of 20 readings wrong, last one %.3f V", g_wrong, g_seen);
    step = "currents after analogReadResolution(12)";
    analogReadResolution(12);  // a program that wants its battery voltage on 12 bits
    follow(1, step);
  } else if (use == 1) {
    if (!start(0, false) || !start(1, false)) return;
    zero(0); zero(1);
    follow(2, "currents");
  } else if (use == 2) {
    if (!start(0, true)) return;
    follow(1, "currents");
    step = "currents after analogRead()";
    readOther();
    check(!g_wrong, "other pin", "1.0 V on another pin, read with analogRead(): %.3f V", g_seen);
    follow(1, step);
  } else if (use == 3) {
    if (!start(0, true)) return;
    follow(1, "currents");
    step = "currents with MagneticSensorAnalog";
    magnet = new MagneticSensorAnalog(OTHER, 0, 1023);
    magnet->init();
    follow(1, step, readMagnet);
    check(fabs(g_angle_err) < 0.02, "angle", "angle of MagneticSensorAnalog: largest error %.3f rad", g_angle_err);
  } else if (use == 4) {
    if (!start(0, true)) return;
    follow(1, "currents, low-side alone");
    step = "currents, low-side and in-line";
    if (!start(1, false)) return;
    zero(1);
    follow(2, step);
  } else if (use == 6) {
    static BLDCDriver3PWM d(PWM_PINS[0][0], PWM_PINS[0][1], PWM_PINS[0][2]);
    static LowsideCurrentSense cs((float)VOLT_PER_A, 1, SENSE[0][0], SENSE[0][1], SENSE[0][2]);
    d.voltage_power_supply = 12;
    const bool ok = d.init();
    cs.linkDriver(&d);
    const bool ok2 = cs.init();
    check(ok && !ok2, "starts, no low-side sense", "driver.init() %s, current_sense.init() %s: it must refuse", ok ? "right" : "failed", ok2 ? "right" : "refuses");
  } else {
    if (!start(0, false)) return;
    follow(1, "currents");
    step = "other pin";
    readRegular();
    check(!g_wrong, "other pin", "1.0 V on another pin, read with _readRegularADCVoltage(): %.3f V", g_seen);
    g_wrong = 0;
    follow(1, "currents, other pin read", readRegular);
    check(!g_wrong, "other pin, read again", "1.0 V on another pin, read with _readRegularADCVoltage() between the currents: %d of 20 readings wrong, last one %.3f V",
          g_wrong, g_seen);
  }
}
void loop() {
  Serial.println("DONE");
  sim_end();
}
