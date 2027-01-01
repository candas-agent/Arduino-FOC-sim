// Targeted test of two motors on one STM32 (suite/targeted.py, docs/tests/targeted_stm32_two_motors.md): two drivers, two
// low-side current senses, then two motors in closed loop, with the library's own STM32 code on the simulated registers of
// sim/stm32/board/mcu.cpp. sketches/targeted_stm32_adc tests one motor in more detail.
// First the currents are given (no motor), then two small motors are calculated here: what the timers put on their phases
// gives their currents, their currents turn them. The amplifier of a phase shows its current only while its low side conducts.
// Every check runs:  CHECK <ok|FAIL> <wiring>: <name> [<board>] | <detail>
#include <SimpleFOC.h>
#include <stdarg.h>
#include <string.h>
#include "sim_truth.h"
#include "current_sense/hardware_specific/stm32/stm32_adc_utils.h"
#ifdef STM32F1xx
#define BOARD "F103"
#elif defined(STM32F4xx)
#define BOARD "F446"
#elif defined(STM32F7xx)
#define BOARD "F746"
#elif defined(STM32L4xx)
#define BOARD "L476"
#elif defined(STM32H7xx)
#define BOARD "H723"
#else
#define BOARD "G431"
#endif
#include "other_chips.h"
#ifdef SIMPLEFOC_STM32_ADC_INTERRUPT
#define MODE ", ADC interrupt"
#else
#define MODE ""
#endif

#define NO_PIN NOT_SET
struct Wires { int high[3], low[3], sense[3]; };  // low: NO_PIN with a 3PWM driver
struct Wiring { const char* name; Wires w[2]; bool not_tim3, drivers_first; };
// not_tim3: the program keeps TIM3 for something else, stm32_reserveTimer(). drivers_first: both drivers start, then both current senses
#define NONE3 {NO_PIN, NO_PIN, NO_PIN}
#define TIM1_3PWM {PA8, PA9, PA10}, NONE3
#ifdef STM32G4xx
#define TIM8_3PWM {PA15, PB8, PB9}, NONE3
#define TIM1_6PWM {PA8, PA9, PA10}, {PB13, PB14, PB15}
#define TIM8_6PWM {PA15, PB8, PB9}, {PB3, PB4, PB5}
#define TIM3_OR_8 {PB4, PB5, PB0}, NONE3  // TIM3 only: this package has no PC7 and PC8
#elif defined(STM32F103xB)  // no TIM8
#define TIM8_3PWM NONE3, NONE3
#define TIM1_6PWM {PA8, PA9, PA10}, {PB13, PB14, PB15}
#define TIM8_6PWM NONE3, NONE3
#define TIM3_OR_8 {PB4, PB5, PB0}, NONE3
#else
#define TIM8_3PWM {PC6, PC7, PC8}, NONE3
#define TIM1_6PWM {PA8, PA9, PA10}, {PB13, PB14, PB15}
#define TIM8_6PWM {PC6, PC7, PC8}, {PA7, PB0, PB1}
#define TIM3_OR_8 TIM8_3PWM
#endif
#define TWO_TIMERS {PB4, PB5, PB6}, NONE3
#define TIM2_3PWM {PA15, PB3, PB10}, NONE3
#define TIM4_3PWM {PB6, PB7, PB8}, NONE3
#if defined(STM32F103xB)
#define SENSE1 {PA1, PA2, PA3}
#define SENSE2 {PA5, PA6, PA7}
#elif defined(STM32G4xx)
#define SENSE1 {PA0, PA1, PA2}
#define SENSE2 {PA4, PA5, PA6}
#elif defined(STM32H7xx)
#define SENSE1 {PC0, PC1, PA3}
#define SENSE2 {PA4, PA5, PA6}
#else
#define SENSE1 {PC0, PC1, PC2}
#define SENSE2 {PA1, PA2, PA3}
#endif
static const Wiring WIRINGS[] = {
    {"TIM1 and TIM8", {{TIM1_3PWM, SENSE1}, {TIM8_3PWM, SENSE2}}, true},
    {"TIM8 and TIM1", {{TIM8_3PWM, SENSE1}, {TIM1_3PWM, SENSE2}}, true, true},
    {"TIM1 and TIM8, 6PWM", {{TIM1_6PWM, SENSE1}, {TIM8_6PWM, SENSE2}}, false, true},
    {"TIM1, then PC6 to PC8", {{TIM1_3PWM, SENSE1}, {TIM3_OR_8, SENSE2}}},  // the library chooses TIM3 or TIM8
    {"TIM1 and TIM4", {{TIM1_3PWM, SENSE1}, {TIM4_3PWM, SENSE2}}},
    {"TIM4 and TIM1", {{TIM4_3PWM, SENSE1}, {TIM1_3PWM, SENSE2}}, false, true},
    {"TIM2 and TIM4", {{TIM2_3PWM, SENSE1}, {TIM4_3PWM, SENSE2}}},
    {"TIM1, then TIM3 with TIM4", {{TIM1_3PWM, SENSE1}, {TWO_TIMERS, SENSE2}}},
};
static const Wiring* W;
static const char* step = "starts";

static void check(bool ok, const char* name, int m, const char* fmt, ...) {
  char detail[400], line[700];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s: %s, motor %d [%s%s] | %s", ok ? "ok" : "FAIL", W->name, name, m + 1, BOARD, MODE, detail);
  Serial.println(line);
}
static void onError(const char* text, int value) {
  check(false, step, 0, "the program stops for ever in the error handler of the core: %s (%d)", text, value);
  sim_end();
}

// ---------------------------------------------------------------- the program: what a user writes
static const double PWM = 25000, T = 1 / PWM, LSB = 3.3 / 4096, MID = 1.65, VOLT_PER_A = 0.05, DEAD_ZONE = 0.02;
static BLDCDriver* driver[2];
static LowsideCurrentSense* sense[2];
static bool good[2];  // this motor has started
static bool startDriver(int m) {
  const Wires& w = W->w[m];
  if (w.low[0] == NO_PIN) driver[m] = new BLDCDriver3PWM(w.high[0], w.high[1], w.high[2]);
  else {
    BLDCDriver6PWM* d = new BLDCDriver6PWM(w.high[0], w.low[0], w.high[1], w.low[1], w.high[2], w.low[2]);
    d->dead_zone = DEAD_ZONE;
    driver[m] = d;
  }
  driver[m]->voltage_power_supply = 12;
  driver[m]->pwm_frequency = (long)PWM;
  if (driver[m]->init()) return true;
  check(false, "starts", m, "driver.init() failed");
  return false;
}
static bool startSense(int m) {
  const Wires& w = W->w[m];
  sense[m] = new LowsideCurrentSense((float)VOLT_PER_A, 1, w.sense[0], w.sense[1], w.sense[2]);
  sense[m]->linkDriver(driver[m]);
  driver[m]->enable();
  good[m] = sense[m]->init();
  check(good[m], "starts", m, good[m] ? "started" : "current_sense.init() failed");
  return good[m];
}

// ---------------------------------------------------------------- the motors and what is wired to the ADC
static double current[2][3];  // true currents of the phases [A]
static bool lowOn(int m, int k, double t) {
  const Wires& w = W->w[m];
  return w.low[k] == NO_PIN ? !simPinHigh(digitalPinToPinName(w.high[k]), t) : simPinHigh(digitalPinToPinName(w.low[k]), t);
}
static const int PP = 7;
static const double R = 0.5, L = 0.5e-3, FLUX = 5e-3, J = 1e-4, B = 2e-3;
struct Model {
  double t = 0, id = 0, iq = 0, w = 0, th = 0;  // currents in the rotor frame, speed and angle of the rotor
};
static Model model[2];
static bool turning = false;  // the motors are calculated
// Moves motor m on to the time t: the mean voltages of a PWM period, from the compare values of the timers
static void move(int m, double t) {
  Model& x = model[m];
  STM32DriverParams* p = (STM32DriverParams*)driver[m]->params;
  double u[3];
  for (int k = 0; k < 3; k++) {
    const int i = W->w[m].low[0] == NO_PIN ? k : 2 * k;
    const TIM_TypeDef* tim = p->timers_handle[i]->Instance;
    const uint32_t c = p->channels[i] == 1 ? tim->CCR1 : p->channels[i] == 2 ? tim->CCR2 : p->channels[i] == 3 ? tim->CCR3 : tim->CCR4;
    u[k] = 12.0 * c / (tim->ARR + 1);
  }
  const double alpha = (2 * u[0] - u[1] - u[2]) / 3, beta = (u[1] - u[2]) / sqrt(3.0);
  const int n = std::max(1, (int)ceil((t - x.t) / 5e-6));
  const double h = (t - x.t) / n;
  for (int j = 0; j < n; j++) {
    const double e = PP * x.th, we = PP * x.w, ud = alpha * cos(e) + beta * sin(e), uq = beta * cos(e) - alpha * sin(e);
    const double id = x.id, iq = x.iq;
    x.id += h * (ud - R * id + we * L * iq) / L;
    x.iq += h * (uq - R * iq - we * (L * id + FLUX)) / L;
    x.w += h * (1.5 * PP * FLUX * x.iq - B * x.w) / J;
    x.th += h * x.w;
  }
  x.t = t;
  const double e = PP * x.th, a = x.id * cos(e) - x.iq * sin(e), b = x.id * sin(e) + x.iq * cos(e);
  current[m][0] = a;
  current[m][1] = (-a + sqrt(3.0) * b) / 2;
  current[m][2] = (-a - sqrt(3.0) * b) / 2;
}
static double analog(int adc, int channel, double t) {
  const PinName pin = simAdcPin(adc, channel);
  if (turning) for (int m = 0; m < 2; m++) if (t > model[m].t) move(m, t);
  for (int m = 0; m < 2; m++)
    for (int k = 0; k < 3; k++)
      if (pin == digitalPinToPinName(W->w[m].sense[k])) return MID + (lowOn(m, k, t) ? current[m][k] * VOLT_PER_A : 0);
  return 0;
}

// ---------------------------------------------------------------- the checks
static const double SETS[4][3] = {{4, -9, 5}, {-12, 3, 9}, {7.5, 7.5, -15}, {0.5, -20, 19.5}};
static float value(const PhaseCurrent_s& c, int k) { return k == 0 ? c.a : k == 1 ? c.b : c.c; }
static double lsb(int m, int k) { return (value(sense[m]->getPhaseCurrents(), k) - current[m][k]) * VOLT_PER_A / LSB; }
static double worstLsb(int m) {
  double worst = 0;
  for (int k = 0; k < 3; k++) if (fabs(lsb(m, k)) > fabs(worst)) worst = lsb(m, k);
  return worst;
}
static void waitS(double s) { delayMicroseconds((unsigned)(s * 1e6 + 0.5)); }
// writes the duty cycles far from the ends of the count of the timer: what happens there has its own check, "duty changes"
static void setPwm(int m, float a, float b, float c) {
  const TIM_TypeDef* t = ((STM32DriverParams*)driver[m]->params)->timers_handle[0]->Instance;
  while (t->CNT < t->ARR / 4 || t->CNT > t->ARR * 3 / 4) waitS(1e-6);
  driver[m]->setPwm(a, b, c);
}
static void follow(const char* name) {
  step = name;
  double worst[2] = {0, 0};
  for (int s = 0; s < 4; s++) {
    for (int m = 0; m < 2; m++) {
      for (int k = 0; k < 3; k++) current[m][k] = SETS[(s + m) % 4][k];
      if (driver[m]) setPwm(m, 3 + s, 6, 9 - 1.5 * s);
    }
    waitS(3 * T);
    for (int n = 0; n < 5; n++, waitS(0.37 * T))
      for (int m = 0; m < 2; m++) {
        const double e = good[m] ? worstLsb(m) : 0;
        if (fabs(e) > fabs(worst[m])) worst[m] = e;
      }
  }
  for (int m = 0; m < 2; m++) if (good[m]) check(fabs(worst[m]) <= 2.5, name, m, "largest error %.1f steps of the ADC (%.2f A)", worst[m], worst[m] * LSB / VOLT_PER_A);
}

// the first conversion of each group starts in the middle of the time when the low side conducts
static void instant(const char* name) {
  for (int m = 0; m < 2; m++) setPwm(m, 6, 6, 6);
  waitS(3 * T);
  sim_samples.clear();
  waitS(20 * T);
  const std::vector<SimSample> list = sim_samples;
  for (int m = 0; m < 2; m++) {
    if (!good[m]) continue;
    double far = 0;
    int groups = 0, wrong = 0;
    for (const SimSample& x : list) {
      if (!x.injected || simAdcPin(x.adc, x.channel) != digitalPinToPinName(W->w[m].sense[0])) continue;
      if (!lowOn(m, 0, x.t0)) { wrong++; continue; }
      double a = x.t0, b = x.t0;
      while (lowOn(m, 0, a) && x.t0 - a < T) a -= 0.05e-6;
      while (lowOn(m, 0, b) && b - x.t0 < T) b += 0.05e-6;
      if (fabs(x.t0 - (a + b) / 2) > fabs(far)) far = x.t0 - (a + b) / 2;
      groups++;
    }
    check(groups >= 19 && groups <= 21 && fabs(far) < 0.3e-6 + (W->w[m].low[0] == NO_PIN ? 0 : DEAD_ZONE * T / 2), name, m,
          "%d groups of conversions in 20 PWM periods with the low side on, at most %.2f us from the middle; %d more with the low side off",
          groups, far * 1e6, wrong);
  }
}

// ---------------------------------------------------------------- two motors in closed loop
static float angle0() { return _normalizeAngle(model[0].th); }
static float angle1() { return _normalizeAngle(model[1].th); }
static GenericSensor sensors[2] = {GenericSensor(angle0), GenericSensor(angle1)};
static BLDCMotor* motor[2];
static void run(double s, double* id, double* iq) {  // mean currents of the second half
  const double t0 = simMcuTime();
  long n = 0;
  for (int m = 0; m < 2; m++) id[m] = iq[m] = 0;
  while (simMcuTime() < t0 + s) {
    for (int m = 0; m < 2; m++) if (good[m]) { motor[m]->loopFOC(); motor[m]->move(); }
    waitS(50e-6);
    if (simMcuTime() > t0 + s / 2) { n++; for (int m = 0; m < 2; m++) { id[m] += model[m].id; iq[m] += model[m].iq; } }
  }
  for (int m = 0; m < 2; m++) { id[m] /= n; iq[m] /= n; }
}
static void closedLoop() {
  step = "closed loop";
  for (int m = 0; m < 2; m++) { for (int k = 0; k < 3; k++) current[m][k] = 0; model[m].t = simMcuTime(); model[m].th = 0.3 + 0.4 * m; }
  turning = true;
  for (int m = 0; m < 2; m++) {
    if (!good[m]) continue;
    BLDCMotor* x = motor[m] = new BLDCMotor(PP);
    sensors[m].init();
    x->linkSensor(&sensors[m]);
    x->linkDriver(driver[m]);
    x->linkCurrentSense(sense[m]);
    x->voltage_sensor_align = 1.5;
    x->controller = MotionControlType::torque;
    x->torque_controller = TorqueControlType::foc_current;
    x->PID_current_q.P = x->PID_current_d.P = 0.5;
    x->PID_current_q.I = x->PID_current_d.I = 500;
    x->LPF_current_q.Tf = x->LPF_current_d.Tf = 0.0003;
    x->voltage_limit = 6;
    x->current_limit = 6;
    x->useMonitoring(Serial);
    // the wiring is known: the alignments take seconds, and nothing there depends on the second motor
    sense[m]->skip_align = true;
    x->sensor_direction = Direction::CW;
    x->zero_electric_angle = 0;
    const bool ok = x->init() && x->initFOC();
    check(ok, "initFOC", m, "%s", ok ? "aligned" : "initFOC() failed");
    if (!ok) good[m] = false;
  }
  if (!good[0] && !good[1]) return;
  static const float TARGET[3][2] = {{2, -3}, {-2, -3}, {-2, 1}};  // one motor changes at a time
  double id[2], iq[2], worst[2] = {0, 0}, at[2] = {0, 0};
  for (auto& g : TARGET) {
    for (int m = 0; m < 2; m++) if (good[m]) motor[m]->target = g[m];
    run(0.15, id, iq);
    for (int m = 0; m < 2; m++) {
      const double e = std::max(fabs(iq[m] - g[m]), fabs(id[m]));
      if (e > worst[m]) { worst[m] = e; at[m] = g[m]; }
    }
  }
  // 0.1 A: two steps of the ADC (32 mA), and the delay of the angle while the motor turns
  for (int m = 0; m < 2; m++) if (good[m]) check(worst[m] < 0.1, "closed loop", m, "true current at most %.3f A away from its target (%.0f A)", worst[m], at[m]);
  // the first motor stops and starts again: the second one must not see it
  if (!good[0] || !good[1]) return;
  double most = 0;
  for (int n = 0; n < 6; n++) {
    if (n & 1) motor[0]->enable(); else motor[0]->disable();
    run(0.03, id, iq);
    most = std::max(most, std::max(fabs(iq[1] - TARGET[2][1]), fabs(id[1])));
  }
  check(most < 0.1, "other motor off and on", 1, "true current at most %.3f A away from its target while motor 1 is disabled and enabled", most);
}

void setup() {
  SimpleFOCDebug::enable(&Serial);
  sim_analog = analog;
  sim_on_error = onError;
  W = &WIRINGS[(int)sim_cfg("wiring", 0)];
  if (W->not_tim3) stm32_reserveTimer(TIM3);
  if (W->drivers_first) {
    for (int m = 0; m < 2; m++) if (!startDriver(m)) return;
    for (int m = 0; m < 2; m++) startSense(m);
  } else {
    for (int m = 0; m < 2; m++) { if (!startDriver(m)) return; startSense(m); }
  }

  for (int m = 0; m < 2; m++) {
    if (!good[m]) continue;
    const float o[3] = {sense[m]->offset_ia, sense[m]->offset_ib, sense[m]->offset_ic};
    const double truth = floor(MID / LSB + 0.5) * LSB;
    double zero = 0;
    for (int k = 0; k < 3; k++) if (fabs(o[k] - truth) > fabs(zero)) zero = o[k] - truth;
    check(fabs(zero) < 0.4 * LSB, "zero", m, "zero of the calibration off by %.2f steps of the ADC (%.0f mA here)", zero / LSB, zero / VOLT_PER_A * 1e3);
  }
  follow("currents");
  instant("instant");

  // a current that changes is read at the latest one PWM period later (and the time of the conversions of both motors: they share
  // the ADC, one can wait for the other)
  step = "age";
  for (int m = 0; m < 2; m++) {
    if (!good[m]) continue;
    double age = 0;
    for (int n = 0; n < 12; n++) {
      waitS(T * (3 + 0.08 * n));
      for (int k = 0; k < 3; k++) current[m][k] = SETS[n & 1][k];
      const double t0 = simMcuTime();
      while (fabs(worstLsb(m)) > 2.5 && simMcuTime() < t0 + 5 * T) waitS(1e-6);
      age = std::max(age, simMcuTime() - t0);
    }
    check(age < T * 1.3, "age", m, "a new current is read %.0f us later at most, PWM period %.0f us", age * 1e6, T * 1e6);
  }
  closedLoop();
  turning = false;

  // the duty cycles of both motors change at every instant of the PWM period, as in a real program. Last, since a start of the ADC
  // that is lost there changes all the readings that follow
  step = "duty changes";
  int off[2] = {0, 0}, at[2] = {0, 0};
  for (int m = 0; m < 2; m++) { for (int k = 0; k < 3; k++) current[m][k] = SETS[m][k]; if (driver[m]) driver[m]->enable(); }
  waitS(3 * T);
  for (int n = 1; n <= 1000; n++) {
    waitS(T * (0.6 + fmod(n * 0.6180339887, 1)));
    for (int m = 0; m < 2; m++) {
      if (good[m] && fabs(worstLsb(m)) > 2.5 && !off[m]++) at[m] = n;
      driver[m]->setPwm(6 + (n & 1), 6, 5);
    }
  }
  for (int m = 0; m < 2; m++) if (good[m]) check(!off[m], "duty changes", m, "%d of 1000 readings wrong (first: number %d) while the duty cycles of both motors change at every instant of the PWM period", off[m], at[m]);
  instant("instant after them");
}
void loop() {
  Serial.println("DONE");
  sim_end();
}
