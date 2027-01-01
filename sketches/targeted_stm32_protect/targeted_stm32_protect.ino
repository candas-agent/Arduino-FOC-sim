// Targeted test of the protections made by an STM32 itself (suite/targeted.py, docs/targeted.md). The library does not use them: the
// sketch sets them as a user would, next to BLDCDriver6PWM, and looks at whether the library leaves them alone.
//   use: 0 the pin BKIN of TIM1, 1 the same set before driver.init(), 2 to 4 a comparator of the STM32G4 on the shunt of a phase,
//        5 the watchdog with the loop of a motor, 6 the same when the loop stops
// Every check runs:  CHECK <ok|FAIL> <name> [<board>] | <detail>
#include <SimpleFOC.h>
#include <IWatchdog.h>
#include "../targeted_stm32_sensors/signals.h"
#ifdef STM32G4xx
#include "stm32g4xx_ll_comp.h"
#include "stm32g4xx_ll_bus.h"
#endif

static const int PINS[6] = {PA8, PB13, PA9, PB14, PA10, PB15};
BLDCDriver6PWM driver(PINS[0], PINS[1], PINS[2], PINS[3], PINS[4], PINS[5]);
static bool anyHigh() {
  for (int p : PINS) if (simPinHigh(digitalPinToPinName(p), simMcuTime())) return true;
  return false;
}
// the program goes on for this time, setPwm() every 100 us; returns the last instant with an output on, 0: none
static double play(double seconds, bool program = true) {
  double last = 0;
  int k = 0;
  for (const double end = simMcuTime() + seconds; simMcuTime() < end; k++) {
    if (program && k % 100 == 0) driver.setPwm(8, 12, 16);
    delayMicroseconds(1);
    if (anyHigh()) last = simMcuTime();
  }
  return last;
}

// ---------------------------------------------------------------- the emergency stop, set with the drivers of ST
static void breakOn() {
  __HAL_RCC_TIM1_CLK_ENABLE();
  TIM_BreakDeadTimeConfigTypeDef b = {};
  TIM_HandleTypeDef h = {};
  h.Instance = TIM1;
  b.DeadTime = LL_TIM_ReadReg(TIM1, BDTR) & TIM_BDTR_DTG;  // that of the library
  b.BreakState = TIM_BREAK_ENABLE;
  b.BreakPolarity = TIM_BREAKPOLARITY_HIGH;
  b.AutomaticOutput = TIM_AUTOMATICOUTPUT_DISABLE;
  const bool on = LL_TIM_IsEnabledAllOutputs(TIM1);
  if (HAL_TIMEx_ConfigBreakDeadTime(&h, &b) != HAL_OK) check(false, "starts", "HAL_TIMEx_ConfigBreakDeadTime() refuses");
  if (on) LL_TIM_EnableAllOutputs(TIM1);
}
static void breakPin() {
  __HAL_RCC_GPIOB_CLK_ENABLE();
  GPIO_InitTypeDef g = {};
  g.Pin = GPIO_PIN_12;
#ifdef STM32F1xx
  g.Mode = GPIO_MODE_INPUT;
#else
  g.Mode = GPIO_MODE_AF_PP;
#if defined(STM32G4xx) || defined(STM32F3xx)
  g.Alternate = GPIO_AF6_TIM1;
#elif defined(STM32G0xx) || defined(STM32F0xx)
  g.Alternate = GPIO_AF2_TIM1;
#else
  g.Alternate = GPIO_AF1_TIM1;
#endif
#endif
  HAL_GPIO_Init(GPIOB, &g);
  breakOn();
}
static double g_trip = 1e9;  // the current of the phase goes over the limit then
static int g_shunt = 0;
static double shunts(PinName pin, double t) {
  static const PinName p[3] = {PA_1, PA_7, PB_0};
  return 1.65 + (pin == p[g_shunt] && t >= g_trip ? std::min(1.0, (t - g_trip) / 1e-6) : 0.2);  // 1 V in 1 us, against 0.2 V in use
}
static void comparator() {
#ifdef STM32G4xx
  sim_opamp_pin = shunts;
  LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_SYSCFG);
  LL_AHB2_GRP1_EnableClock(LL_AHB2_GRP1_PERIPH_DAC3);
  (g_shunt == 0 ? DAC3->DHR12R1 : DAC3->DHR12R2) = (uint32_t)(2.15 / 3.3 * 4096);
  DAC3->CR |= g_shunt == 0 ? DAC_CR_EN1 : DAC_CR_EN2;
  COMP_TypeDef* c = g_shunt == 0 ? COMP1 : g_shunt == 1 ? COMP2 : COMP4;
  LL_COMP_SetInputPlus(c, LL_COMP_INPUT_PLUS_IO1);
  LL_COMP_SetInputMinus(c, g_shunt == 0 ? LL_COMP_INPUT_MINUS_DAC3_CH1 : LL_COMP_INPUT_MINUS_DAC3_CH2);
  LL_COMP_Enable(c);
  LL_TIM_EnableBreakInputSource(TIM1, LL_TIM_BREAK_INPUT_BKIN, g_shunt == 0 ? LL_TIM_BKIN_SOURCE_BKCOMP1 : g_shunt == 1 ? LL_TIM_BKIN_SOURCE_BKCOMP2 : LL_TIM_BKIN_SOURCE_BKCOMP4);
  breakOn();
#endif
}
static void stop(int use) {
  driver.voltage_power_supply = driver.voltage_limit = 24;
  driver.pwm_frequency = 25000;
  driver.dead_zone = 0.02;
  if (use == 1) breakPin();
  const int ok = driver.init();
  check(ok, "starts", "driver.init() %d", ok);
  if (use == 0) breakPin();
  if (use >= 2) { g_shunt = use - 2; comparator(); }
  driver.enable();
  const double before = play(1e-3);
  check(before > simMcuTime() - 40e-6, "starts", "the outputs switch before the stop");
  const double trip = simMcuTime() + 100.3e-6;
  if (use < 2) at(PB12, trip, true); else g_trip = trip;
  const double last = play(1e-3, false);  // the program does nothing meanwhile
  check(last < trip + 2e-6 && last > trip - 40e-6, "stop", "last output on %.1f us after the %s", (last - trip) * 1e6, use < 2 ? "edge" : "current goes up (1 us to its top)");
  check(LL_TIM_IsActiveFlag_BRK(TIM1), "stop", "the flag of the timer is set");
  check(!play(5e-3), "stays off", "the program goes on with setPwm()");
  driver.disable(); driver.enable();
  check(!play(1e-3), "stays off", "after driver.disable() and driver.enable()");
  LL_TIM_ClearFlag_BRK(TIM1); LL_TIM_EnableAllOutputs(TIM1);
  check(!play(1e-3), "stays off", "the program sets MOE while the cause is still there");
  if (use < 2) at(PB12, simMcuTime() + 10e-6, false); else g_trip = 1e9;
  check(!play(1e-3), "stays off", "the cause is gone");
  LL_TIM_ClearFlag_BRK(TIM1); LL_TIM_EnableAllOutputs(TIM1);
  check(play(1e-3) > simMcuTime() - 40e-6, "again", "the program sets MOE, the outputs switch");
}

// ---------------------------------------------------------------- the watchdog
static const int PP = 7;
BLDCMotor motor(PP);
// a rotor that follows the voltages at once
static float rotor() {
  static double el = 0;
  const double a = (2 * driver.dc_a - driver.dc_b - driver.dc_c) / 3, b = (driver.dc_b - driver.dc_c) / _SQRT3;
  if (hypot(a, b) > 1e-3) el += remainder(atan2(b, a) - el, _2PI);
  const double m = fmod(el / PP, _2PI);
  return m < 0 ? m + _2PI : m;
}
GenericSensor sensor(rotor);
static double g_reload = 0;
static const double TIMEOUT = 0.1;
static void onReset(double t) {
  const bool stopped = sim_cfg("use", 0) == 6;
  check(stopped && fabs(t - g_reload - TIMEOUT) < 0.02 * TIMEOUT, "reset", "%.1f ms after the last reload, %.0f asked", (t - g_reload) * 1e3, TIMEOUT * 1e3);
  Serial.println("DONE");
}
static void watchdog(int use) {
  driver.voltage_power_supply = driver.voltage_limit = 12;
  driver.init();
  sensor.init();
  motor.linkDriver(&driver); motor.linkSensor(&sensor);
  motor.voltage_sensor_align = 3; motor.voltage_limit = 6;
  motor.controller = MotionControlType::torque;
  motor.init();
  const double t0 = simMcuTime();
  const int ok = motor.initFOC();
  check(ok, "initFOC()", "result %d; noted: it keeps the program for %.1f s, a watchdog must be started after it or be longer", ok, simMcuTime() - t0);
  sim_on_reset = onReset;
  motor.target = 1;
  IWatchdog.begin((uint32_t)(TIMEOUT * 1e6));
  g_reload = simMcuTime();
  const double end = simMcuTime() + 0.5;
  while (simMcuTime() < end) {
    motor.loopFOC(); motor.move();
    delayMicroseconds(200);
    IWatchdog.reload(); g_reload = simMcuTime();
  }
  if (use == 5) { check(true, "reset", "none in 0.5 s, limit of %.0f ms", TIMEOUT * 1e3); return; }
  while (simMcuTime() < end + 1) delayMicroseconds(200);
  check(false, "reset", "none, the program has stopped for 1 s");
}

void setup() {
  sim_on_error = onError;
  const int use = (int)sim_cfg("use", 0);
  if (use <= 4) stop(use); else watchdog(use);
}
void loop() {
  Serial.println("DONE");
  sim_end();
}
