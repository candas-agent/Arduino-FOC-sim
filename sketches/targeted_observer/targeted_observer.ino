// The angle computed by the MXLEMMING observer of Arduino-FOC-drivers from exact voltages and currents (suite/targeted.py,
// docs/targeted.md). No motor turns: the voltages and currents of a motor that turns at a known speed are given to it,
// starting at a place where its flux is known. Same output as sketches/targeted_math:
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

void setup() {
  Serial.begin(115200);
  for (bool late : {false, true}) for (double speed : {10.0, -10.0}) turn(late, speed);
  Serial.println("DONE");
  sim_end();
}
void loop() {}
