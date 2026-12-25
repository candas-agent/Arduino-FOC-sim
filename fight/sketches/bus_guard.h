// Watches the bus voltage of a robot board, on top of the library: no change in SimpleFOC. Two levels, both off at 0:
//  1. limit(), between move() and the next loopFOC(): the braking current fades out between v_taper and v_zero
//  2. cut: above v_cut the driver is switched off (freewheel). Back on after the bus stayed below v_taper for 100 ms.
// The cut is looked at once per loop and, with watchdog(), by the analog watchdog of the ADC (an interrupt).
#pragma once
#include <SimpleFOC.h>

// Starts the integral of a PID at a value (protected member of the library's class)
struct PidPreload : PIDController {
  static void set(PIDController& pid, float v) { pid.*(&PidPreload::integral_prev) = v; }
};

struct BusGuard {
  float v_taper = 0, v_zero = 0, v_cut = 0;
  float volts_per_count;
  int pin;
  volatile bool off = false;
  unsigned long ok_since = 0;
  long cuts = 0;
  BusGuard(int p, float vpc) : volts_per_count(vpc), pin(p) {}
  float read() { return analogRead(pin) * volts_per_count; }
  void cut(BLDCMotor& m) {
    if (off || !m.enabled) return;
    m.disable();
    off = true;
    cuts++;
    ok_since = _micros();
  }
  void watchdog(BLDCMotor& m) { if (v_cut > 0) cut(m); }
  // a motor that still turns: start from the voltage it makes, else enable() short-circuits it (up to 80 A here)
  void resume(BLDCMotor& m) {
    m.enable();
    PidPreload::set(m.PID_current_q, m.shaft_velocity / (m.KV_rating * _SQRT3 * _RPM_TO_RADS));
    m.current_sp = 0;
    m.loopFOC();
  }
  void run(BLDCMotor& m) {
    if (v_cut <= 0 && v_zero <= 0) return;
    const float v = read();
    if (v_cut > 0 && v > v_cut) cut(m);
    if (off) {
      if (v > v_taper) ok_since = _micros();
      if (_micros() - ok_since < 100000UL) return;
      off = false;
      resume(m);
    }
    if (v_zero > 0 && v > v_taper && m.current_sp * m.shaft_velocity < 0)
      m.current_sp *= _constrain((v_zero - v) / (v_zero - v_taper), 0.0f, 1.0f);
  }
};
