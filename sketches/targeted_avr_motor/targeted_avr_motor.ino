// The library on an emulated Arduino Uno or Mega, with the simulated motor (suite/targeted.py, docs/chips.md). One use per run; the
// computer judges the true motor (sim/chips/avr_runner.cpp): WINDOW starts a measure, SPEED, TURN, CURRENT and TIME check it.
#include <SimpleFOC.h>
#include "chip_link.h"

// PWM: pins 5 and 6 are outputs of timer 0, the one of micros(), on an Uno; 4 and 13 on a Mega. The other pins leave it alone
#ifdef ARDUINO_AVR_UNO
#define TIMER0_PINS 9, 5, 6
#else
#define TIMER0_PINS 9, 4, 13
#define WITH_HALLS     // an Uno has two pins with interrupts, and not enough memory for this program with them
#define WITH_CURRENT   // and not for everything together: uno_inline (suite/build.py) has the current sense, uno the rest
#endif
#if defined ARDUINO_AVR_UNO && defined WITH_CURRENT
#define ONLY_CURRENT
#endif
enum Use { TIME, TIME_TIMER0, WRAP, WRAP_TIMER0, VOLTAGE, VOLTAGE_TIMER0, ANGLE, INLINE, INLINE_TIMER0, OPEN_LOOP, HALL, HALL_TIMER0 };
static bool timer0() { return SIM_USE == TIME_TIMER0 || SIM_USE == WRAP_TIMER0 || SIM_USE == VOLTAGE_TIMER0 || SIM_USE == INLINE_TIMER0 || SIM_USE == HALL_TIMER0; }

BLDCMotor motor(11, 5.0f);
BLDCDriver3PWM driver_usual(9, 10, 11, 8), driver_timer0(TIMER0_PINS, 8);
Encoder encoder(2, 3, 500);
void doA() { encoder.handleA(); }
void doB() { encoder.handleB(); }
#ifdef WITH_HALLS
HallSensor halls(2, 3, 18, 11);
void hallA() { halls.handleA(); }
void hallB() { halls.handleB(); }
void hallC() { halls.handleC(); }
#endif
#ifdef WITH_CURRENT
InlineCurrentSense current(0.01f, 50.0f, A0, A1);
#endif
extern volatile unsigned long timer0_overflow_count;  // of the Arduino core, behind micros()

static unsigned long loops;
static void run(float seconds) {
  const long n = seconds * 1e6f;
  const unsigned long t0 = _micros();
  while ((long)(_micros() - t0) < n) { motor.loopFOC(); motor.move(); loops++; }  // signed: _micros() can go back
}
#ifndef ONLY_CURRENT
static void clock_checks() {
  sim_text("# WINDOW\n");
  _delay(100);
  sim_text("# TIME 100 1 _delay(100)\n");
  sim_text("# WINDOW\n");
  unsigned long t0 = _micros(), last = t0, now = t0;
  unsigned int back = 0;
  while ((long)(now - t0) < 50000) {
    now = _micros();
    if (now < last) back++;
    last = now;
  }
  sim_text("# TIME 50 0.5 50 ms of _micros()\n");
  sim_function("back", back);
}
static void wrap() {
  // micros() = 1024 x this count + ...: 50 ms before its 32 bits are full. _micros() is micros() / 32 with timer 0 at full speed
  noInterrupts();
  timer0_overflow_count = 4194304UL - (timer0() ? 50000UL * 32 / 1024 : 50);
  interrupts();
  sim_text("# WINDOW\n");
  _delay(100);
  sim_text("# TIME 100 1 _delay(100) while _micros() starts again from 0\n");
}
#endif

void setup() {
  BLDCDriver3PWM& driver = timer0() ? driver_timer0 : driver_usual;
  driver.voltage_power_supply = 12;
  driver.voltage_limit = 12;
  driver.init();
#ifndef ONLY_CURRENT
  if (SIM_USE <= TIME_TIMER0) { clock_checks(); sim_end(); }
  if (SIM_USE <= WRAP_TIMER0) { wrap(); sim_end(); }
#endif
  motor.linkDriver(&driver);
  const bool use_halls = SIM_USE == HALL || SIM_USE == HALL_TIMER0, sense = SIM_USE == INLINE || SIM_USE == INLINE_TIMER0;
#ifdef WITH_HALLS
  if (use_halls) {
    halls.init();
    halls.enableInterrupts(hallA, hallB, hallC);
    motor.linkSensor(&halls);
  }
#endif
  if (!use_halls && SIM_USE != OPEN_LOOP) {
    encoder.init();
    encoder.enableInterrupts(doA, doB);
    motor.linkSensor(&encoder);
  }
  motor.voltage_sensor_align = 4;
  motor.voltage_limit = 6;
#ifndef ONLY_CURRENT  // its memory is full
  motor.velocity_limit = 30;
  motor.PID_velocity.P = 0.1f;
  motor.PID_velocity.I = 2;
  motor.LPF_velocity.Tf = 0.02f;
  motor.controller = MotionControlType::velocity;
  motor.P_angle.P = 15;
  if (SIM_USE == OPEN_LOOP) motor.controller = MotionControlType::velocity_openloop;
  if (SIM_USE == ANGLE) motor.controller = MotionControlType::angle;
#endif
#ifdef WITH_CURRENT
  if (sense) {
    current.linkDriver(&driver);
    if (!current.init()) sim_text("CHECK FAIL current sense starts | init() returned 0\n");
    motor.linkCurrentSense(&current);
    motor.torque_controller = TorqueControlType::foc_current;
    motor.PID_current_q.P = motor.PID_current_d.P = 1;
    motor.PID_current_q.I = motor.PID_current_d.I = 400;
    motor.LPF_current_q.Tf = motor.LPF_current_d.Tf = 0.003f;
    motor.current_limit = 1;
  }
#endif
  motor.init();
  if (!motor.initFOC()) { sim_text("CHECK FAIL initFOC() | returned 0\n"); sim_end(); }
#ifndef ONLY_CURRENT
  if (SIM_USE == ANGLE) {
    sim_text("# WINDOW\n");
    motor.target = 6.2832f + motor.shaft_angle;
    run(1.5f);
    sim_text("# TURN 6.2832 0.05 one turn asked, angle control\n");
    sim_text("# WINDOW\n");
    motor.target -= 12.5664f;
    run(2);
    sim_text("# TURN -12.5664 0.05 two turns back asked, angle control\n");
  } else if (!sense) {
    motor.target = SIM_USE == OPEN_LOOP ? 5 : 20;  // open loop: the rotor must follow from the first step
    run(1);
    sim_text("# WINDOW\n");
    loops = 0;
    run(0.5f);
    if (SIM_USE == OPEN_LOOP) sim_text("# SPEED 5 0.1 5 rad/s asked\n");
    else sim_text("# SPEED 20 0.4 20 rad/s asked\n");
    sim_function("loops", loops);
    motor.target = -10;
    run(1);
    sim_text("# WINDOW\n");
    run(0.5f);
    sim_text("# SPEED -10 0.2 -10 rad/s asked\n");
  }
#endif
  if (sense) {  // no speed control: with more than 2 ms for each loop, 11 pole pairs and a light rotor it would need other gains
    motor.controller = MotionControlType::torque;
    motor.target = 0.3f;
    run(0.2f);
    sim_text("# WINDOW\n");
    run(0.2f);
    sim_text("# CURRENT 0.3 0.03 0.3 A asked\n");
  }
  sim_end();
}
void loop() {}
