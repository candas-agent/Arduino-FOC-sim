// Finds a motor wire that came off, on top of the library: no change in SimpleFOC. Call run() once per loop.
//  - turning: over one electrical turn every phase must carry about the same peak current. One that stays below a quarter
//    of the largest for two turns is open. Nothing is judged while the largest is below min_a (no torque asked, or full speed).
//  - blocked: no full turn in 100 ms, and less than half of the current asked for flows.
#pragma once
#include <SimpleFOC.h>

struct PhaseGuard {
  float min_a = 0;  // [A] 0: off
  long found = 0;
  int last = -1;  // phase that looked open during the last turn
  float from = 0, peak[3] = {0, 0, 0}, asked = 0, got = 0;
  unsigned long since = 0;
  void restart(BLDCMotor& m) {
    from = m.shaft_angle * m.pole_pairs;
    peak[0] = peak[1] = peak[2] = asked = got = 0;
    since = _micros();
  }
  // true: a wire is open
  bool run(BLDCMotor& m, CurrentSense& cs) {
    if (min_a <= 0 || !m.enabled) { restart(m); last = -1; return false; }
    PhaseCurrent_s i = cs.getPhaseCurrents();
    const float now[3] = {i.a, i.b, -i.a - i.b};  // two phases measured, the third follows
    for (int k = 0; k < 3; k++) peak[k] = max(peak[k], (float)fabs(now[k]));
    asked += fabs(m.current_sp);
    got += m.current_sp > 0 ? m.current.q : -m.current.q;
    bool open = false;
    if (fabs(m.shaft_angle * m.pole_pairs - from) > _2PI) {
      const float hi = max(peak[0], max(peak[1], peak[2])), lo = min(peak[0], min(peak[1], peak[2]));
      const int low = hi > min_a && lo < 0.25f * hi ? (lo == peak[0] ? 0 : lo == peak[1] ? 1 : 2) : -1;
      open = low >= 0 && low == last;
      last = low;
    } else if (_micros() - since > 100000UL) {
      open = m.torque_controller != TorqueControlType::voltage && asked * 0.5f > got && fabs(m.current_sp) > min_a;
    } else return false;
    restart(m);
    if (open) found++;
    return open;
  }
};
