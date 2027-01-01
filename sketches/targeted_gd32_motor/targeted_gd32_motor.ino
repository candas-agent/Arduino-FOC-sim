// Targeted test of the motor control on a GD32F130 (suite/targeted.py, docs/gd32.md): the library, the GD32 Arduino core and the
// peripheral library of GigaDevice run as they are on the simulated registers of sim/stm32/board (sim/gd32/chip.h). Pins: those of
// the split hoverboard. The currents are given (no motor); an amplifier shows the current of a phase only while its low side conducts.
//   use: 0 6PWM outputs, 1 low-side current sense, 2 the same and the analogRead() of the core, 3 analog sensor alone,
//        4 in-line current sense (analogRead() of the core), 5 3PWM outputs (analogWrite() of the core),
//        6 the emergency stop pin, in a library built with TIMER_BLDC_EMERGENCY_SHUTDOWN_PIN
// 0 to 2 and 6 need the GD32 code of the library. Every check runs:  CHECK <ok|FAIL> <name> [<board>] | <detail>
#include <SimpleFOC.h>
#include "../targeted_stm32_sensors/signals.h"
#ifdef SIMPLEFOC_GD32_ADC_INTERRUPT
#define MODE ", ADC interrupt"
#else
#define MODE ""
#endif

float _readRegularADCVoltage(const int pin) __attribute__((weak));  // not in every version of the library
static const int HIGH_PINS[3] = {PA10, PA9, PA8}, LOW_PINS[3] = {PB15, PB14, PB13};
static const int SENSE[3] = {PB1, PB0, PA0}, OTHER[2] = {PA4, PA5};
static const double PWM = 16000, T = 1 / PWM, LSB = 3.3 / 4096, VOLT_PER_A = 0.02, MID = 1.65, OTHER_V[2] = {1.0, 2.2};
static double current[3];
static int inline_sense = 0;  // the shunts are in the wires of the motor: seen all the time
static bool lowOn(int k, double t) { return simPinHigh(digitalPinToPinName(LOW_PINS[k]), t); }
static bool highOn(int k, double t) { return simPinHigh(digitalPinToPinName(HIGH_PINS[k]), t); }
static double analog(int adc, int channel, double t) {
  const PinName pin = simAdcPin(adc, channel);
  for (int k = 0; k < 3; k++) if (pin == digitalPinToPinName(SENSE[k])) return MID + (inline_sense || lowOn(k, t) ? current[k] * VOLT_PER_A : 0);
  for (int k = 0; k < 2; k++) if (pin == digitalPinToPinName(OTHER[k])) return OTHER_V[k];
  return 0;
}
static void waitS(double s) { delayMicroseconds((unsigned)(s * 1e6 + 0.5)); }
static float value(const PhaseCurrent_s& c, int k) { return k == 0 ? c.a : k == 1 ? c.b : c.c; }

// ---------------------------------------------------------------- outputs
struct Seen { double high, low, both, gap; };  // parts of the period; shortest time with both sides off between the two [s]
static Seen look(int k) {
  waitS(4 * T);
  const double end = simMcuTime() - 1e-6, step = 1 / 72e6;
  Seen s = {0, 0, 0, 1};
  int n = 0, last = 0;
  double off = -1;
  for (double t = end - T; t < end; t += step, n++) {
    const bool h = highOn(k, t), l = lowOn(k, t);
    s.high += h; s.low += l; s.both += h && l;
    const int now = h ? 1 : l ? 2 : 0;
    if (now == 0) { if (last && off < 0) off = t; }
    else {
      if (last && now != last) s.gap = std::min(s.gap, off < 0 ? 0 : t - off);
      last = now; off = -1;
    }
  }
  s.high /= n; s.low /= n; s.both /= n;
  return s;
}
static void outputs() {
  const float dead = 0.02;
  BLDCDriver6PWM d(HIGH_PINS[0], LOW_PINS[0], HIGH_PINS[1], LOW_PINS[1], HIGH_PINS[2], LOW_PINS[2]);
  d.voltage_power_supply = 12; d.voltage_limit = 12; d.pwm_frequency = (long)PWM; d.dead_zone = dead;
  check(d.init(), "starts", "driver.init()");
  double on = 0;
  for (int k = 0; k < 3; k++) { const Seen s = look(k); on = std::max(on, std::max(s.high, s.low)); }
  check(on == 0, "all off after init", "a transistor is on for %.3f of the period before enable()", on);
  d.enable();
  double worst = 0, both = 0, gap = 1, gap_max = 0;
  for (const double x : {0.0, 0.1, 0.37, 0.5, 0.8, 0.95, 1.0}) {
    const double duty[3] = {x, 1 - x, 0.5};
    d.setPwm(duty[0] * 12, duty[1] * 12, duty[2] * 12);
    for (int k = 0; k < 3; k++) {
      const Seen s = look(k);
      // half of each dead time counts for the high side: the mean voltage without current
      const double mean = s.high + (1 - s.high - s.low) / 2;
      if (fabs(mean - duty[k]) > fabs(worst)) worst = mean - duty[k];
      both = std::max(both, s.both);
      if (s.gap < 1) { gap = std::min(gap, s.gap); gap_max = std::max(gap_max, s.gap); }
    }
  }
  check(fabs(worst) < 0.003, "duty", "largest error of the mean voltage %.4f of the supply", worst);
  check(both == 0, "both sides", "both on for %.4f of the period at the most", both);
  const double asked = dead * T;
  check(fabs(gap - asked) < 40e-9 && fabs(gap_max - asked) < 40e-9, "dead time", "%.0f to %.0f ns for %.0f ns asked", gap * 1e9, gap_max * 1e9, asked * 1e9);
  double f = 0;
  { int n = 0; const double t1 = simMcuTime() - 1e-6; bool b = highOn(2, t1 - 20 * T); for (double t = t1 - 20 * T; t < t1; t += 0.1e-6) { const bool h = highOn(2, t); n += h && !b; b = h; } f = n / (20 * T); }
  check(fabs(f - PWM) < 0.06 * PWM, "frequency", "%.0f Hz for %.0f Hz asked", f, PWM);
  const PhaseState on_ = PhaseState::PHASE_ON;
  const struct { PhaseState s; const char* name; bool h, l; } states[3] = {
      {PhaseState::PHASE_OFF, "off", false, false}, {PhaseState::PHASE_HI, "high side only", true, false}, {PhaseState::PHASE_LO, "low side only", false, true}};
  int wrong = 0;
  char text[200] = "";
  for (const auto& x : states)
    for (int k = 0; k < 3; k++) {
      d.setPhaseState(k == 0 ? x.s : on_, k == 1 ? x.s : on_, k == 2 ? x.s : on_);
      d.setPwm(6, 6, 6);
      for (int j = 0; j < 3; j++) {
        const Seen s = look(j);
        const bool h = s.high > 0.4, l = s.low > 0.4, ok = j == k ? h == x.h && l == x.l && (x.h || s.high == 0) && (x.l || s.low == 0) : h && l;
        if (!ok && !wrong++) snprintf(text, sizeof text, "; first: phase %c, %s: phase %c has %.2f / %.2f", 'A' + k, x.name, 'A' + j, s.high, s.low);
      }
    }
  check(!wrong, "phase states", "off, high side only, low side only on each phase in turn: %d wrong%s", wrong, text);
  d.setPhaseState(on_, on_, on_);
  d.setPwm(6, 6, 6);
  d.disable();
  on = 0;
  for (int k = 0; k < 3; k++) { const Seen s = look(k); on = std::max(on, std::max(s.high, s.low)); }
  check(on == 0, "all off after disable", "a transistor is on for %.3f of the period", on);
}
// the program goes on for this time with setPwm(); returns the last instant with an output on, 0: none
static double play(BLDCDriver6PWM& d, double seconds) {
  double last = 0;
  int k = 0;
  for (const double end = simMcuTime() + seconds; simMcuTime() < end; k++) {
    if (k % 100 == 0) d.setPwm(6, 7, 8);
    waitS(1e-6);
    for (int j = 0; j < 3; j++) if (highOn(j, simMcuTime()) || lowOn(j, simMcuTime())) last = simMcuTime();
  }
  return last;
}
static void emergencyStop() {
#ifdef TIMER_BLDC_EMERGENCY_SHUTDOWN_PIN
  const int pin = TIMER_BLDC_EMERGENCY_SHUTDOWN_PIN;
  at(pin, simMcuTime(), true);
  waitS(10e-6);
  BLDCDriver6PWM d(HIGH_PINS[0], LOW_PINS[0], HIGH_PINS[1], LOW_PINS[1], HIGH_PINS[2], LOW_PINS[2]);
  d.voltage_power_supply = 12; d.voltage_limit = 12; d.pwm_frequency = (long)PWM; d.dead_zone = 0.02;
  check(d.init(), "starts", "driver.init()");
  d.enable();
  check(play(d, 1e-3) > simMcuTime() - T, "starts", "the outputs switch before the stop");
  const double trip = simMcuTime() + 100.3e-6;
  at(pin, trip, false);
  const double last = play(d, 1e-3);
  check(last < trip + 2e-6 && last > trip - T, "stop", "last output on %.1f us after the edge", (last - trip) * 1e6);
  check(!play(d, 5e-3), "stays off", "the program goes on with setPwm()");
  d.disable(); d.enable();
  check(!play(d, 1e-3), "stays off", "after driver.disable() and driver.enable()");
  at(pin, simMcuTime() + 10e-6, true);
  check(!play(d, 1e-3), "stays off", "the cause is gone");
  timer_primary_output_config(TIMER0, ENABLE);
  check(play(d, 1e-3) > simMcuTime() - T, "again", "the program sets POEN, the outputs switch");
#endif
}
static void outputs3() {
  BLDCDriver3PWM d(PA8, PA9, PA10);
  d.voltage_power_supply = 12; d.voltage_limit = 12; d.pwm_frequency = (long)PWM;
  check(d.init(), "starts", "driver.init()");
  d.enable();
  static const int p[3] = {PA8, PA9, PA10};
  double worst[3] = {0};
  for (const double x : {0.1, 0.5, 0.8}) {
    d.setPwm(x * 12, (1 - x) * 12, 6);
    waitS(4e-3);
    const double now = simMcuTime() - 1e-6;
    for (int k = 0; k < 3; k++) {
      int n = 0, h = 0;
      for (double t = now - 3e-3; t < now; t += 0.5e-6, n++) h += simPinHigh(digitalPinToPinName(p[k]), t);
      const double e = (double)h / n - (k == 0 ? x : k == 1 ? 1 - x : 0.5);
      if (fabs(e) > fabs(worst[k])) worst[k] = e;
    }
  }
  check(fabs(worst[0]) < 0.01 && fabs(worst[1]) < 0.01 && fabs(worst[2]) < 0.01, "duty", "largest error of each phase: %.3f %.3f %.3f", worst[0], worst[1], worst[2]);
  int n = 0;
  const double t1 = simMcuTime() - 1e-6;
  bool b = true;
  for (double t = t1 - 10e-3; t < t1; t += 0.5e-6) { const bool h = simPinHigh(digitalPinToPinName(PA8), t); n += h && !b; b = h; }
  check(fabs(n * 100 - PWM) < 0.06 * PWM, "frequency", "%d Hz on phase A for %.0f Hz asked", n * 100, PWM);
}

// ---------------------------------------------------------------- currents
static const double SETS[4][3] = {{8, -20, 12}, {-30, 9, 21}, {17, 17, -34}, {1, -40, 39}};
static LowsideCurrentSense* low;
static BLDCDriver6PWM* drv;
static double lsb(int k) { return (value(low->getPhaseCurrents(), k) - current[k]) * VOLT_PER_A / LSB; }
static void follow(const char* name, int n_sets = 4) {
  double worst = 0;
  int wk = 0, ws = 0, bad = 0, n = 0;
  for (int s = 0; s < n_sets; s++) {
    for (int k = 0; k < 3; k++) current[k] = SETS[s][k];
    drv->setPwm(3 + s, 6, 9 - 1.5 * s);
    waitS(3 * T);
    for (int i = 0; i < 20; i++, waitS(0.37 * T))
      for (int k = 0; k < 2; k++, n++) {
        const double e = lsb(k);
        bad += fabs(e) > 2.5;
        if (fabs(e) > fabs(worst)) { worst = e; wk = k; ws = s; }
      }
  }
  check(!bad, name, "%d of %d readings wrong, largest error %.1f steps of the ADC: phase %c, for %.1f A", bad, n, worst, 'A' + wk, SETS[ws][wk]);
}
static bool startLow() {
  drv = new BLDCDriver6PWM(HIGH_PINS[0], LOW_PINS[0], HIGH_PINS[1], LOW_PINS[1], HIGH_PINS[2], LOW_PINS[2]);
  drv->voltage_power_supply = 12; drv->voltage_limit = 12; drv->pwm_frequency = (long)PWM;
  if (!drv->init()) { check(false, "starts", "driver.init() failed"); return false; }
  low = new LowsideCurrentSense((float)VOLT_PER_A, 1.0f, SENSE[0], SENSE[1]);
  low->linkDriver(drv);
  drv->enable();
  const bool ok = low->init();
  check(ok, "starts", "current_sense.init() %s", ok ? "right" : "failed");
  double zero = 0;
  const double truth = floor(MID / LSB + 0.5) * LSB;
  for (const float o : {low->offset_ia, low->offset_ib}) if (fabs(o - truth) > fabs(zero)) zero = o - truth;
  if (ok) check(fabs(zero) < 0.4 * LSB, "zero", "zero of the calibration off by %.2f steps of the ADC (%.0f mA here)", zero / LSB, zero / VOLT_PER_A * 1e3);
  return ok;
}
static void readOthers(const char* name, double (*read)(int), double tol) {
  double worst = 0;
  int bad = 0;
  for (int n = 0; n < 300; n++) {
    const double e = read(n & 1) - OTHER_V[n & 1];
    if (fabs(e) > fabs(worst)) worst = e;
    bad += fabs(e) > tol;
    waitS(T * fmod(n * 0.6180339887, 1));
  }
  check(!bad, name, "1.0 V and 2.2 V on two other pins, in turn: %d of 300 readings wrong, largest error %.3f V", bad, worst);
}
static void lowSide() {
  if (!startLow()) return;
  follow("currents");
  // instant: both conversions inside the time when their low side conducts, one group per PWM period
  drv->setPwm(6, 6, 6);
  waitS(3 * T);
  sim_samples.clear();
  waitS(20 * T);
  const std::vector<SimSample> list = sim_samples;
  int groups = 0, wrong = 0;
  double first = 1, last = -1;
  for (const SimSample& x : list) {
    if (!x.injected) continue;
    const int k = simAdcPin(x.adc, x.channel) == digitalPinToPinName(SENSE[0]) ? 0 : 1;
    if (!lowOn(k, x.t0) || !lowOn(k, x.t1)) { wrong++; continue; }
    if (k) continue;
    double a = x.t0, b = x.t0;
    while (lowOn(0, a)) a -= 0.05e-6;
    while (lowOn(0, b)) b += 0.05e-6;
    first = std::min(first, x.t0 - (a + b) / 2); last = std::max(last, x.t0 - (a + b) / 2);
    groups++;
  }
  check(!wrong && groups >= 19, "instant", "%d conversions of phase A in 20 PWM periods, %.2f to %.2f us from the middle of its low side; %d with a low side off", groups, first * 1e6, last * 1e6, wrong);
  double age = 0;
  for (int n = 0; n < 12; n++) {
    waitS(T * (3 + 0.08 * n));
    for (int k = 0; k < 3; k++) current[k] = SETS[n & 1][k];
    const double t0 = simMcuTime();
    while ((fabs(lsb(0)) > 2.5 || fabs(lsb(1)) > 2.5) && simMcuTime() < t0 + 5 * T) waitS(1e-6);
    age = std::max(age, simMcuTime() - t0);
  }
  check(age < T * 1.2, "age", "a new current is read %.0f us later at most, PWM period %.0f us", age * 1e6, T * 1e6);
  readOthers("other pin", [](int k) { return (double)_readRegularADCVoltage(OTHER[k]); }, 3 * LSB);
  follow("currents, other pins read");
  int off = 0;
  waitS(3 * T);
  for (int k = 0; k < 3; k++) current[k] = SETS[0][k];
  waitS(3 * T);
  for (int n = 1; n <= 1000; n++) {
    waitS(T * (0.6 + fmod(n * 0.6180339887, 1)));
    off += fabs(lsb(0)) > 2.5 || fabs(lsb(1)) > 2.5;
    drv->setPwm(6 + (n & 1), 6, 5);
  }
  check(!off, "currents, duty changes", "%d of 1000 readings wrong while the duty cycles change at every instant of the PWM period", off);
}
static double coreRead(int k) { return analogRead(OTHER[k]) * 3.3 / 1024; }
static void analogSensor(const char* name) {  // 1.0 V for 0 to 3.3 V
  MagneticSensorAnalog s(OTHER[0], 0, 1023);
  s.init();
  double worst = 0;
  for (int n = 0; n < 100; n++) { s.update(); worst = std::max(worst, fabs(s.getMechanicalAngle() - 1.0 / 3.3 * _2PI)); waitS(0.1e-3); }
  check(worst < 0.01, name, "largest error %.4f rad", worst);
}

void setup() {
  SimpleFOCDebug::enable(&Serial);
  sim_on_error = onError;
  sim_analog = analog;
  const int use = (int)sim_cfg("use", 0);
  if (use == 0) outputs();
  else if (use == 1) lowSide();
  else if (use == 2) {
    if (!startLow()) return;
    readOthers("other pin, analogRead()", coreRead, 0.01);
    follow("currents after analogRead()");
    analogSensor("angle, MagneticSensorAnalog");
    follow("currents with MagneticSensorAnalog");
  } else if (use == 3) {
    analogSensor("angle");
    readOthers("other pin, analogRead()", coreRead, 0.01);
    analogReadResolution(12);
    readOthers("other pin, 12 bits", [](int k) { return analogRead(OTHER[k]) * 3.3 / 4096; }, 0.01);
  } else if (use == 4) {
    inline_sense = 1;
    InlineCurrentSense cs((float)VOLT_PER_A, 1, SENSE[0], SENSE[1], SENSE[2]);
    check(cs.init(), "starts", "current_sense.init()");
    double worst = 0;
    for (int s = 0; s < 4; s++) {
      for (int k = 0; k < 3; k++) current[k] = SETS[s][k];
      const PhaseCurrent_s c = cs.getPhaseCurrents();
      for (int k = 0; k < 3; k++) { const double e = (value(c, k) - current[k]) * VOLT_PER_A / (4 * LSB); if (fabs(e) > fabs(worst)) worst = e; }
    }
    check(fabs(worst) <= 2, "currents", "largest error %.1f steps of 10 bits", worst);
  } else if (use == 6) emergencyStop();
  else outputs3();
}
void loop() {
  Serial.println("DONE");
  sim_end();
}
