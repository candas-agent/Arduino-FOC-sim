// The angle of the SmoothingSensor of Arduino-FOC-drivers from a known movement (suite/targeted.py, docs/targeted.md). No
// motor turns: a shaft moves at an exact speed, the pulses of its hall sensors reach the library at their exact time, or its
// angle is read once in several calls (a sensor that is slow to answer), and the sensor is used as loopFOC() and move() do.
// Same output as sketches/targeted_math: CHECK <ok|FAIL> <function>[: what] [<situation>] | <detail>
//
// At a constant speed the angle must be the true one. With hall sensors, the angle is the one of the middle of the position
// (what the alignment of the motor finds): half a position before the true one, the same in both directions. When the speed
// changes, the class can only extrapolate the last one: the angle must stay within one position of the true one.
#include <SimpleFOC.h>
#include <encoders/smoothing/SmoothingSensor.h>
#include <memory>
#include <stdarg.h>
#include "sim_truth.h"

static void check(bool ok, const char* name, const char* fmt, ...) {
  char detail[300], line[400];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s | %s", ok ? "ok" : "FAIL", name, detail);
  Serial.println(line);
}

static const int PP = 7, A = 40, B = 41, C = 42;
static const double STEP = 2 * M_PI / (6 * PP);  // one hall position [rad, mechanical]

static double shaft;        // [rad], not wrapped
static float readAngle() { return (float)(fmod(fmod(shaft, 2 * M_PI) + 2 * M_PI, 2 * M_PI)); }

struct Shaft {
  // in memory set to 0, like the global objects of a sketch
  static void* operator new(size_t n) { return calloc(1, n); }
  static void operator delete(void* p) { free(p); }
  const char* kind;
  bool halls;
  BLDCMotor motor;
  HallSensor hall;
  GenericSensor slow;
  SmoothingSensor smooth;
  double loop_us = 100;
  double t = 0, next_loop = 0, limit = 0.1, after = 0;  // of the angle [positions]: at constant speed, after a change
  long at, turns = 0, n = 0, bad = 0, bad_v = 0;
  double worst = 0, worst_t = 0, worst_v = 0, begin;

  // direction: of the sensor, as the alignment finds it
  Shaft(const char* kind, bool halls = true, Direction direction = Direction::CW, double from = 0.3 * STEP)
      : kind(kind), halls(halls), motor(PP), hall(A, B, C, PP), slow(readAngle),
        smooth(halls ? SmoothingSensor(hall, motor) : SmoothingSensor(slow, motor)) {
    shaft = from;
    at = lround(floor(shaft / STEP));
    pins();
    hall.init(), slow.init();
    if (halls) hall.enableInterrupts();
    motor.linkSensor(&smooth);
    motor.sensor_direction = direction;
    motor.zero_electric_angle = 0;
    motor.shaft_velocity = 0;
    smooth.update();
    turns = halls ? 6 * lround(error() / 6) : 0;  // HallSensor may start one electrical turn too low: seen in sensors/hall
    begin = sim_truth().t;
  }
  void pins() {
    static const int codes[6] = {1, 5, 4, 6, 2, 3};
    const int c = codes[((at % 6) + 6) % 6], before = digitalRead(A) << 2 | digitalRead(B) << 1 | digitalRead(C);
    digitalWrite(A, c >> 2 & 1), digitalWrite(B, c >> 1 & 1), digitalWrite(C, c & 1);
    if (!hall.use_interrupt) return;
    if ((before ^ c) & 4) hall.handleA();
    if ((before ^ c) & 2) hall.handleB();
    if ((before ^ c) & 1) hall.handleC();
  }
  void wait(double until) {
    const double us = (begin + until - sim_truth().t) * 1e6;
    if (us > 0.01) delayMicroseconds((unsigned)ceil(us - 0.01));
  }
  // error of the angle [positions]
  double error() {
    const double want = shaft - (halls ? STEP / 2 : 0);
    return (smooth.getPreciseAngle() - want) / STEP - turns;
  }
  // this long at this speed; settle: time before the angle must be exact [s]
  void run(double seconds, double speed, double settle = 0.05, bool judged = true) {
    const double from = t, x0 = shaft, end = t + seconds;
    // a slow sensor: one reading, before the speed changed, may be used until the next one
    after = fmax(after, halls ? 1.05 : 0.1 + 2 * fabs(speed) * loop_us * 1e-6 * (smooth.sensor_downsample + 1) / STEP);
    while (true) {
      const double edge = !halls || speed == 0 ? 1e30 : from + ((speed > 0 ? at + 1 : at) * STEP - x0) / speed;
      const double next = fmin(edge, next_loop);
      if (next > end) break;
      t = next, wait(t);
      shaft = x0 + speed * (t - from);
      if (edge <= next_loop) { at += speed > 0 ? 1 : -1; pins(); continue; }
      next_loop += loop_us * 1e-6;
      shaft = x0 + speed * (sim_truth().t - begin - from);  // the calls are on whole microseconds
      smooth.update();
      motor.electrical_angle = motor.electricalAngle();
      const double e = error();
      motor.shaft_angle = motor.shaftAngle(), motor.shaft_velocity = motor.shaftVelocity();
      if (!judged) continue;
      n++;
      const bool exact = t - from > settle && speed != 0;
      double& w = exact ? worst : worst_t;
      if (!(fabs(e) <= fabs(w))) w = std::isnan(e) ? 1e9 : e;
      if (!(fabs(e) <= (exact ? limit : after))) bad++;
      // the angle the control uses is the same one
      const double el = motor.sensor_direction * PP * smooth.getPreciseAngle();
      if (!(fabs(remainder(motor.electrical_angle - el, 2 * M_PI)) < 0.01 + 1e-6 * fabs(el))) bad++;
      if (exact) {
        const double v = motor.sensor_direction * motor.shaft_velocity - speed;
        if (!(fabs(v) <= 0.05 * fabs(speed))) bad_v++;
        if (!(fabs(v) <= fabs(worst_v))) worst_v = v;
      }
    }
    t = end, wait(t), shaft = x0 + speed * seconds;
  }
  ~Shaft() {
    char name[120];
    snprintf(name, sizeof name, "SmoothingSensor, %s: angle [%s]", halls ? "halls" : "slow sensor", kind);
    check(!bad && n, name, "%ld of %ld readings wrong, largest error %.3f hall positions at constant speed (limit %.2f), %.3f after a change (%.2f)",
          bad, n, worst, limit, worst_t, after);
    snprintf(name, sizeof name, "SmoothingSensor, %s: speed [%s]", halls ? "halls" : "slow sensor", kind);
    check(!bad_v, name, "%ld readings wrong, largest error %.3f rad/s", bad_v, worst_v);
  }
};

static void clockBefore(double power, double s) {
  const double full = 4294967296.0;
  double ahead = fmod(power - s * 1e6 - micros(), full);
  if (ahead < 0) ahead += full;
  sim_clock_skip(ahead * 1e-6);
}

// what both kinds of sensors must do. top: a high speed [rad/s]
static void common(bool halls, double usual, double top) {
  const int down = halls ? 0 : 9;  // the slow sensor is read once in 10 calls
  auto make = [&](const char* kind, bool halls, Direction direction = Direction::CW) {
    std::unique_ptr<Shaft> s(new Shaft(kind, halls, direction));
    s->smooth.sensor_downsample = down;
    return s;
  };
  { auto s = make("usual", halls); s->run(1, usual); }
  { auto s = make("negative", halls); s->run(1, -usual); }
  { auto s = make("sensor reversed", halls, Direction::CCW); s->run(1, usual); s->run(1, -usual); }
  { auto s = make("slow", halls); s->run(4, usual / 20, 1.5); s->run(4, -usual / 20, 1.5); }
  { auto s = make("standstill", halls); s->run(0.5, 0); s->run(0.5, usual); s->run(0.5, 0); s->run(0.5, -usual); s->run(0.5, 0); }
  { auto s = make("reversal", halls); for (int k = 0; k < 10; k++) s->run(0.2 + 0.0031 * k, k % 2 ? -usual : usual); }
  { auto s = make("zero crossing", halls); s->run(0.1, usual);
    for (int k = 0; k < 6; k++) s->run(0.5, k % 2 ? usual : -usual); }
  { auto s = make("clock overflow", halls);
    for (double p : {2147483648.0, 4294967296.0}) {
      clockBefore(p, 0.5);  // the jump of the clock itself is not judged
      s->run(0.2, usual, 0.05, false);
      s->run(1, usual), s->run(1, -usual);
    } }
  { auto s = make("fast loop", halls); s->loop_us = 30; s->run(0.5, usual); s->run(0.5, -usual); }
  { auto s = make("slow loop", halls); s->loop_us = halls ? 1000 : 500; s->run(1, usual); s->run(1, -usual); }
  { auto s = make("high speed", halls); s->run(1, top); s->run(1, -top); }
  { auto s = make("many turns", halls); s->run(60, top); }
}

void setup() {
  Serial.begin(115200);
  if (sim_cfg("group", 110) == 110) common(true, 30, 733);  // 7000 rpm
  else common(false, 30, 100);
  Serial.println("DONE");
  sim_end();
}
void loop() {}
