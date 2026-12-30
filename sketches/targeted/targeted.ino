// Targeted test of one calibration of the library (suite/targeted.py, tests/targeted.yaml, docs/targeted.md).
// One case = one run: the hardware is wired in one of the ways the library says it corrects, the calibration runs,
// its result is compared with the true state of the model, and the run STOPS THERE if it is wrong. If it is right,
// the motor turns for a moment and the measured values are compared with the true ones.
// One build for every case: motor, sensor and wiring come from the scenario file (sim_cfg).
//   kind: 0 BLDC motor, 1 stepper on a 4PWM driver, 2 hybrid stepper on the 3PWM driver
//   six_pwm: 1 = BLDCDriver6PWM instead of BLDCDriver3PWM; modulation_align, modulation: FOCModulationType
//   during the alignment, then for the rest
//   sensor: 0 magnetic (SPI), 1 encoder, 2 encoder with index, 3 hall, 4 magnetic I2C (i2c_chip), 5 magnetic analog,
//           6 magnetic PWM with interrupts, 7 magnetic PWM read by pulseIn(), 8 GenericSensor, 9 LinearHall
//           (sketches/targeted_linear_hall)
//   leave_open: 1 = the motor then turns in open loop, and the command MC2 must hold it where it is
//   reinit: 1 = once the motor has turned, the command MFR calibrates again and everything is checked a second time
//   cs: 0 = sensor alignment case, no current sense, voltage torque control;
//       1 = current sense case: sensor alignment skipped (true values), only the current sense alignment runs
//   low_side: 1 = LowsideCurrentSense instead of InlineCurrentSense; generic_cs: 1 = GenericCurrentSense
// Each check prints one line, read by suite/targeted.py:
//   CHECK <ok|FAIL> <name> | <detail>
#include <SimpleFOC.h>
#include <stdarg.h>
#include <PciManager.h>
#include <PciListenerImp.h>
#include "sim_truth.h"

static FOCMotor* motor;
static BLDCDriver* driver3 = nullptr;
static StepperDriver4PWM* driver4 = nullptr;
static Sensor* sensor;
static Encoder* encoder;
static HallSensor* hall;
static CurrentSense* cs = nullptr;
static int kind, sensor_kind;

static MagneticSensorPWM* pwm;
void magPWM() { pwm->handlePWM(); }
void encA() { encoder->handleA(); }
void encB() { encoder->handleB(); }
void encI() { encoder->handleIndex(); }
void hallA() { hall->handleA(); }
void hallB() { hall->handleB(); }
void hallC() { hall->handleC(); }

// the functions a user writes for GenericSensor (as in the example of the library) and for GenericCurrentSense [A]
static float readAngle() { return analogRead(A1) * _2PI / 1024.0f; }
static PhaseCurrent_s readCurrents() {
  float x[3];
  const char* key[3] = {"cs_pin_1", "cs_pin_2", "cs_pin_3"};
  for (int k = 0; k < 3; k++) {
    const int pin = (int)sim_cfg(key[k], -1);
    x[k] = pin < 0 ? 0 : analogRead(pin) * (5.0f / 4096) / (float)sim_cfg("cs_gain", 0.5);
  }
  return {x[0], x[1], x[2]};
}

static bool failed = false, keep_on = false;  // keep_on: a wrong check does not stop the run yet
static void check(bool ok, const char* name, const char* fmt, ...) {
  char detail[300], line[400];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s | %s", ok ? "ok" : "FAIL", name, detail);
  Serial.println(line);
  failed |= !ok;
  if (failed && !keep_on) sim_end();  // the rest of the case would only measure the consequences
}
static bool within(double x, double target, double tol) { return fabs(x - target) <= tol; }  // false for NaN

// calls step() every 100 us for s seconds
template <class F> static void run(double s, F step) {
  const double end = sim_truth().t + s;
  while (sim_truth().t < end) {
    const double t0 = sim_truth().t;
    step();
    const double left = 100e-6 - (sim_truth().t - t0);
    if (left > 0.5e-6) delayMicroseconds((unsigned)(left * 1e6 + 0.5));
  }
}

static double angleError() {
  return remainder((double)motor->electricalAngle() - sim_truth().angle_el, 2 * M_PI);
}

static void build() {
  const int pp = (int)sim_cfg("pp", 11);
  const float supply = sim_cfg("vbus", 12);
  if (kind == 1) {
    motor = new StepperMotor(pp);
    driver4 = new StepperDriver4PWM(9, 5, 10, 6, 8);
    driver4->voltage_power_supply = supply;
    driver4->init();
    static_cast<StepperMotor*>(motor)->linkDriver(driver4);
  } else {
    if (sim_cfg("six_pwm", 0) != 0) {
      BLDCDriver6PWM* d = new BLDCDriver6PWM(5, 7, 6, 11, 9, 12, 8);
      d->dead_zone = sim_cfg("dead_zone", 0.02);
      driver3 = d;
    } else {
      driver3 = new BLDCDriver3PWM(9, 5, 6, 8);
    }
    driver3->voltage_power_supply = supply;
    driver3->init();
    if (kind == 2) {
      HybridStepperMotor* m = new HybridStepperMotor(pp);
      m->linkDriver(driver3);
      motor = m;
    } else {
      BLDCMotor* m = new BLDCMotor(pp);
      m->linkDriver(driver3);
      motor = m;
    }
  }
  if (sensor_kind == 0) {
    MagneticSensorSPI* s = new MagneticSensorSPI(AS5147_SPI, 10);
    s->init();
    sensor = s;
  } else if (sensor_kind == 4) {
    MagneticSensorI2C* s = new MagneticSensorI2C(sim_cfg("i2c_chip", 1) == 2 ? AS5048_I2C : AS5600_I2C);
    Wire.setClock(400000);
    s->init();
    sensor = s;
  } else if (sensor_kind == 5) {
    MagneticSensorAnalog* s = new MagneticSensorAnalog(A1, 14, 1020);
    s->init();
    sensor = s;
  } else if (sensor_kind == 8) {
    GenericSensor* s = new GenericSensor(readAngle);
    s->init();
    sensor = s;
#ifdef LINEAR_HALL
  } else if (sensor_kind == 9) {
    sensor = linearHall();
#endif
  } else if (sensor_kind >= 6) {
    pwm = new MagneticSensorPWM(2, 920, 4351, 128, 4223);
    pwm->init();
    if (sensor_kind == 6) pwm->enableInterrupt(magPWM);
    else pwm->timeout_us = 2400;  // two periods (sketches/targeted_reading)
    sensor = pwm;
  } else if (sensor_kind == 3) {
    hall = new HallSensor(2, 3, 4, pp);
    hall->init();
    hall->enableInterrupts(hallA, hallB, hallC);
    sensor = hall;
  } else {
    encoder = sensor_kind == 2 ? new Encoder(2, 3, sim_cfg("ppr", 2048), A1) : new Encoder(2, 3, sim_cfg("ppr", 2048));
    encoder->init();
    encoder->enableInterrupts(encA, encB);
    if (sensor_kind == 2) PciManager.registerListener(new PciListenerImp(encoder->index_pin, encI));
    sensor = encoder;
  }
  motor->linkSensor(sensor);
  motor->voltage_sensor_align = sim_cfg("align_v", 3);
  motor->velocity_index_search = sim_cfg("index_speed", 3);
  motor->voltage_limit = sim_cfg("voltage_limit", 6);
  motor->current_limit = sim_cfg("current_limit", 2);
  motor->velocity_limit = 1000;
  motor->PID_velocity.P = sim_cfg("vel_p", 0.2);
  motor->PID_velocity.I = sim_cfg("vel_i", 2);
  motor->PID_velocity.D = 0;
  motor->LPF_velocity.Tf = 0.01f;
  motor->foc_modulation = (FOCModulationType)(int)sim_cfg("modulation_align", 0);
  motor->useMonitoring(Serial);
}

// ------------------------------------------------------------------------------------------ sensor alignment
static void sensorChecks(const char* again);
static Commander* command;
static void onMotor(char* text) { command->motor(motor, text); }
// MFR while the motor turns: calibrates again, then the motor must stand still (the command sets the target to 0)
static void calibrateAgain() {
  command = new Commander(Serial);
  command->add('M', onMotor, "motor");
  run(1, [&]() { motor->loopFOC(); motor->move(sim_cfg("speed", 10)); });
  motor->foc_modulation = (FOCModulationType)(int)sim_cfg("modulation_align", 0);
  motor->zero_electric_angle += 1;   // the sensor has moved on its shaft, say: the command must find the zero again
  char text[] = "MFR\n", off[] = "ME0\n", on[] = "ME1\n";
  if (sim_cfg("reinit", 0) == 2) { motor->zero_electric_angle -= 1; command->run(off); delay(2500); motor->target = 0; command->run(on); }  // to compare: off and on again
  else command->run(text);
  check(motor->motor_status == FOCMotorStatus::motor_ready, "initFOC, second", "motor_status %d after MFR", (int)motor->motor_status);
  double most = 0;
  const double from = sim_truth().angle_el;
  run(0.5, [&]() { motor->loopFOC(); motor->move(); most = max(most, fabs(sim_truth().speed)); });
  keep_on = true;  // the second calibration is judged all the same
  check(most < 0.1 * sim_cfg("speed", 10), "stands still, second", "target %g after MFR: speed up to %.2f rad/s, moved %.2f turn (speed before %g rad/s)",
        motor->target, most, (sim_truth().angle_el - from) / sim_cfg("pp", 11) / (2 * M_PI), sim_cfg("speed", 10));
  keep_on = failed = false;
  sensorChecks(", second");
}
// MC2 while the motor turns in open loop: the library takes the angle of that moment as the target, the motor stays there
static void leaveOpenLoop() {
  command = new Commander(Serial);
  command->add('M', onMotor, "motor");
  motor->velocity_limit = 2 * sim_cfg("speed", 10);
  motor->P_angle.P = 5;
  const double speed = sim_cfg("speed", 10) * sim_cfg("way", 1);
  char open[] = "MC3\n", angle[] = "MC2\n";
  motor->move(0);
  command->run(open);
  motor->voltage_limit = sim_cfg("align_v", 3);
  motor->target = speed;
  run(3, [&]() { motor->loopFOC(); motor->move(); });
  const double from = sim_truth().angle_el, sensor_at = motor->shaftAngle();
  command->run(angle);
  const double target = motor->target;
  run(2, [&]() { motor->loopFOC(); motor->move(); });
  const double moved = (sim_truth().angle_el - from) / sim_cfg("pp", 11);
  check(fabs(moved) < 0.5, "stays in place after the open loop", "target %.2f rad, sensor at %.2f rad: the motor turned %.2f rad in 2 s", target, sensor_at, moved);
}
static void sensorCase() {
  motor->controller = MotionControlType::velocity;
  motor->torque_controller = TorqueControlType::voltage;
  motor->init();
#ifdef LINEAR_HALL
  linearHallCentres(motor);
#endif
  const int ok = motor->initFOC();
  check(ok, "initFOC", "returned %d", ok);
  sensorChecks("");
  if (sim_cfg("reinit", 0) != 0) calibrateAgain();
  if (sim_cfg("leave_open", 0) != 0) leaveOpenLoop();
}
// again: added to the names of the checks after a second calibration
static void sensorChecks(const char* again) {
  char name[80];
  auto named = [&](const char* what) { snprintf(name, sizeof name, "%s%s", what, again); return name; };
  const int dir = (int)motor->sensor_direction, want = (int)sim_cfg("true_dir", 1);
  check(dir == want, named("sensor direction"), "found %s, true %s", dir == Direction::CW ? "CW" : dir == Direction::CCW ? "CCW" : "unknown",
        want == Direction::CW ? "CW" : "CCW");
  // the zero angle, judged on the electrical angle the library computes with it, the rotor at rest
  sensor->update();
  const double tol = sim_cfg("angle_tol", 0.15), e0 = angleError();
  check(within(e0, 0, tol), named("electrical angle at rest"), "error %.3f rad (tolerance %.3f)", e0, tol);
  motor->foc_modulation = (FOCModulationType)(int)sim_cfg("modulation", 0);
  const double speed = sim_cfg("speed", 10);
  for (int k = 0; k < 2; k++) {
    const double target = k ? -speed : speed;
    auto step = [&]() { motor->loopFOC(); motor->move(target); };
    run(sim_cfg("run_s", 1.0), step);
    double n = 0, e = 0;
    const SimTruth a = sim_truth();
    run(sim_cfg("run_s", 1.0) / 2, [&]() { step(); e += angleError(); n++; });
    const SimTruth b = sim_truth();
    const double mean = (b.angle_el - a.angle_el) / (b.t - a.t) / sim_cfg("pp", 11);
    const char* sgn = k ? "backward" : "forward";
    snprintf(name, sizeof name, "electrical angle turning %s%s", sgn, again);
    check(within(e / n, 0, tol), name, "mean error %.3f rad (tolerance %.3f)", e / n, tol);
    snprintf(name, sizeof name, "speed %s%s", sgn, again);
    check(within(mean, target, 0.1 * speed), name, "true mean %.2f rad/s, target %.2f", mean, target);
  }
}

// ------------------------------------------------------------------------------------------ current sense
static void setLegs(double a, double b, double c) {
  if (kind == 1) driver4->setPwm(a, b);
  else driver3->setPwm(a, b, c);
}
// mean of n readings of the library minus the true currents at the same instants
struct CsError { double a = 0, b = 0, c = 0, ta = 0, tb = 0, tc = 0; };
static CsError csError(int n) {
  CsError e;
  for (int i = 0; i < n; i++) {
    const PhaseCurrent_s m = cs->getPhaseCurrents();
    SimTruth x = sim_truth();
    if (sim_cfg("low_side", 0) != 0) {  // the ADC sampled earlier, at another point of the ripple of the PWM
      x.ia = sim_low_side_current(0); x.ib = sim_low_side_current(1); x.ic = sim_low_side_current(2);
    }
    // a phase that is not measured reads exactly 0 (its pin is _NC): not compared
    e.a += (cs->pinA == _NC ? 0 : m.a - x.ia) / n; e.ta += x.ia / n;
    e.b += (cs->pinB == _NC ? 0 : m.b - x.ib) / n; e.tb += x.ib / n;
    e.c += (cs->pinC == _NC ? 0 : m.c - x.ic) / n; e.tc += x.ic / n;
    delayMicroseconds(100);
  }
  return e;
}
static void csCheck(const char* name, double tol) {
  const CsError e = csError(200);
  check(within(e.a, 0, tol) && within(e.b, 0, tol) && within(e.c, 0, tol), name,
        "read - true: A %.3f, B %.3f, C %.3f A; true: A %.3f, B %.3f, C %.3f A (tolerance %.3f)%s%s%s", e.a, e.b, e.c,
        e.ta, e.tb, e.tc, tol, cs->pinA == _NC ? "; A not measured" : "", cs->pinB == _NC ? "; B not measured" : "",
        kind != 1 && cs->pinC == _NC ? "; C not measured" : "");
}
// same with a voltage on one leg, one check per measured phase; stops after the three if one is wrong
static void csCheckPhases(char leg, double tol) {
  const CsError e = csError(200);
  const double err[3] = {e.a, e.b, e.c}, truth[3] = {e.ta, e.tb, e.tc};
  const int pin[3] = {cs->pinA, cs->pinB, kind == 1 ? _NC : cs->pinC};
  keep_on = true;
  for (int k = 0; k < 3; k++) {
    if (pin[k] == _NC) continue;
    char name[60];
    snprintf(name, sizeof name, "current of phase %c, voltage on %c", 'A' + k, leg);
    check(within(err[k], 0, tol), name, "read %.3f A, true %.3f A (tolerance %.3f)", truth[k] + err[k], truth[k], tol);
  }
  keep_on = false;
  if (failed) sim_end();
}
static void currentCase() {
  // the pins given to the library, in its order A, B, C (-1: _NC); which leg each one really measures is in the wiring
  int pin[3];
  const char* key[3] = {"cs_pin_1", "cs_pin_2", "cs_pin_3"};
  for (int k = 0; k < 3; k++) { pin[k] = (int)sim_cfg(key[k], -1); if (pin[k] < 0) pin[k] = _NC; }
  const float mv_per_a = sim_cfg("cs_gain", 0.5) * 1000;
  if (sim_cfg("low_side", 0) != 0) cs = new LowsideCurrentSense(mv_per_a, pin[0], pin[1], pin[2]);
  else if (sim_cfg("generic_cs", 0) != 0) cs = new GenericCurrentSense(readCurrents);
  else cs = new InlineCurrentSense(mv_per_a, pin[0], pin[1], pin[2]);
  cs->pinA = pin[0]; cs->pinB = pin[1]; cs->pinC = pin[2];  // for the checks below (the generic class does not use them)
  cs->linkDriver(kind == 1 ? (FOCDriver*)driver4 : (FOCDriver*)driver3);
  const int ok_init = cs->init();
  check(ok_init, "current sense init", "returned %d", ok_init);
  if (kind == 2) static_cast<HybridStepperMotor*>(motor)->linkCurrentSense(cs);  // not virtual: sets the driver type
  else motor->linkCurrentSense(cs);
  motor->controller = MotionControlType::torque;
  motor->torque_controller = TorqueControlType::foc_current;
  motor->PID_current_q.P = motor->PID_current_d.P = sim_cfg("cur_p", 3);
  motor->PID_current_q.I = motor->PID_current_d.I = sim_cfg("cur_i", 300);
  motor->LPF_current_q.Tf = motor->LPF_current_d.Tf = 0;
  motor->sensor_direction = sim_cfg("true_dir", 1) > 0 ? Direction::CW : Direction::CCW;
  motor->zero_electric_angle = sim_cfg("true_zero", 0);
  motor->init();
  const double lsb = 5.0 / 4096 / sim_cfg("cs_gain", 0.5), noise = sim_cfg("cs_noise", 0);
  // zero: quantisation, plus the averages of the noise (1000 readings in the library, 200 here), 4 sigma
  const double tol0 = lsb + 4 * noise * sqrt(1.0 / 1000 + 1.0 / 200);
  setLegs(0, 0, 0);
  delay(50);
  csCheck("offsets after init", tol0);
  const int ok = motor->initFOC();
  check(ok, "initFOC", "returned %d", ok);
  delay(100);  // the alignment current decays
  csCheck("zero current after alignment", tol0);
  // one leg after the other: every measured phase must read its own current with its own sign
  const double v = sim_cfg("align_v", 3), tol = tol0 + 0.02 * sim_cfg("cs_check_a", 0.4);
  for (int k = 0; k < (kind == 1 ? 2 : 3); k++) {
    setLegs(k == 0 ? v : 0, k == 1 ? v : 0, k == 2 ? v : 0);
    delay(300);
    csCheckPhases('A' + k, tol);
  }
  setLegs(0, 0, 0);
  delay(100);
  // closed loop, rotor held: the true torque current follows the target, and the library reads the true d and q currents
  sim_load(1000);
  const double target = sim_cfg("torque_a", 0.3);
  for (int k = 0; k < 2; k++) {
    const double sp = k ? -target : target;
    auto step = [&]() { motor->loopFOC(); motor->move(sp); };
    run(sim_cfg("torque_s", 0.05), step);
    double n = 0, iq = 0, id = 0, eq = 0, ed = 0;
    run(sim_cfg("torque_s", 0.05), [&]() {
      step();
      const DQCurrent_s m = cs->getFOCCurrents(motor->electricalAngle());
      const SimTruth x = sim_truth();
      iq += x.iq; id += x.id; eq += m.q - x.iq; ed += m.d - x.id; n++;
    });
    char name[60];
    snprintf(name, sizeof name, "torque current %s", k ? "negative" : "positive");
    const double t = tol0 + 0.1 * target;
    check(within(iq / n, sp, t) && within(id / n, 0, t) && within(eq / n, 0, t) && within(ed / n, 0, t), name,
          "target %.3f A, true q %.3f, true d %.3f; read - true: q %.3f, d %.3f (tolerance %.3f)", sp, iq / n, id / n,
          eq / n, ed / n, t);
  }
}

void setup() {
  Serial.begin(115200);
  SimpleFOCDebug::enable(&Serial);
  kind = (int)sim_cfg("kind", 0);
  sensor_kind = (int)sim_cfg("sensor", 0);
#ifdef LINEAR_HALL
  if (linearHallReading()) return;
#endif
  build();
  if (sim_cfg("cs", 0) != 0) currentCase(); else sensorCase();
  Serial.println("DONE");
  sim_end();
}
void loop() {}
