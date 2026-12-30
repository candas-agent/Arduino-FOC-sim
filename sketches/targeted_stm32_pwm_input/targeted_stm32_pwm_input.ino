// Targeted test of the PWM sensors measured by a timer of an STM32 (suite/targeted.py, docs/targeted.md): STM32PWMInput and
// STM32MagneticSensorPWM of the drivers library, on the simulated registers of sim/stm32/board.
//   use: 0 signal of 1 kHz, 1 signal of 200 Hz, 2 a pulse a little shorter than the one of the angle 0,
//        3 STM32SpeedDirInput, signal of 200 Hz
// Every check runs:  CHECK <ok|FAIL> <name> [<board>] | <detail>
#include <SimpleFOC.h>
#include "encoders/stm32pwmsensor/STM32MagneticSensorPWM.h"
#include "comms/stm32speeddir/STM32SpeedDirInput.h"
#include "../targeted_stm32_sensors/signals.h"

void setup() {
  SimpleFOCDebug::enable(&Serial);
  sim_on_error = onError;
  const int use = (int)sim_cfg("use", 0);
  if (use == 3) {
    // a global object: its memory is 0 before the constructor. A frequency read too early is then 0, and the processor of a board
    // gives 0 for a division by 0. A PC stops there: another value, with the same result (no prescaler), takes its place
    struct Open : STM32SpeedDirInput { using STM32SpeedDirInput::STM32SpeedDirInput; using STM32PWMInput::_pwm_freq; };
    alignas(Open) static unsigned char room[sizeof(Open)];
    const uint32_t early = 1000000;
    memcpy(room + ((char*)&((Open*)room)->_pwm_freq - (char*)room), &early, sizeof early);
    simPin(digitalPinToPinName(A), false);
    simPin(digitalPinToPinName(B), true);
    Open& in = *new (room) Open(A, B, 200);
    const int code = in.init();
    pulses(0.1, 200, 0.5);  // 50 %: half of the range, 50 rad/s
    waitUntil(g_end - 0.9 / 200);
    const float v = in.getTargetVelocity();
    // when the counter overflows, the result can still be right by chance
    const double longest = 65536 * (TIM3->PSC + 1.0) / simTimerClock(TIM3);
    check(code == 0 && fabs(v - 50) < 0.5 && longest > 1 / 200.0, "speed and direction",
          "STM32SpeedDirInput: init() %d, %.2f rad/s for 50 rad/s; the timer can measure %.2f ms, the period is 5 ms", code, v, longest * 1e3);
    return;
  }
  // the pulses last from 2 % (angle 0) to 100 % of the period
  const double hz = use == 1 ? 200 : 1000, lo = 0.02;
  simPin(digitalPinToPinName(A), false);
  static STM32PWMInput in(A, (uint32_t)hz);
  const int code = in.initialize();
  pulses(20 / hz, hz, 0.4);
  waitUntil(g_end - 0.9 / hz);
  const double ticks = in.getPeriodTicks(), duty = in.getDutyCyclePercent();
  check(code == 0 && fabs(duty - 40) < 0.5, "duty cycle", "STM32PWMInput: initialize() %d, %.2f %% for 40 %%, period of %.0f ticks", code, duty, ticks);
  if (use == 1) {
    // how long a tick is, from what the timer is set to: the period is right with it
    const double tick = (TIM3->PSC + 1) / simTimerClock(TIM3);
    check(fabs(ticks * tick * hz - 1) < 0.01, "period", "STM32PWMInput: %.3f ms for %.3f ms", ticks * tick * 1e3, 1e3 / hz);
  }
  // the values of the angles 0 and 2 pi, from the timer: as the user finds them by a calibration
  const double full = simTimerClock(TIM3) / hz;
  double unit = 1;
  if (use != 1) unit = ticks / full;
  static STM32MagneticSensorPWM s(A, 0, 1, (uint32_t)hz);
  s.init();
  pulses(6 / hz, hz, 0.4);
  waitUntil(g_end - 0.9 / hz);
  if (use == 1) unit = 1.0 / (TIM3->PSC + 1);
  s.min_ticks = lround(lo * full * unit);
  s.max_ticks = lround(full * unit);
  double worst = 0, at_duty = 0;
  for (double x : {0.1, 0.3, 0.5, 0.77, 0.95}) {
    const double d = lo + x * (1 - lo);
    pulses(6 / hz, hz, d);
    waitUntil(g_end - 0.5 / hz * 0.1);
    s.update();
    const double e = s.getMechanicalAngle() - x * _2PI;
    if (fabs(e) > fabs(worst)) { worst = e; at_duty = d; }
  }
  if (use != 2) check(fabs(worst) < 0.005 * _2PI, "position", "largest error %.4f rad, pulse of %.1f %% of the period", worst, at_duty * 100);
  else {
    pulses(6 / hz, hz, lo - 0.0005);  // the angle 0 with the usual scatter of the pulse
    waitUntil(g_end - 0.05 / hz);
    s.update();
    const double x = s.getMechanicalAngle();
    check(fabs(x) < 0.03 || fabs(x - _2PI) < 0.03, "short pulse", "%.4g rad for 0 rad, pulse 0.5 us shorter than min_ticks", x);
  }
}
void loop() {
  Serial.println("DONE");
  sim_end();
}
