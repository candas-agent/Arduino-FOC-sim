// Targeted test of the current reading on STM32 (suite/targeted.py, docs/tests/targeted_stm32_current_sense.md): the library's
// own STM32 code, the drivers of ST and the STM32 Arduino core, as they are, on the simulated registers of
// sim/stm32/board/mcu.cpp. The program is what a user writes: a driver, a low-side current sense, getPhaseCurrents().
// Here the currents are given (no motor), and an amplifier shows the current of a phase only while its low side conducts.
// Every check runs:  CHECK <ok|FAIL> <wiring>: <name> [<board>] | <detail>
#include <SimpleFOC.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <string.h>
#include "sim_truth.h"
// CLOCK_MAX: highest clock of the ADC [MHz], from the datasheet of the processor
#ifdef STM32F1xx
#define BOARD "F103"  // no CLOCK_MAX: on F1 the program chooses this clock (SystemClock_Config), not the library
#elif defined(STM32F4xx)
#define BOARD "F446"
#define CLOCK_MAX 36
#elif defined(STM32F7xx)
#define BOARD "F746"
#define CLOCK_MAX 36
#elif defined(STM32L4xx)
#define BOARD "L476"
#define CLOCK_MAX 80
#elif defined(STM32H7xx)
#ifdef STM32H723xx
#define BOARD "H723"
#else
#define BOARD "H743"
#endif
#define CLOCK_MAX 50
#elif defined(ARDUINO_B_G431B_ESC1)
#define BOARD "B-G431B-ESC1"
#define CLOCK_MAX 60
#else
#define BOARD "G431"
#define CLOCK_MAX 60
#endif
#include "other_chips.h"
#ifdef SIMPLEFOC_STM32_ADC_INTERRUPT
#define MODE ", ADC interrupt"
#else
#define MODE ""
#endif
#include "current_sense/hardware_specific/stm32/stm32_adc_utils.h"

#define NO_PIN NOT_SET
#ifdef ARDUINO_B_G431B_ESC1
static const double DEAD = 0.8e-6;  // dead time of the library: the low side comes on later, the middle of its time moves by half
#else
static const double DEAD = 0;
#endif
struct Wires { int pwm[3], sense[3]; };
struct Wiring { const char* name; int motors; Wires w[2]; int regular[2]; };
static const Wiring WIRINGS[] = {
#ifdef STM32F103xB
    {"TIM1", 1, {{{PA8, PA9, PA10}, {PA1, PA2, PA3}}}, {PA4, PA5}},
    {"TIM2", 1, {{{PA15, PB3, PB10}, {PA1, PA2, PA3}}}, {PA4, PA5}},
    {"TIM3", 1, {{{PA6, PA7, PB0}, {PA1, PA2, PA3}}}, {PA4, PA5}},
    {"two sensors, phases B and C", 1, {{{PA8, PA9, PA10}, {NO_PIN, PA2, PA3}}}, {PA4, PA5}},
    {"first pin PA0", 1, {{{PA8, PA9, PA10}, {PA0, PA1, PA2}}}, {PA4, PA5}},
    {"two motors, TIM1 and TIM4", 2, {{{PA8, PA9, PA10}, {PA1, PA2, PA3}}, {{PB6, PB7, PB8}, {PA5, PA6, PA7}}}, {PA4, PB0}},
    {"other pin read first", 1, {{{PA8, PA9, PA10}, {PA1, PA2, PA3}}}, {PA4, PA5}},
#elif defined(STM32F1xx)
    {"TIM1", 1, {{{PA8, PA9, PA10}, {PC0, PC1, PC2}}}, {PC3, PC4}},
    {"TIM2", 1, {{{PA15, PB3, PB10}, {PC0, PC1, PC2}}}, {PC3, PC4}},
    {"TIM3", 1, {{{PA6, PA7, PB0}, {PC0, PC1, PC2}}}, {PC3, PC4}},
    {"two sensors, phases B and C", 1, {{{PA8, PA9, PA10}, {NO_PIN, PC1, PC2}}}, {PC3, PC4}},
    {"first pin PA0", 1, {{{PA8, PA9, PA10}, {PA0, PA1, PA2}}}, {PC3, PC4}},
    {"two motors, TIM1 and TIM4", 2, {{{PA8, PA9, PA10}, {PC0, PC1, PC2}}, {{PB6, PB7, PB8}, {PA1, PA2, PA3}}}, {PC3, PC4}},
    {"other pin read first", 1, {{{PA8, PA9, PA10}, {PC0, PC1, PC2}}}, {PC3, PC4}},
    {"6PWM, no timer for the ADC", 1, {{{PA8, PA10, PC8}, {PC0, PC1, PC2}}}, {PC3, PC4}},
#elif defined(ARDUINO_B_G431B_ESC1)
    {"TIM1", 1, {{{A_PHASE_UH, A_PHASE_VH, A_PHASE_WH}, {A_OP1_OUT, A_OP2_OUT, A_OP3_OUT}}}, {A_VBUS, A_POTENTIOMETER}},
#elif defined(STM32F4xx) || defined(STM32F7xx) || defined(STM32L4xx)
    {"TIM1", 1, {{{PA8, PA9, PA10}, {PC0, PC1, PC2}}}, {PC3, PC4}},
    {"TIM2", 1, {{{PA15, PB3, PB10}, {PC0, PC1, PC2}}}, {PC3, PC4}},
    {"TIM3", 1, {{{PB4, PB5, PB0}, {PC0, PC1, PC2}}}, {PC3, PC4}},
    {"two sensors, phases B and C", 1, {{{PA8, PA9, PA10}, {NO_PIN, PC1, PC2}}}, {PC3, PC4}},
    {"first pin PA0", 1, {{{PA8, PA9, PA10}, {PA0, PA1, PA2}}}, {PC3, PC4}},
    {"two motors, TIM1 and TIM4", 2, {{{PA8, PA9, PA10}, {PC0, PC1, PC2}}, {{PB6, PB7, PB8}, {PA1, PA2, PA3}}}, {PC3, PC4}},
    {"other pin read first", 1, {{{PA8, PA9, PA10}, {PC0, PC1, PC2}}}, {PC3, PC4}},
    {"6PWM, no timer for the ADC", 1, {{{PA8, PA10, PC8}, {PC0, PC1, PC2}}}, {PC3, PC4}},
#elif defined(STM32H7xx)
    {"TIM1", 1, {{{PA8, PA9, PA10}, {PC0, PC1, PA3}}}, {PC4, PC5}},
    {"TIM2", 1, {{{PA15, PB3, PB10}, {PC0, PC1, PA3}}}, {PC4, PC5}},
    {"TIM3", 1, {{{PB4, PB5, PB0}, {PC0, PC1, PA3}}}, {PC4, PC5}},
    {"two sensors, phases B and C", 1, {{{PA8, PA9, PA10}, {NO_PIN, PC1, PA3}}}, {PC4, PC5}},
    {"pins of ADC3, first channel 0", 1, {{{PA8, PA9, PA10}, {PC2_C, PC3_C, PF9}}}, {PC4, PC5}},
    {"two motors, TIM1 and TIM4", 2, {{{PA8, PA9, PA10}, {PC0, PC1, PA3}}, {{PB6, PB7, PB8}, {PA4, PA5, PA7}}}, {PC4, PC5}},
    {"other pin read first", 1, {{{PA8, PA9, PA10}, {PC0, PC1, PA3}}}, {PC4, PC5}},
#else
    {"TIM1", 1, {{{PA8, PA9, PA10}, {PA0, PA1, PA2}}}, {PA3, PA4}},
    {"TIM2", 1, {{{PA15, PB3, PB10}, {PA0, PA1, PA2}}}, {PA3, PB0}},
    {"TIM3", 1, {{{PB4, PB5, PB0}, {PA0, PA1, PA2}}}, {PA3, PB1}},
    {"two sensors, phases B and C", 1, {{{PA8, PA9, PA10}, {NO_PIN, PA1, PA2}}}, {PA3, PB0}},
    {"first pin PA3", 1, {{{PA8, PA9, PA10}, {PA3, PA1, PA2}}}, {PA0, PB0}},
    {"two motors, TIM1 and TIM4", 2, {{{PA8, PA9, PA10}, {PA0, PA1, PA2}}, {{PB6, PB7, PB8}, {PA4, PA5, PA6}}}, {PA3, PB0}},
    {"other pin read first", 1, {{{PA8, PA9, PA10}, {PA0, PA1, PA2}}}, {PA3, PB0}},
#ifdef TIM20  // ADCs that the small G4 do not have
    {"", 0, {}, {}},
    {"pins of ADC3", 1, {{{PA8, PA9, PA10}, {PB13, PB0, PB1}}}, {PA3, PA4}},
    {"TIM20, pins of ADC4", 1, {{{PB2, PC2, PC8}, {PB12, PB14, PB15}}}, {PA3, PA4}},
    {"TIM20, two pins of ADC5", 1, {{{PB2, PC2, PC8}, {NO_PIN, PA8, PA9}}}, {PA3, PA4}},
#endif
#endif
};
static const Wiring* W;
static const char* step = "starts";

static void check(bool ok, const char* name, const char* fmt, ...) {
  char detail[400], line[700];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s: %s [%s%s] | %s", ok ? "ok" : "FAIL", W->name, name, BOARD, MODE, detail);
  Serial.println(line);
}
static void onError(const char* text, int value) {
  check(false, step, "the program stops for ever in the error handler of the core: %s (%d)", text, value);
  sim_end();
}

// ---------------------------------------------------------------- what is wired to the ADC
static const double PWM = 25000, T = 1 / PWM, LSB = 3.3 / 4096;
static double current[2][3];                    // true currents of the phases [A]
static const double REGULAR[2] = {1.0, 2.2};   // voltages of the two other pins
#ifdef ARDUINO_B_G431B_ESC1
// Board: shunt of 3 mOhm, 1.5 kOhm from it to the + input of the op-amp, 22 kOhm to 3.3 V, 2.2 kOhm to the ground; - input at the ground.
// The op-amp must multiply by 16: 16 x 4/7 = 64/7, the gain that users give to LowsideCurrentSense
static const double SHUNT = 0.003, G_SHUNT = 1 / 1.5e3, G_UP = 1 / 22e3, G_DOWN = 1 / 2.2e3, G_ALL = G_SHUNT + G_UP + G_DOWN;
static const double VOLT_PER_A = -64.0 / 7 * SHUNT, MID = 16 * 3.3 * G_UP / G_ALL;  // 2.06 V without current
#else
static const double MID = 1.65;
static const double VOLT_PER_A = 0.05;
#endif
static bool lowOn(int m, int k, double t) {
#ifdef ARDUINO_B_G431B_ESC1
  static const int low[3] = {A_PHASE_UL, A_PHASE_VL, A_PHASE_WL};
  return simPinHigh(digitalPinToPinName(low[k]), t);
#else
  return !simPinHigh(digitalPinToPinName(W->w[m].pwm[k]), t);  // the driver chip does the opposite of the high side
#endif
}
#ifdef ARDUINO_B_G431B_ESC1
static double shuntPin(PinName pin, double t) {  // the + inputs of the op-amps; the - inputs are at the ground
  static const PinName plus[3] = {PA_1, PA_7, PB_0};
  for (int k = 0; k < 3; k++)
    if (pin == plus[k]) return ((lowOn(0, k, t) ? -current[0][k] * SHUNT : 0) * G_SHUNT + 3.3 * G_UP) / G_ALL;
  return 0;
}
#endif
static double phaseVolts(int m, int k, double t) { return MID + (lowOn(m, k, t) ? current[m][k] * VOLT_PER_A : 0); }
static double analog(int adc, int channel, double t) {
  const PinName pin = simAdcPin(adc, channel);
  for (int m = 0; m < W->motors; m++)
    for (int k = 0; k < 3; k++)
      if (W->w[m].sense[k] != NO_PIN && pin == digitalPinToPinName(W->w[m].sense[k])) return phaseVolts(m, k, t);
  for (int k = 0; k < 2; k++) if (pin == digitalPinToPinName(W->regular[k])) return REGULAR[k];
  return 0;
}

// ---------------------------------------------------------------- the program
static bool refused = false;  // the wiring is one that the processor cannot do
static BLDCDriver* driver[2];
static LowsideCurrentSense* sense[2];
static bool start(int m) {
  const Wires& w = W->w[m];
#ifdef ARDUINO_B_G431B_ESC1
  BLDCDriver6PWM* d = new BLDCDriver6PWM(A_PHASE_UH, A_PHASE_UL, A_PHASE_VH, A_PHASE_VL, A_PHASE_WH, A_PHASE_WL);
#else
  BLDCDriver3PWM* d = new BLDCDriver3PWM(w.pwm[0], w.pwm[1], w.pwm[2]);
#endif
  driver[m] = d;
  d->voltage_power_supply = 12;
  d->pwm_frequency = (long)PWM;
  if (!d->init()) { check(false, "starts", "driver.init() failed"); return false; }
  sense[m] = new LowsideCurrentSense((float)VOLT_PER_A, 1, w.sense[0], w.sense[1], w.sense[2]);
  sense[m]->linkDriver(d);
  d->enable();
  if (!sense[m]->init()) {
    if (!refused) check(false, "starts", "current_sense.init() failed%s", m ? " for the second motor" : "");
    return false;
  }
  return true;
}

static const double SETS[4][3] = {{4, -9, 5}, {-12, 3, 9}, {7.5, 7.5, -15}, {0.5, -20, 19.5}};
#if (defined(STM32F1xx) && !defined(STM32F103xB)) || defined(STM32F4xx) || defined(STM32F7xx)
// six outputs of TIM1 and TIM8: TIM1 starts TIM8, and TIM8 cannot start the ADC (RM0008, RM0390, RM0385). To be refused
static sigjmp_buf crash_point;
static void onCrash(int) { siglongjmp(crash_point, 1); }
static void noTimerLeft() {
  BLDCDriver6PWM* d = new BLDCDriver6PWM(PA8, PA9, PA10, PA11, PC8, PC9);
  d->voltage_power_supply = 12;
  if (!d->init()) { check(false, "starts", "driver.init() failed"); return; }
  LowsideCurrentSense* s = new LowsideCurrentSense((float)VOLT_PER_A, 1, PC0, PC1, PC2);
  s->linkDriver(d);
  d->enable();
  signal(SIGSEGV, onCrash);
  if (sigsetjmp(crash_point, 1)) {
    check(false, "starts", "current_sense.init() reads the memory after the list of timers and stops the program, instead of refusing");
    return;
  }
  const bool ok = s->init();
  signal(SIGSEGV, SIG_DFL);
  check(!ok, "starts", ok ? "accepted, but no timer can start these conversions" : "refused as it must be: no timer can start these conversions");
}
#endif

static float value(const PhaseCurrent_s& c, int k) { return k == 0 ? c.a : k == 1 ? c.b : c.c; }
static double lsb(int m, int k) {  // error of the reading now, in steps of the ADC
  return W->w[m].sense[k] == NO_PIN ? 0 : (value(sense[m]->getPhaseCurrents(), k) - current[m][k]) * fabs(VOLT_PER_A) / LSB;
}
static void waitS(double s) { delayMicroseconds((unsigned)(s * 1e6 + 0.5)); }

// writes the duty cycles far from the ends of the count of the timer: what happens there has its own check, "duty changes"
static void setPwm(int m, float a, float b, float c) {
  const TIM_TypeDef* t = ((STM32DriverParams*)driver[m]->params)->timers_handle[0]->Instance;
  while (t->CNT < t->ARR / 4 || t->CNT > t->ARR * 3 / 4) waitS(1e-6);
  driver[m]->setPwm(a, b, c);
}

static void follow(const char* name) {
  double worst = 0, got = 0;
  int wm = 0, wk = 0, ws = 0;
  for (int s = 0; s < 4; s++) {
    for (int m = 0; m < W->motors; m++) {
      for (int k = 0; k < 3; k++) current[m][k] = SETS[(s + m) % 4][k];
      setPwm(m, 3 + s, 6, 9 - 1.5 * s);
    }
    waitS(3 * T);
    for (int n = 0; n < 5; n++, waitS(0.37 * T))
      for (int m = 0; m < W->motors; m++)
        for (int k = 0; k < 3; k++) {
          const double e = lsb(m, k);
          if (fabs(e) > fabs(worst)) { worst = e; wm = m; wk = k; ws = s; got = value(sense[m]->getPhaseCurrents(), k); }
        }
  }
  check(fabs(worst) <= 2.5, name, "largest error %.1f steps of the ADC: phase %c%s, %.2f A read for %.2f A", worst, 'A' + wk,
        wm ? " of the second motor" : "", got, SETS[(ws + wm) % 4][wk]);
}

void setup() {
  SimpleFOCDebug::enable(&Serial);
  sim_analog = analog;
#ifdef ARDUINO_B_G431B_ESC1
  sim_opamp_pin = shuntPin;
#endif
  sim_on_error = onError;
  W = &WIRINGS[(int)sim_cfg("wiring", 0)];
#if defined(STM32F1xx) || defined(STM32F4xx) || defined(STM32F7xx)
#ifndef STM32F103xB
  if (!strcmp(W->name, "6PWM, no timer for the ADC")) { noTimerLeft(); return; }
#endif
  if (!strcmp(W->name, "TIM3")) {  // RM0008, RM0390, RM0385, external triggers of the injected channels: none from the TRGO of TIM3
    refused = true;
    const bool ok = start(0);
    check(!ok, "starts", ok ? "accepted, but TIM3 cannot start these conversions" : "refused as it must be: TIM3 cannot start these conversions");
    return;
  }
#endif
#ifndef ARDUINO_B_G431B_ESC1
  if (!strcmp(W->name, "other pin read first")) {  // a temperature or a battery, before the start of the current sense
    const double v = _readRegularADCVoltage(W->regular[0]);
    check(fabs(v - REGULAR[0]) < 3 * LSB, "read first", "%.3f V read for %.1f V", v, REGULAR[0]);
  }
#endif
  for (int m = 0; m < W->motors; m++) if (!start(m)) return;
  check(true, "starts", "%s", W->motors > 1 ? "both motors" : "the motor");
#ifdef CLOCK_MAX
#ifdef STM32H7xx
  if (!strstr(W->name, "ADC3"))  // its limit is another one
#endif
  {
    const double f = simAdcClock(strstr(W->name, "ADC") ? 3 : 1);
    check(f <= CLOCK_MAX * 1.0001e6, "ADC clock", "%.1f MHz, at most %d MHz in the datasheet", f / 1e6, CLOCK_MAX);
  }
#endif

  // zero: the voltage of the amplifiers without current, as the ADC gives it (a whole number of steps)
  double zero = 0;
  const double truth = floor(MID / LSB + 0.5) * LSB;
  for (int m = 0; m < W->motors; m++) {
    const float o[3] = {sense[m]->offset_ia, sense[m]->offset_ib, sense[m]->offset_ic};
    for (int k = 0; k < 3; k++) if (W->w[m].sense[k] != NO_PIN && fabs(o[k] - truth) > fabs(zero)) zero = o[k] - truth;
  }
  check(fabs(zero) < 0.4 * LSB, "zero", "zero of the calibration off by %.2f steps of the ADC (%.0f mA here)", zero / LSB, zero / fabs(VOLT_PER_A) * 1e3);

  step = "currents";
  follow("currents");

  // instant: the first conversion of each group starts in the middle of the time when the low side conducts, the others follow
  setPwm(0, 6, 6, 6);
  waitS(3 * T);
  sim_samples.clear();
  waitS(20 * T);
  double far = 0;
  int groups = 0, wrong = 0;
  double last = -1;
  const std::vector<SimSample> list = sim_samples;
#ifndef ARDUINO_B_G431B_ESC1
  int phase0 = W->w[0].sense[0] == NO_PIN ? 1 : 0;
#endif
  for (const SimSample& x : list) {
#ifdef ARDUINO_B_G431B_ESC1
    const bool first = x.adc == 1 && x.channel == 13;
#else
    const bool first = x.injected && simAdcPin(x.adc, x.channel) == digitalPinToPinName(W->w[0].sense[phase0]);
#endif
    if (!first) continue;
    if (!lowOn(0, 0, x.t0)) { wrong++; continue; }
    double a = x.t0, b = x.t0;
    while (lowOn(0, 0, a)) a -= 0.05e-6;
    while (lowOn(0, 0, b)) b += 0.05e-6;
    if (fabs(x.t0 - (a + b) / 2) > fabs(far)) far = x.t0 - (a + b) / 2;
    groups++;
    last = x.t0;
  }
  check(groups >= 19 && groups <= 21 && fabs(far) < 0.3e-6 + DEAD / 2, "instant",
        "%d groups of conversions in 20 PWM periods with the low side on, at most %.2f us from the middle; %d more with the low side off",
        groups, far * 1e6, wrong);

  // age: a current that changes is read at the latest one PWM period later (and the time of the conversions)
  double age = 0;
  for (int n = 0; n < 12; n++) {
    waitS(T * (3 + 0.08 * n));
    for (int m = 0; m < W->motors; m++)
      for (int k = 0; k < 3; k++) current[m][k] = SETS[n & 1][k];
    const double t0 = simMcuTime();
    bool ok = false;
    while (!ok && simMcuTime() < t0 + 5 * T) {
      waitS(1e-6);
      ok = true;
      for (int m = 0; m < W->motors; m++) for (int k = 0; k < 3; k++) if (fabs(lsb(m, k)) > 2.5) ok = false;
    }
    age = std::max(age, simMcuTime() - t0);
  }
  check(age < T * 1.2, "age", "a new current is read %.0f us later at most, PWM period %.0f us", age * 1e6, T * 1e6);

  // another pin (temperature, battery...) read between the current readings
  step = "other pin";
  auto readOther = [](int k) {
#ifdef ARDUINO_B_G431B_ESC1
    waitS(T);
    return (double)_readADCVoltageLowSide(W->regular[k], sense[0]->params);
#else
    return (double)_readRegularADCVoltage(W->regular[k]);
#endif
  };
  double worst = 0;
  int bad = 0;
  for (int n = 0; n < 300; n++) {
    const double e = readOther(0) - REGULAR[0];
    if (fabs(e) > fabs(worst)) worst = e;
    if (fabs(e) > 3 * LSB) bad++;
    waitS(T * fmod(n * 0.6180339887, 1));
  }
  check(!bad, "other pin", "1.0 V on another pin: %d of 300 readings wrong, largest error %.3f V", bad, worst);
  step = "two other pins";
  worst = 0; bad = 0;
  for (int n = 0; n < 300; n++) {
    const double e = readOther(n & 1) - REGULAR[n & 1];
    if (fabs(e) > fabs(worst)) worst = e;
    if (fabs(e) > 3 * LSB) bad++;
    waitS(T * fmod(n * 0.6180339887, 1));
  }
  check(!bad, "two other pins", "1.0 V and 2.2 V on two other pins, in turn: %d of 300 readings wrong, largest error %.3f V", bad, worst);
  step = "currents, other pins read";
  follow("currents, other pins read");

  // the duty cycles change at every instant of the PWM period, as in a real program: the currents stay right. Last, since
  // a start of the ADC that is lost there changes all the readings that follow
  step = "currents, duty changes";
  int off = 0, at = 0;
  for (int m = 0; m < W->motors; m++) for (int k = 0; k < 3; k++) current[m][k] = SETS[m][k];
  waitS(3 * T);
  for (int n = 1; n <= 1000; n++) {
    waitS(T * (0.6 + fmod(n * 0.6180339887, 1)));
    bool ok = true;
    for (int m = 0; m < W->motors; m++) {
      for (int k = 0; k < 3; k++) if (fabs(lsb(m, k)) > 2.5) ok = false;
      driver[m]->setPwm(6 + (n & 1), 6, 5);
    }
    if (!ok && !off++) at = n;
  }
  check(!off, "currents, duty changes", "%d of 1000 readings wrong (first: number %d) while the duty cycles change at every instant of the PWM period", off, at);
}
void loop() {
  Serial.println("DONE");
  sim_end();
}
