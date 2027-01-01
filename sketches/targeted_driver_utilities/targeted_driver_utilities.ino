// The small classes of Arduino-FOC-drivers (suite/targeted.py, docs/targeted.md): PreciseAngle, TrapezoidalPlanner (with a motor that
// follows the speed asked within 20 ms) and GenericVoltageSense. No motor turns. One class (sim_cfg "use") per run; output as in sketches/targeted_math:
// CHECK <ok|FAIL> <function>: <what> [<situation>] | <detail>
#include <SimpleFOC.h>
#include <SimpleFOCDrivers.h>
#include <stdarg.h>
#include "sim_truth.h"
#include "utilities/PreciseAngle.h"
#include "utilities/trapezoids/TrapezoidalPlanner.h"
#include "voltage/GenericVoltageSense.h"

static void check(bool ok, const char* name, const char* fmt, ...) {
  char detail[300], line[400];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s | %s", ok ? "ok" : "FAIL", name, detail);
  Serial.println(line);
}

static void precise_angle() {
  const double step = 2 * M_PI / PreciseAngle::cpr;
  for (bool negative : {false, true}) {
    double worst_f = 0, worst_d = 0, at = 0;
    bool range = true;
    for (int k = 0; k < 400; k++) {
      const double x = (negative ? -1 : 1) * (k * 0.0937 + 0.001);
      PreciseAngle f((float)x), d(x);
      if (fabs(f.asDouble() - x) > worst_f) { worst_f = fabs(f.asDouble() - x); at = x; }
      worst_d = fmax(worst_d, fabs(d.asDouble() - x));
      range = range && f.getShaftAngle() >= 0 && f.getShaftAngle() < 2 * M_PI && d.getShaftTicks() < PreciseAngle::cpr;
    }
    const char* kind = negative ? "negative" : "usual";
    char name[90];
    snprintf(name, sizeof name, "PreciseAngle: from radians [%s]", kind);
    check(worst_f < 1.1 * step && worst_d < 1.1 * step, name, "largest error %.5f rad from a float (at %.3f), %.5f from a double, one step is %.5f", worst_f, at, worst_d, step);
    snprintf(name, sizeof name, "PreciseAngle: angle within one turn [%s]", kind);
    if (!negative) check(range, name, "%s", range ? "always" : "not always");
  }
  // sums and differences, on exact numbers of steps
  bool sum = true, difference = true;
  for (long a = -50000; a <= 50000; a += 3331)
    for (long b = -50000; b <= 50000; b += 4463) {
      auto make = [](long n) { const long turns = (long)floor((double)n / PreciseAngle::cpr); return PreciseAngle((uint16_t)(n - turns * PreciseAngle::cpr), (int32_t)turns); };
      sum = sum && (make(a) + make(b)).asTicks() == a + b;
      difference = difference && (make(a) - make(b)).asTicks() == a - b;
    }
  check(sum, "PreciseAngle: sum [usual]", "within 3 turns both ways");
  check(difference, "PreciseAngle: difference [usual]", "within 3 turns both ways");
  PreciseAngle a((uint16_t)100, 0), b((uint16_t)200, 0);
  const double v = 100 * step / 1e-3;
  check(fabs(b.velocity(a, 1000) - v) < 1e-3 * v, "PreciseAngle: velocity [usual]", "%.3f rad/s, true %.3f", b.velocity(a, 1000), v);
  check(fabs(a.velocity(b, 1000) + v) < 0.01 * v, "PreciseAngle: velocity [negative]", "%.3f rad/s, true %.3f", a.velocity(b, 1000), -v);
  // counting the turns, up to a fifth of a turn between two readings as its header says
  for (int step_ : {37, -37, 3200, -3200}) {
    PreciseAngle p;
    long n = 0;
    bool ok = true;
    for (int k = 0; k < 5000; k++) { n += step_; p.update((uint16_t)(((n % 16384) + 16384) % 16384)); ok = ok && p.asTicks() == n; }
    char name[90];
    snprintf(name, sizeof name, "PreciseAngle: turns counted by update() [%s]", abs(step_) < 100 ? (step_ > 0 ? "usual" : "negative") : (step_ > 0 ? "high speed" : "high speed, negative"));
    check(ok, name, "%ld steps, %ld true", (long)p.asTicks(), n);
  }
  // 10000 turns away one step is still seen in the double
  PreciseAngle far((uint16_t)1, 10000), far0((uint16_t)0, 10000);
  check(fabs(far.asDouble() - far0.asDouble() - step) < 1e-6, "PreciseAngle: one step [large]", "%.6f rad after 10000 turns, true %.6f", far.asDouble() - far0.asDouble(), step);
}

// the motor follows the speed it is given with a lag of 20 ms; the planner is called every 5 ms
static BLDCMotor motor(7);
struct Move { double end, top, accel, decel, time, overshoot, jump; };
static Move go(TrapezoidalPlanner& p, double from, double to, double change_at = -1, double change_to = 0) {
  Move m = {};
  motor.shaft_angle = (float)from;
  motor.shaft_velocity = 0;
  p.setTarget((float)to);
  double x = from, v = 0, asked = 0;
  const double dt = 0.005, way = to > from ? 1 : -1;
  for (double t = 0; t < 60; t += dt) {
    if (change_at >= 0 && t >= change_at) { p.setTarget((float)change_to); change_at = -1; m = {}; to = change_to; }
    const double w = p.run();
    if (w == 0 && change_at < 0) { m.time = t; break; }
    const double a = (fabs(w) - fabs(asked)) / dt;
    if (fabs(asked) > 0.5 && a > m.accel) m.accel = a;
    if (fabs(w) > 0.5 && -a > m.decel) m.decel = -a;
    m.top = fmax(m.top, fabs(w)); m.jump = fmax(m.jump, fabs(w - asked));
    asked = w; v += (w - v) * dt / 0.02; x += v * dt;
    m.overshoot = fmax(m.overshoot, way * (x - to));
    motor.shaft_angle = (float)x; motor.shaft_velocity = (float)v;
  }
  m.end = x;
  return m;
}
static void planner() {
  static TrapezoidalPlanner p(5, 10, 5), small(5, 10, 5);
  p.linkMotor(motor);
  const struct { double from, to; const char* kind; } run[] = {{0, 10, "usual"}, {10, -10, "negative"}, {3, 3.3, "small"}, {500, 520, "large"}};
  for (auto& r : run) {
    const Move m = go(p, r.from, r.to);
    char name[90];
    snprintf(name, sizeof name, "TrapezoidalPlanner: arrives [%s]", r.kind);
    check(m.time > 0 && fabs(m.end - r.to) < p.arrived_distance + 1e-3 && m.overshoot < 0.05, name, "%.3f after %.2f s, %.3f asked, goes %.3f too far", m.end, m.time, r.to, m.overshoot);
    snprintf(name, sizeof name, "TrapezoidalPlanner: speed and accelerations [%s]", r.kind);
    check(m.top <= p.max_velocity + 1e-3 && m.accel < 1.5 * p.accel && m.decel < 1.5 * p.decel, name, "speed up to %.2f rad/s (5), acceleration %.1f rad/s2 (10), deceleration %.1f (5)", m.top, m.accel, m.decel);
  }
  const Move same = go(p, 2, 2);
  check(same.time == 0 && same.end == 2, "TrapezoidalPlanner: already there [0]", "does not move (%.3f)", same.end);
  const Move m = go(p, 0, 20, 1.5, 30);   // at full speed, a target further on
  check(fabs(m.end - 30) < 0.03 && m.jump < 1, "TrapezoidalPlanner: target changed on the way [usual]", "arrives at %.3f (30), the speed asked changes by %.2f rad/s in 5 ms (0.05 at the acceleration set)", m.end, m.jump);
}

static void voltage_sense() {
  const double full = sim_cfg("cs_vref", 5), counts = pow(2, sim_cfg("cs_bits", 12));
  static GenericVoltageSense v(A0, 11, 0.1f, 0.01f, (float)full);
  check(v.init((int)sim_cfg("cs_bits", 12)), "GenericVoltageSense: init() [usual]", "true");
  for (double x : {0.3, 0.6}) {
    sim_magnet(x, 0);   // the analog reading of the sensor pin
    for (int i = 0; i < 200; i++) { delay(1); v.update(); }
    const double want = (analogRead(A0) / counts * full - 0.1) * 11;
    check(fabs(v.getVoltage() - want) < 0.01 * want, x < 0.5 ? "GenericVoltageSense: voltage [usual]" : "GenericVoltageSense: voltage after a change [usual]", "%.3f V, true %.3f", v.getVoltage(), want);
  }
}

void setup() {
  Serial.begin(115200);
  void (*play[])() = {precise_angle, planner, voltage_sense};   // order of SMALL_CLASSES in suite/targeted.py
  play[(int)sim_cfg("use", 0)]();
  Serial.println("DONE");
  sim_end();
}
void loop() {}
