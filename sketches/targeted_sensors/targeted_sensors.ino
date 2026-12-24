// The position and the speed computed by the sensor classes of the library, from known pulses and angles
// (suite/targeted.py, docs/targeted.md). No motor turns: a shaft described below moves step by step at an exact speed,
// its pulses are given to the interrupt functions of the sensor at their exact time, and update() / getVelocity() are
// called as loop() does. One group (sim_cfg "group") per run; same output as sketches/targeted_math:
// CHECK <ok|FAIL> <function>[: what] [<situation>] | <detail>
//
// What fails: a position or a speed that is wrong once the sensor has received what it needs to know it. What a sensor
// cannot know yet (the speed of the shaft between two pulses, just after a start or a reversal) is not judged.
#include <SimpleFOC.h>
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

static double now() { return sim_truth().t; }
static void wait_until(double t) {
  const double us = (t - now()) * 1e6;
  if (us > 0.01) delayMicroseconds((unsigned)ceil(us - 0.01));
}
static long mod(long a, long n) { return ((a % n) + n) % n; }

// ------------------------------------------------------------------------- the sensors, moved one step at a time
struct Device {
  const char* name;
  long steps;            // positions per mechanical turn
  long usual_us, slow_us, fast_us;  // time of one step
  double zero_after;     // the speed must read 0 when nothing came for this time [s] (< 0: two steps)
  double speed_tol;      // of one reading, relative
  double step_noise = 0; // of one reading: position steps per reading interval (a sensor that reads an angle)
  Sensor* sensor = nullptr;
  virtual void place(long position) = 0;            // where the shaft is at power-up
  virtual void step(long position) = 0;        // the shaft enters this position
  virtual ~Device() {}
};

struct Hall : Device {
  static constexpr int A = 40, B = 41, C = 42;
  HallSensor hall;
  bool interrupts, deaf = false;
  Hall(bool interrupts = true, int pp = 7) : hall(A, B, C, pp), interrupts(interrupts) {
    name = interrupts ? "Hall" : "Hall, no interrupts";
    steps = 6 * pp, usual_us = 2000, slow_us = 1000000, fast_us = interrupts ? 60 : 400;
    zero_after = -1, speed_tol = interrupts ? 0.03 : 0.5, sensor = &hall;
  }
  static int code(long position) { static const int c[6] = {1, 5, 4, 6, 2, 3}; return c[mod(position, 6)]; }
  void pins(int c) {
    const int before = digitalRead(A) << 2 | digitalRead(B) << 1 | digitalRead(C);
    digitalWrite(A, c >> 2 & 1), digitalWrite(B, c >> 1 & 1), digitalWrite(C, c & 1);
    if (!interrupts || deaf) return;
    if ((before ^ c) & 4) hall.handleA();
    if ((before ^ c) & 2) hall.handleB();
    if ((before ^ c) & 1) hall.handleC();
  }
  void place(long position) override {
    deaf = true, pins(code(position)), deaf = false;
    hall.use_interrupt = 0;
    hall.init();
    if (interrupts) hall.enableInterrupts();
  }
  void step(long position) override { pins(code(position)); }
};

struct Incremental : Device {
  static constexpr int A = 43, B = 44, I = 45;
  Encoder encoder;
  bool x4, index, deaf = false;
  long lines, index_at;
  Incremental(bool x4 = true, bool index = false, long lines = 500)
      : encoder(A, B, lines, index ? I : 0), x4(x4), index(index), lines(lines), index_at(lines * 4 * 3 / 10) {
    name = !x4 ? "Encoder, one count per line" : index ? "Encoder with index" : "Encoder";
    steps = 4 * lines, usual_us = 300, slow_us = 20000, fast_us = 4;
    zero_after = 0.1, speed_tol = 0.03, sensor = &encoder;
    if (!x4) encoder.quadrature = Quadrature::OFF;
  }
  int a(long p) { p = mod(p, 4); return p == 1 || p == 2; }
  int b(long p) { return mod(p, 4) >= 2; }
  int i(long p) { return mod(p - index_at, steps) == 0; }
  void place(long p) override {
    digitalWrite(A, a(p)), digitalWrite(B, b(p)), digitalWrite(I, i(p));
    encoder.init();
  }
  void step(long p) override {
    const int a0 = digitalRead(A), b0 = digitalRead(B), i0 = digitalRead(I);
    digitalWrite(A, a(p)), digitalWrite(B, b(p)), digitalWrite(I, i(p));
    if (deaf) return;
    // one count per line: the library asks for the rising edges only
    if (x4 ? a(p) != a0 : a(p) > a0) encoder.handleA();
    if (x4 ? b(p) != b0 : b(p) > b0) encoder.handleB();
    if (index && i(p) != i0) encoder.handleIndex();
  }
};

// a sensor that gives the angle of the shaft in one turn, 14 bits (magnetic sensors on SPI, I2C...)
static long read_position;
static int bad_reads;
static bool last_bad;
static float bad_value;
static float readAngle() {
  last_bad = bad_reads > 0;
  if (last_bad) { bad_reads--; return bad_value; }
  return mod(read_position, 16384) / 16384.0f * _2PI;
}
struct Absolute : Device {
  GenericSensor generic{readAngle};
  Absolute() {
    name = "Magnetic", steps = 16384, usual_us = 40, slow_us = 10000, fast_us = 0;
    zero_after = 0, speed_tol = 0.002, step_noise = 1.05, sensor = &generic;
    bad_reads = 0;
  }
  void place(long p) override { read_position = p; generic.init(); }
  void step(long p) override { read_position = p; }
};

// ------------------------------------------------------------------------- one sensor in one situation
struct Situation {
  Device& d;
  const char* kind;
  double loop_us = 150;
  long position;                 // of the shaft [steps]
  double t, next_loop;           // [s]
  double part = 0.5;             // where the shaft is between two positions (0..1)
  double offset = 0;             // position given by the sensor - position of the shaft [steps]
  bool have_offset = false, judge_position = true, judge_speed = true;
  double loose = 0;              // more tolerance on the position [steps]
  long samples = 0, bad_p = 0, bad_v = 0;
  char first_p[200] = "", first_v[200] = "", note[120] = "";
  float v = 0;                   // the last speed read
  double max_v = 0;

  Situation(Device& d, const char* kind, long start = 0) : d(d), kind(kind), position(start) {
    d.place(start);
    t = now(), next_loop = t + loop_us * 1e-6;
    look();
    offset = seen() - position;
  }
  double rad(double steps) { return steps * 2 * M_PI / d.steps; }
  double seen() { return d.sensor->getPreciseAngle() / (2 * M_PI) * d.steps; }

  // what loop() does
  void look() { d.sensor->update(); v = d.sensor->getVelocity(); samples++; max_v = fmax(max_v, fabs(v)); }
  void fail(long& bad, char* first, const char* fmt, ...) {
    if (bad++) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(first, 200, fmt, ap);
    va_end(ap);
  }
  virtual double position_tol() { return 0.02 + 3e-7 * fabs((double)position); }
  void judgePosition() {
    if (!judge_position || last_bad) return;
    // getPreciseAngle: double; getAngle: float, a few of its last digits
    const double e = seen() - offset - position;
    const double want = rad(position + offset), got = d.sensor->getAngle();
    if (!(fabs(e) <= position_tol() + loose))
      fail(bad_p, first_p, "position %.2f steps too %s (step = 1/%ld turn), at %.4f turns", fabs(e), e > 0 ? "high" : "low",
           d.steps, position / (double)d.steps);
    else if (!(fabs(got - want) <= rad(0.02 + loose) + 4e-7 * fabs(want) + 1e-6))
      fail(bad_p, first_p, "getAngle %.6f rad, %.6f expected", got, want);
  }
  void judgeSpeed(double want, double dt) {
    if (!judge_speed) return;
    const double tol = (d.speed_tol + (d.step_noise ? 1.1e-6 / dt : 0)) * fabs(want) + (d.step_noise ? rad(d.step_noise) / dt : 0) + 1e-6;
    if (!(fabs(v - want) <= tol)) fail(bad_v, first_v, "speed %.5g rad/s, %.5g expected, at %.4f turns", v, want, position / (double)d.steps);
  }

  // n steps in one direction, one every step_us. settle: steps before the speed is judged
  void move(long n, double step_us, int settle = 3) {
    const int way = n < 0 ? -1 : 1;
    n = labs(n);
    const double want = rad(way * 1e6 / step_us);
    double next_step = t + (way > 0 ? 1 - part : part) * step_us * 1e-6;
    double sum = 0, last_look = -1;
    long k = 0, count = 0, looks = 0;
    const double end = next_step + (n - 1) * step_us * 1e-6 + step_us * 0.5e-6;
    while (true) {
      const double at = fmin(next_step, next_loop);
      if (at > end + 1e-9) break;
      wait_until(at);
      if (next_step <= next_loop) {
        position += way;
        d.step(position);
        k++;
        next_step += step_us * 1e-6;
      } else {
        look();
        if (!have_offset && k >= 4) offset = round(seen() - position), have_offset = true;
        if (have_offset || k == 0) judgePosition();
        if (k > settle && last_look > 0 && ++looks > 2) {
          // the speed of a sensor that reads an angle covers min_elapsed_time at least
          judgeSpeed(want, fmin(1e-4, loop_us * 1e-6) );
          sum += v, count++;
        }
        last_look = at;
        next_loop += loop_us * 1e-6;
      }
    }
    t = end, wait_until(t);
    part = 0.5;
    if (judge_speed && count > 200 && !(fabs(sum / count - want) <= 0.01 * fabs(want) + (d.step_noise ? rad(4) / (count * loop_us * 1e-6) : 0)))
      fail(bad_v, first_v, "mean speed %.5g rad/s, %.5g expected", sum / count, want);
  }
  // nothing moves; last_us: time of one step before
  void rest(double s, double last_us) {
    const double from = t, end = t + s;
    const double zero = d.zero_after < 0 ? 2.6 * last_us * 1e-6 : d.zero_after;
    while (next_loop <= end) {
      wait_until(next_loop);
      look();
      judgePosition();
      if (next_loop - from > zero + 3e-4) judgeSpeed0();
      next_loop += loop_us * 1e-6;
    }
    t = end, wait_until(t);
  }
  void judgeSpeed0() { if (judge_speed && v != 0) fail(bad_v, first_v, "speed %.5g rad/s at standstill", v); }

  void report(const char* what, long bad, const char* first) {
    char name[120];
    snprintf(name, sizeof name, "%s: %s [%s]", d.name, what, kind);
    if (bad) check(false, name, "%ld of %ld readings wrong, first: %s", bad, samples, first);
    else if (note[0]) check(true, name, "noted: %s", note);
    else check(true, name, "%ld readings", samples);
  }
  ~Situation() {
    report("position", bad_p, first_p);
    if (judge_speed) report("speed", bad_v, first_v);
  }
};

// a clock that is about to pass a power of two: 2^32 is where micros() starts again at 0, 2^31 where a signed number
// that holds it becomes negative
static void clockBefore(double power, double s) {
  const double full = 4294967296.0;
  double ahead = fmod(power - s * 1e6 - micros(), full);
  if (ahead < 0) ahead += full;
  sim_clock_skip(ahead * 1e-6);
}

// what every sensor must do; Make: a new sensor, as after power-up
template <class Make> static void common(Make make, bool can_loop_slowly = true) {
  { auto d = make(); Situation s(*d, "usual"); s.move(400, d->usual_us); s.move(-800, d->usual_us); }
  { auto d = make(); Situation s(*d, "slow"); s.move(12, d->slow_us); s.rest(0.5, d->slow_us); s.move(-12, d->slow_us); }
  { auto d = make(); Situation s(*d, "standstill"); s.rest(0.3, 0);
    s.move(50, d->usual_us); s.rest(0.5, d->usual_us); s.move(-50, d->usual_us); s.rest(0.5, d->usual_us); }
  { auto d = make(); Situation s(*d, "long standstill");  // two hours, one look per minute
    s.move(50, d->usual_us);
    s.rest(0.3, d->usual_us);
    for (int k = 0; k < 120; k++) { sim_clock_skip(60); s.look(); s.judgePosition(); if (s.v != 0 && !s.bad_v) s.fail(s.bad_v, s.first_v, "speed %.5g rad/s after %d min at standstill", s.v, k + 1); }
    s.rest(0.1, 0);
    s.move(50, d->usual_us); }
  { auto d = make(); Situation s(*d, "reversal");
    for (int k = 0; k < 10; k++) { s.part = 0.1 + 0.08 * k; s.move(k % 2 ? -30 - k : 30, d->usual_us); } }
  { auto d = make(); Situation s(*d, "vibration");  // the shaft shakes on the limit between two positions
    s.move(6, d->usual_us);
    s.judge_speed = false;
    for (int k = 0; k < 1000; k++) s.move(k % 2 ? -1 : 1, 200);
    s.judge_speed = true;
    s.rest(0.3, 200);
    s.move(50, d->usual_us); }
  { auto d = make(); Situation s(*d, "zero crossing", 0);
    for (long k : {3L, 7L, 20L}) { s.move(-2 * k, d->usual_us); s.move(2 * k, d->usual_us); }
    s.judge_speed = false;
    for (int k = 0; k < 1001; k++) s.move(k % 2 ? 1 : -1, 200);
    s.judge_speed = true;
    s.rest(0.3, 200);
    s.move(d->steps + 50, d->usual_us); }
  { auto d = make(); Situation s(*d, "clock overflow");
    for (double p : {2147483648.0, 4294967296.0}) {
      for (bool moving : {true, false}) {  // the overflow comes in the middle of a movement, then of a standstill
        s.judge_speed = false;  // the jump of the clock itself is not judged
        clockBefore(p, moving ? 100 * d->usual_us * 1e-6 : 200 * d->usual_us * 1e-6 + 0.05);
        s.move(20, d->usual_us);
        s.judge_speed = true;
        s.move(180, d->usual_us);
        s.rest(0.3, d->usual_us);
        s.move(-200, d->usual_us);
      }
    } }
  { auto d = make(); Situation s(*d, "fast loop"); s.loop_us = 30; s.move(400, d->usual_us); s.move(-400, d->usual_us); }
  if (can_loop_slowly) { auto d = make(); Situation s(*d, "slow loop"); s.loop_us = 5000; s.move(4000, d->usual_us); s.move(-4000, d->usual_us); }
}
// far from the start, and at high speed
template <class Make> static void far(Make make, long turns) {
  { auto d = make(); Situation s(*d, "many turns"); s.judge_speed = false; s.move(turns * d->steps, d->fast_us);
    s.judge_speed = true; s.rest(0.3, d->usual_us); s.move(d->steps, d->usual_us); s.rest(0.3, d->usual_us); }
  { auto d = make(); Situation s(*d, "negative turns"); s.judge_speed = false; s.move(-turns * d->steps, d->fast_us);
    s.judge_speed = true; s.rest(0.3, d->usual_us); s.move(-d->steps, d->usual_us); s.rest(0.3, d->usual_us); }
}
template <class Make> static void high(Make make) {
  { auto d = make(); Situation s(*d, "high speed"); s.move(20000, d->fast_us); s.move(-20000, d->fast_us, 100); s.rest(0.3, d->fast_us); }
}

// all three signals at the same level: a hall sensor never gives it, a pulse of noise on one wire does
static void invalidState() {
  Hall d;
  Situation s(d, "invalid state");
  s.move(20, d.usual_us);
  for (int n = 0; n < 24; n++) {
    // in one position out of two a third wire changes to 111, in the others to 000
    d.pins(s.position & 1 ? 0 : 7);
    d.pins(Hall::code(s.position));
    s.move(n < 12 ? 7 : -7, d.usual_us);
    // the noise lasts until the shaft has entered the next position
    d.pins(s.position & 1 ? 0 : 7);
    s.position += n < 12 ? 1 : -1;
    d.pins(Hall::code(s.position));
    s.move(n < 12 ? 6 : -6, d.usual_us);
  }
}

// one interrupt is not served (another one was running, noise): the pin has changed, the library was not told. The position is
// judged again from the second step after it: the interrupts of that step can read all three pins.
static void missedInterrupt() {
  Hall d;
  Situation s(d, "missed interrupt");
  s.move(20, d.usual_us);
  for (int n = 0; n < 24; n++) {
    s.judge_position = s.judge_speed = false;
    d.deaf = true, s.move(n < 12 ? 1 : -1, d.usual_us), d.deaf = false;
    s.move(n < 12 ? 1 : -1, d.usual_us, 0);
    s.look();
    s.judge_position = true;
    s.move(n < 12 ? 2 : -2, d.usual_us);
    s.judge_speed = true;
    s.move(n < 12 ? 6 : -6, d.usual_us);
  }
}

// the rotor in each of the six positions at power-up: the angle must start within the first electrical turn
static void powerUp() {
  static Hall sensors[6];   // static, as in a sketch: what the constructor does not set is 0
  int wrong = 0;
  char first[160] = "";
  for (int k = 0; k < 6; k++) {
    Hall& d = sensors[k];
    d.place(k);
    d.hall.update();
    const double turns = d.hall.getPreciseAngle() / (2 * M_PI) * 7;   // electrical, 7 pole pairs
    if (!(turns >= 0 && turns < 1) && !wrong++) snprintf(first, sizeof first, ", first: hall state %d, angle %.3f electrical turns", Hall::code(k), turns);
  }
  check(!wrong, "Hall: position [power-up]", "%d of 6 rotor positions do not start between 0 and 1 electrical turn%s", wrong, first);
}

static void hall() {
  auto make = []() { return new Hall(); };
  auto polled = []() { return new Hall(false); };
  common(make);
  high(make);
  far(make, 6000);
  invalidState();
  missedInterrupt();
  powerUp();
  common(polled, false);  // a slow loop misses positions
}
static void encoder() {
  auto make = []() { return new Incremental(); };
  common(make);
  high(make);
  far([]() { return new Incremental(true, false, 25); }, 6000);
  {  // one count per line: the position is known to one line (4 steps)
    Incremental d(false);
    Situation s(d, "usual");
    s.loose = 4;
    for (int k = 0; k < 10; k++) s.move(k % 2 ? -800 : 402, d.usual_us, 12);
    s.rest(0.3, d.usual_us);
  }
}
static void encoderIndex() {
  {  // the first index makes its position the zero: the position jumps there, not the speed
    Incremental d(true, true);
    Situation s(d, "first index");
    const int before = d.encoder.needsSearch();
    s.move(d.index_at - 20, d.usual_us);
    s.judge_position = false;
    s.move(40, d.usual_us, 0);
    s.offset = round(s.seen() - s.position), s.judge_position = true;
    if (mod(s.position + (long)s.offset, d.steps) != 20) s.fail(s.bad_p, s.first_p, "%ld steps after the index, 20 expected", mod(s.position + (long)s.offset, d.steps));
    if (before != 1 || d.encoder.needsSearch()) s.fail(s.bad_p, s.first_p, "needsSearch() %d before the index and %d after, 1 and 0 expected", before, d.encoder.needsSearch());
    s.move(3 * d.steps, d.usual_us);
  }
  {
    Incremental d(true, true);
    Situation s(d, "first index backwards");
    s.move(-(d.steps - d.index_at) + 20, d.usual_us);
    s.judge_position = false;
    s.move(-40, d.usual_us, 0);
    s.offset = round(s.seen() - s.position), s.judge_position = true;
    if (mod(s.position + (long)s.offset, d.steps) != d.steps - 20) s.fail(s.bad_p, s.first_p, "%ld steps after the index, %ld expected", mod(s.position + (long)s.offset, d.steps), d.steps - 20);
    s.move(-3 * d.steps, d.usual_us);
  }
  {  // the index pulse is one step wide: seen from one side or from the other, one step of difference
    Incremental d(true, true);
    Situation s(d, "reversal");
    s.judge_position = false, s.move(d.index_at + 50, d.usual_us), s.judge_position = true;
    s.offset = round(s.seen() - s.position), s.loose = 1;
    for (int k = 0; k < 20; k++) s.move(k % 2 ? 100 : -100, d.usual_us);
    s.move(-3 * d.steps, d.usual_us), s.move(6 * d.steps, d.usual_us);
  }
  {  // pulses lost: the next index puts the position right again, the speed does not see it
    Incremental d(true, true);
    Situation s(d, "lost pulses");
    s.judge_position = false, s.move(d.index_at + 50, d.usual_us), s.judge_position = true;
    s.offset = round(s.seen() - s.position);
    for (int k = 0; k < 5; k++) {
      s.judge_position = s.judge_speed = false;
      d.deaf = true, s.move(12, d.usual_us), d.deaf = false;
      s.move(100, d.usual_us);
      s.judge_speed = true;
      s.move(d.steps - 100, d.usual_us);
      s.judge_position = true;
      s.move(d.steps - 100, d.usual_us);
    }
  }
}
static void magnetic() {
  auto make = []() { return new Absolute(); };
  common(make);
  // the largest movement between two calls that the library can follow is 0.2 turn: here 0.15 turn, both ways
  for (const char* kind : {"high speed", "many turns", "negative turns"}) {
    Absolute d;
    Situation s(d, kind);
    const long jump = 2457;
    const long turns = kind[0] == 'h' ? 100 : 6000;
    auto spin = [&](int way, long n) {
      for (long k = 0; k < n; k++) {
        s.position += way * jump, d.step(s.position);
        s.t = now() + 150e-6, wait_until(s.t);
        s.look(), s.judgePosition();
        if (k > 2) s.judgeSpeed(s.rad(way * jump / 150e-6), 150e-6);
      }
      s.next_loop = s.t + 150e-6;
    };
    spin(kind[0] == 'n' ? -1 : 1, turns * d.steps / jump);
    if (kind[0] == 'h') spin(-1, 2 * turns * d.steps / jump);
    s.rest(0.1, d.usual_us);
    s.move(d.steps, d.usual_us), s.move(-d.steps, d.usual_us);
  }
  {  // the class says that a negative angle is an error to ignore
    Absolute d;
    Situation s(d, "failed reading");
    bad_value = -1;
    for (int way : {1, -1}) for (int k = 0; k < 400; k++) {
      s.move(way * 170, d.usual_us);
      bad_reads = 1 + k % 3;
    }
  }
}

void setup() {
  Serial.begin(115200);
  switch ((int)sim_cfg("group", 0)) {
    case 30: hall(); break;
    case 31: encoder(); break;
    case 32: encoderIndex(); break;
    case 33: magnetic(); break;
  }
  Serial.println("DONE");
  sim_end();
}
void loop() {}
