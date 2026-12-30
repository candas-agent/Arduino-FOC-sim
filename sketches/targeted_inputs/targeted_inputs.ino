// The classes that take what the user gives them (suite/targeted.py, docs/targeted.md): StepDirListener (steps and direction from
// outside), GenericSensor and GenericCurrentSense (functions of the user). No motor turns. One group (sim_cfg "group") per run;
// output as in sketches/targeted_math: CHECK <ok|FAIL> <function>[: what] [<situation>] | <detail>
#include <SimpleFOC.h>
#include <PciManager.h>
#include <PciListenerImp.h>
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

// ------------------------------------------------------------------------------------------ steps and direction
static constexpr int STEP = 40, DIR = 41;
static const float per_step = _2PI / 200;
static StepDirListener steps(STEP, DIR, per_step), falling(STEP, DIR, per_step), software(STEP, DIR, per_step);
static void onStep() { steps.handle(); }
static void onFalling() { falling.handle(); }
static void onSoftware() { software.handle(); }
static PciListenerImp listener(STEP, onSoftware);   // as the example step_dir_listener_software_interrupt

static void send(long n, bool forward, unsigned half_us) {
  sim_pin(DIR, forward);
  for (long k = 0; k < n; k++) {
    delayMicroseconds(half_us);
    sim_pin(STEP, 1);
    delayMicroseconds(half_us);
    sim_pin(STEP, 0);
  }
}
static void step_dir() {
  float target = 0;
  steps.init();
  steps.enableInterrupt(onStep);
  steps.attach(&target);
  auto judge = [&](const char* what, const char* kind, long want) {
    char name[120];
    snprintf(name, sizeof name, "StepDirListener: %s [%s]", what, kind);
    const double angle = want * (double)per_step, tol = 1e-6 * fabs(angle) + 1e-6;
    check(steps.count == want && fabs(steps.getValue() - angle) <= tol && fabs(target - angle) <= tol, name,
          "count %ld (%ld sent), value %.6f and attached variable %.6f (%.6f expected)", (long)steps.count, want, steps.getValue(), target, angle);
  };
  judge("position", "0", 0);
  send(1, true, 50);
  judge("position", "usual", 1);
  send(999, true, 5);   // 100 000 steps per second
  judge("position", "usual", 1000);
  send(2500, false, 5);
  judge("position", "negative", -1500);
  for (int k = 0; k < 100; k++) send(k % 7, k & 1, 3);
  long want = -1500;
  for (int k = 0; k < 100; k++) want += k & 1 ? k % 7 : -(k % 7);
  judge("position", "reversal", want);
  for (int k = 0; k < 20; k++) { sim_pin(DIR, k & 1); delayMicroseconds(5); }   // the direction alone moves nothing
  judge("direction without a step", "usual", want);
  // homing, as the header says: "should be set to 0 for homing"
  steps.count = 0;
  send(3, true, 5);
  judge("position after count = 0", "usual", 3);
  // the count is exact, but how far is a single step still seen in the value (a float)?
  long blind = 0;
  for (long c = 1000; c < 2000000000L && !blind; c += c / 8) {
    steps.count = c;
    const float a = steps.getValue();
    steps.count = c + 1;
    if (steps.getValue() == a) blind = c;
  }
  check(true, "StepDirListener: one more step [large]", "noted: from %ld steps (%.0f turns here), one more step does not change the value (float)", blind, blind / 200.0);
  // a listener on the falling edge
  steps.init();
  target = 0;
  falling.init();
  falling.polarity = FALLING;
  falling.enableInterrupt(onFalling);
  send(250, true, 5);
  check(falling.count == 250, "StepDirListener: falling edge [usual]", "count %ld, 250 sent", (long)falling.count);
  // software interrupt of an Arduino Uno: called at the rising edge only
  software.init();
  PciManager.registerListener(&listener);
  send(250, false, 5);
  check(software.count == -250, "StepDirListener: software interrupt [usual]", "count %ld, -250 sent", (long)software.count);
}

// ------------------------------------------------------------------------------------------ functions of the user
static int inits, reads, reads_before_init, bad;
static double shaft;   // [turn]
static void onInit() { inits++; reads_before_init = reads; }
static float readShaft() {
  reads++;
  if (bad > 0) { bad--; return -1; }   // negative: the reading failed (Sensor.h)
  return (float)((shaft - floor(shaft)) * 2 * M_PI);
}
static void generic_sensor() {
  static GenericSensor given(readShaft, onInit), later, alone(readShaft);
  shaft = 0.4;
  given.init();
  check(inits == 1 && reads_before_init == 0, "GenericSensor: start function [usual]", "called %d times, %d readings before it", inits, reads_before_init);
  later.readCallback = readShaft;   // "they can be assigned directly" (example generic_sensor)
  later.initCallback = onInit;
  inits = 0;
  later.init();
  check(inits == 1, "GenericSensor: functions given after the constructor [usual]", "start function called %d times", inits);
  alone.init();
  for (GenericSensor* s : {&given, &later, &alone}) {
    s->update();
    check(fabs(s->getAngle() - 0.4 * _2PI) < 1e-5, "GenericSensor: angle [usual]", "%.5f rad, true %.5f", s->getAngle(), 0.4 * _2PI);
  }
  // the reading fails at power-up only: the angle and the speed must be right once it works
  const double at[] = {0.1, 0.4, 0.7, 0.9};
  double off = 0, off_at = 0, speed = 0, speed_at = 0;
  for (double x : at) for (int n = 1; n <= 6; n++) {
    static GenericSensor* s;
    delete s;
    s = new GenericSensor(readShaft);
    shaft = x;
    bad = n;
    s->init();
    double most = 0;
    for (int k = 0; k < 20; k++) {
      delay(1);
      s->update();
      if (!bad) most = max(most, fabs(s->getVelocity()));
    }
    const double e = s->getAngle() / _2PI - x;
    if (fabs(e) > fabs(off)) off = e, off_at = x;
    if (most > speed) speed = most, speed_at = x;
  }
  check(fabs(off) < 1e-4, "GenericSensor: position [reading failed at power-up]", "%.3f turn away for good, shaft at %.1f turn", off, off_at);
  check(speed < 0.1, "GenericSensor: speed at rest [reading failed at power-up]", "up to %.0f rad/s for one reading, shaft still at %.1f turn", speed, speed_at);
}

static double amps[3], zero[3];
static PhaseCurrent_s readAmps() {
  reads++;
  return {(float)(amps[0] + zero[0]), (float)(amps[1] + zero[1]), (float)(amps[2] + zero[2])};
}
static void generic_current_sense() {
  static GenericCurrentSense given(readAmps, onInit), later;
  later.readCallback = readAmps;
  later.initCallback = onInit;
  zero[0] = 0.3, zero[1] = -0.2, zero[2] = 0.07;
  for (GenericCurrentSense* s : {&given, &later}) {
    const bool first = s == &given;
    inits = reads = 0;
    amps[0] = amps[1] = amps[2] = 0;
    const int ok = s->init();
    check(ok == 1 && s->initialized && inits == 1 && reads_before_init == 0,
          first ? "GenericCurrentSense: start [usual]" : "GenericCurrentSense: functions given after the constructor [usual]",
          "init() returned %d, start function called %d times, %d readings before it", ok, inits, reads_before_init);
  }


  given.driver_type = DriverType::BLDC;
  // three sensors, then two (the third given as 0: "if no 3rd current sense set it to 0"), one electrical turn
  for (int two = 0; two < 2; two++) {
    if (two) { zero[2] = 0; given.init(); }
    double worst = 0, dq = 0;
    for (int k = 0; k < 360; k++) {
      const double el = (k + 0.37) * M_PI / 180, d = -0.4, q = 1.5, al = d * cos(el) - q * sin(el), be = d * sin(el) + q * cos(el);
      amps[0] = al, amps[1] = -al / 2 + sqrt(3.0) / 2 * be, amps[2] = two ? 0 : -al / 2 - sqrt(3.0) / 2 * be;
      const PhaseCurrent_s i = given.getPhaseCurrents();
      worst = max(worst, max(fabs(i.a - amps[0]), max(fabs(i.b - amps[1]), fabs(i.c - amps[2]))));
      const DQCurrent_s r = given.getFOCCurrents(el);
      dq = max(dq, max(fabs(r.d - d), fabs(r.q - q)));
    }
    amps[0] = amps[1] = amps[2] = 0;
    check(worst < 1e-3, two ? "GenericCurrentSense, 2 sensors: phase currents [usual]" : "GenericCurrentSense, 3 sensors: phase currents [usual]", "largest error %.5f A", worst);
    check(dq < 2e-3, two ? "GenericCurrentSense, 2 sensors: d and q currents [usual]" : "GenericCurrentSense, 3 sensors: d and q currents [usual]", "largest error %.5f A", dq);
  }
}

void setup() {
  Serial.begin(115200);
  switch ((int)sim_cfg("group", 0)) {
    case 130: step_dir(); break;
    case 131: generic_sensor(); break;
    case 132: generic_current_sense(); break;
  }
  Serial.println("DONE");
  sim_end();
}
void loop() {}
