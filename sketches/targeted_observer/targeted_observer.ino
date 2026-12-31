// The angle computed by the MXLEMMING observer of Arduino-FOC-drivers from exact voltages and currents (suite/targeted.py,
// docs/targeted.md). No motor turns: the voltages and currents of a motor that turns at a known speed are given to it,
// starting at a place where its flux is known. One group (sim_cfg "group") per run. Same output as sketches/targeted_math:
// CHECK <ok|FAIL> <function>[: what] [<kind of value>] | <detail>
#include <SimpleFOC.h>
#include <encoders/MXLEMMING_observer/MXLEMMINGObserverSensor.h>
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

// a current sense whose readings are given by the test
struct FakeSense : CurrentSense {
  PhaseCurrent_s now = {0, 0, 0};
  FakeSense() { driver_type = DriverType::BLDC; pinA = pinB = pinC = 1; }
  int init() override { return 1; }
  PhaseCurrent_s getPhaseCurrents() override { return now; }
};

// the hub motor of tests/motors.yaml
static const int PP = 15;
static const double R = 0.155, L = 0.4e-3, KV = 17.17;

static void turn(bool late, double speed) {
  BLDCMotor* motor = late ? new BLDCMotor(PP) : new BLDCMotor(PP, R, KV, L);
  MXLEMMINGObserverSensor observer(*motor);
  if (late) {   // values given after the observer is made, as a sketch does in setup() or a user with the Commander
    motor->phase_resistance = R;
    motor->phase_inductance = L;
    motor->KV_rating = KV;
  }
  FakeSense sense;
  motor->linkCurrentSense(&sense);
  observer.init();
  const double psi = 60 / (sqrt(3.0) * M_PI * KV * PP * 2), w = speed * PP, iq = speed > 0 ? 1 : -1;
  double worst = 0, th = 0;
  double last = sim_truth().t;
  for (int k = 0; k < 40000; k++) {   // 4 s
    delayMicroseconds(100);
    const double now = sim_truth().t, dt = now - last, mid = th + w * dt / 2;
    last = now;
    th += w * dt;
    // the voltage that held during this step, then the currents at its end
    motor->Ualpha = -(R * iq + w * psi) * sin(mid) - L * iq * w * cos(mid);
    motor->Ubeta = (R * iq + w * psi) * cos(mid) - L * iq * w * sin(mid);
    const double al = -iq * sin(th), be = iq * cos(th);
    sense.now = {(float)al, (float)(-al / 2 + sqrt(3.0) / 2 * be), (float)(-al / 2 - sqrt(3.0) / 2 * be)};
    observer.update();
    if (k < 20000) continue;   // the flux starts at 0: the observer needs some turns
    const double e = remainder(observer.electrical_angle - th, 2 * M_PI);
    if (!(fabs(e) <= worst)) worst = std::isnan(e) ? M_PI : fabs(e);
  }
  char name[120];
  snprintf(name, sizeof name, "MXLEMMING observer, motor values given %s: angle [%s]", late ? "after its constructor" : "before", speed > 0 ? "usual" : "negative");
  check(worst < 0.1, name, "largest error %.3f rad (electrical) at %g rad/s, flux linkage %.5f Wb (%.5f)", worst, speed, observer.flux_linkage, psi);
}

// ------------------------------------------------------------------------- one motor turning, in one situation
struct Values { const char* name; int pp; double R, L, KV; };
static const Values HUB = {"hub motor", PP, R, L, KV}, OUTRUNNER = {"outrunner", 7, 0.030, 14e-6, 294},
                    DRONE = {"drone motor", 7, 0.060, 15e-6, 1700};

struct Spin {
  const Values& m;
  const char* kind;
  BLDCMotor motor;
  MXLEMMINGObserverSensor observer;
  FakeSense sense;
  const double psi;
  double loop_us = 100, amps = 1, noise_a = 0;
  uint32_t draw = 1;
  double th = 0, turns0 = 0, al = 0, be = 0;  // electrical angle [rad]; where the count of the turns starts; last currents
  unsigned long last, calls = 0;
  bool judged = false;
  long n = 0, bad_a = 0, bad_t = 0, bad_v = 0;
  double worst_a = 0, worst_t = 0, worst_v = 0, at_a = 0, at_t = 0, at_v = 0;
  float v = 0;

  Spin(const Values& m, const char* kind)
      : m(m), kind(kind), motor(m.pp, m.R, m.KV, m.L), observer(motor), psi(60 / (sqrt(3.0) * M_PI * m.KV * m.pp * 2)) {
    motor.linkCurrentSense(&sense);
    motor.linkSensor(&observer);
    motor.sensor_direction = Direction::CW;  // as the README of the observer says
    motor.zero_electric_angle = 0;
    observer.init();
    last = micros();
  }
  // one turn of loop(), the motor at this mean speed [rad/s] since the last one
  void step(double speed) {
    sim_clock_skip(loop_us * 1e-6);
    // a little time of the model too: the simulator stops a program during which none passes
    if (++calls % 1000 == 0) delayMicroseconds(1);
    // the time the observer finds: whole microseconds (micros() itself takes no time here: micros_us 0)
    const unsigned long now = micros();
    const double dt = (unsigned)(now - last) * 1e-6, w = speed * m.pp, next = th + w * dt;
    const double iq = speed < 0 ? -amps : amps;
    // the mean voltage since the last call: R x mean current + change of the flux of the coils and of the magnets
    const double ic = fabs(w) > 1e-9 ? (sin(next) - sin(th)) / (w * dt) : cos(th), is = fabs(w) > 1e-9 ? -(cos(next) - cos(th)) / (w * dt) : sin(th);
    const double al1 = -iq * sin(next), be1 = iq * cos(next);
    motor.Ualpha = -m.R * iq * is + (m.L * (al1 - al) + psi * (cos(next) - cos(th))) / dt;
    motor.Ubeta = m.R * iq * ic + (m.L * (be1 - be) + psi * (sin(next) - sin(th))) / dt;
    al = al1, be = be1, th = next, last = now;
    sense.now = {(float)(al + noise()), (float)(-al / 2 + sqrt(3.0) / 2 * be + noise()), (float)(-al / 2 - sqrt(3.0) / 2 * be + noise())};
    observer.update();
    v = observer.getVelocity();
  }
  // of one current reading, evenly spread [A]; its own generator: the same numbers on every computer
  double noise() { draw = draw * 1664525u + 1013904223u; return noise_a * (draw / 2147483648.0 - 1); }
  double seen() { return observer.getPreciseAngle() * m.pp; }
  void judge() { judged = true; turns0 = 2 * M_PI * round((seen() - th) / (2 * M_PI)); }
  static void note(double err, double limit, long& bad, double& worst, double& at, double where) {
    if (!(err <= limit)) bad++;
    if (!(err <= worst)) worst = std::isnan(err) ? 1e9 : err, at = where;
  }
  // this long at this speed. settle: time before the speed is judged [s]
  void run(double seconds, double speed, double settle = 0.002) {
    const long count = lround(seconds / (loop_us * 1e-6));
    for (long k = 0; k < count; k++) {
      step(speed);
      if (!judged) continue;
      n++;
      const double t = k * loop_us * 1e-6, turn = th / (2 * M_PI * m.pp);
      // the angle the control uses, then the position with its turns
      note(fabs(remainder(motor.electricalAngle() - th, 2 * M_PI)), 0.15, bad_a, worst_a, at_a, turn);
      note(fabs(seen() - turns0 - th), 0.15 + 1e-7 * fabs(th), bad_t, worst_t, at_t, turn);
      if (t > settle) note(fabs(v - speed), 0.03 * fabs(speed) + 1e-4 / (loop_us * 1e-6), bad_v, worst_v, at_v, turn);
    }
  }
  void ramp(double from, double to, double seconds) {
    const int parts = 200;
    for (int k = 0; k < parts; k++) run(seconds / parts, from + (to - from) * (k + 0.5) / parts, 1e9);
  }
  // the flux of the observer starts at 0: some turns before anything is judged
  void start(double speed) { run(60 * 2 * M_PI / (fabs(speed) * m.pp), speed); judge(); }
  void result(const char* what, long bad, double worst, double at, const char* unit) {
    char name[120];
    snprintf(name, sizeof name, "MXLEMMING observer: %s [%s]", what, kind);
    check(!bad && n, name, "%s, %ld of %ld readings wrong, largest error %.4g %s at %.1f turns", m.name, bad, n, worst, unit, at);
  }
  ~Spin() {
    result("electrical angle", bad_a, worst_a, at_a, "rad");
    result("position", bad_t, worst_t, at_t, "rad (electrical)");
    result("speed", bad_v, worst_v, at_v, "rad/s");
  }
};

// the angle, the position and the speed over a movement: tests/targeted.yaml, observer_motion
static void motion() {
  { Spin s(HUB, "usual"); s.start(20); s.run(2, 20); }
  { Spin s(HUB, "negative"); s.start(-20); s.run(2, -20); }
  { Spin s(HUB, "slow"); s.start(1); s.run(4, 1); }
  { Spin s(HUB, "reversal"); s.start(10);
    for (int k = 0; k < 5; k++) { s.ramp(10, -10, 0.2); s.run(0.3, -10); s.ramp(-10, 10, 0.2); s.run(0.3, 10); } }
  { Spin s(HUB, "zero crossing"); s.start(10); s.run(0.6, 10);   // back and forth over the start of the first turn
    for (int k = 0; k < 5; k++) { s.ramp(10, -10, 0.1); s.run(1.5, -10); s.ramp(-10, 10, 0.1); s.run(1.5, 10); } }
  { Spin s(HUB, "clock overflow"); s.start(10);
    for (double p : {2147483648.0, 4294967296.0}) {
      s.judged = false;
      double ahead = fmod(p - 1e5 - micros() + 4294967296.0, 4294967296.0);
      sim_clock_skip(ahead * 1e-6);
      s.step(0), s.observer.i_alpha_prev = s.al, s.observer.i_beta_prev = s.be;  // the jump itself is not judged
      s.start(10);
      s.run(1, 10);
    } }
  { Spin s(HUB, "fast loop"); s.loop_us = 30; s.start(20); s.run(1, 20); s.ramp(20, -20, 0.2); s.run(1, -20); }
  // 7000 rpm, 100 us (the time measured on a B-G431B-ESC1)
  { Spin s(OUTRUNNER, "high speed"); s.amps = 20; s.start(733); s.run(1, 733); }
  { Spin s(OUTRUNNER, "high speed"); s.amps = 20; s.start(-733); s.run(1, -733); }
  // 330 us (an STM32F103), 5000 rpm: 69 electrical degrees between two calls
  { Spin s(OUTRUNNER, "slow loop"); s.loop_us = 330; s.amps = 20; s.start(520); s.run(1, 520); }
  // 6500 rpm in the same loop: 90 degrees; 24 000 rpm, 100 us: 101 degrees. Below 180 degrees there is only one answer
  { Spin s(OUTRUNNER, "large steps"); s.loop_us = 330; s.amps = 20; s.start(680); s.run(1, 680); }
  { Spin s(DRONE, "large steps"); s.amps = 5; s.start(2513); s.run(1, 2513); }
  // 20 minutes at 7000 rpm, with noise on the currents: rounding errors must not add up
  { Spin s(OUTRUNNER, "many turns"); s.loop_us = 230; s.amps = 20; s.noise_a = 0.1; s.start(733); s.run(1200, 733); }
}

// ------------------------------------------------------------------------- the voltage that the motor gives to the observer
struct FakeDriver : BLDCDriver {
  FakeDriver() { voltage_power_supply = voltage_limit = 24; initialized = true; }
  int init() override { return 1; }
  void enable() override {}
  void disable() override {}
  void setPwm(float, float, float) override {}
  void setPhaseState(PhaseState, PhaseState, PhaseState) override {}
};

// motor.Ualpha and Ubeta, the only voltages the observer reads, against the voltages set on the three phases
static void given_voltage(FOCModulationType modulation, const char* name, float uq) {
  BLDCMotor motor(PP, R, KV, L);
  FakeDriver driver;
  motor.linkDriver(&driver);
  motor.foc_modulation = modulation;
  double worst = 0, at = 0;
  for (int k = 0; k < 360; k++) {
    const double angle = (k + 0.5) * M_PI / 180;  // away from the limits of the sectors
    motor.setPhaseVoltage(uq, 0, angle);
    const double al = (2 * motor.Ua - motor.Ub - motor.Uc) / 3, be = (motor.Ub - motor.Uc) / sqrt(3.0);
    const double e = hypot(motor.Ualpha - al, motor.Ubeta - be) / hypot(al, be);
    if (!(e <= worst)) worst = std::isnan(e) ? 1e9 : e, at = k + 0.5;
  }
  char what[120];
  snprintf(what, sizeof what, "MXLEMMING observer, voltage given to it: %s [%s]", name, uq > 0 ? "usual" : "negative");
  // half: a phase left floating can be counted in several ways
  check(worst < 0.5, what, "largest error %.0f %% of the voltage on the phases, at %.1f electrical degrees", 100 * worst, at);
}

static void voltages() {
  for (float uq : {2.0f, -2.0f}) {
    given_voltage(FOCModulationType::SinePWM, "SinePWM", uq);
    given_voltage(FOCModulationType::SpaceVectorPWM, "SpaceVectorPWM", uq);
    given_voltage(FOCModulationType::Trapezoid_120, "Trapezoid_120", uq);
    given_voltage(FOCModulationType::Trapezoid_150, "Trapezoid_150", uq);
  }
}

void setup() {
  Serial.begin(115200);
  if (sim_cfg("group", 90) == 91) motion();
  else if (sim_cfg("group", 90) == 92) voltages();
  else for (bool late : {false, true}) for (double speed : {10.0, -10.0}) turn(late, speed);
  Serial.println("DONE");
  sim_end();
}
void loop() {}
