// Motors driven up to their top speed on the angle of the SmoothingSensor (halls) or of the MXLEMMING observer of
// Arduino-FOC-drivers (suite/targeted.py, docs/targeted.md). Current control with a constant target, then speed control.
// The start is made with a magnetic sensor: neither of the two is made to start a motor well. From a third of the top speed on
// the motor only uses the tested sensor; the angle the control uses is compared with the true one.
//   group: 120 SmoothingSensor, 121 observer; way: direction
#include <SimpleFOC.h>
#include <encoders/smoothing/SmoothingSensor.h>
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

static BLDCDriver3PWM driver(9, 5, 6, 8);
static BLDCMotor* motor;
static HallSensor* halls;
static MagneticSensorSPI magnetic(AS5147_SPI, 10);
static void doA() { halls->handleA(); }
static void doB() { halls->handleB(); }
static void doC() { halls->handleC(); }

static double loop_us, top;
static double wrap(double a) { return remainder(a, 2 * M_PI); }

struct Seen {
  double sin_e = 0, cos_e = 0, worst = 0, at = 0, iq = 0, amps = 0, peak = 0, speed = 0, low = 1e9, high = -1e9;
  long n = 0;
  double mean() { return atan2(sin_e, cos_e); }
};
static double way = 1;
static const char* title(const char* what) {  // name of a check: a row per sensor and per step, a column per direction
  static char name[140];
  snprintf(name, sizeof name, "%s, %s [%s]", sim_cfg("group", 120) == 121 ? "MXLEMMING observer" : "SmoothingSensor", what, way > 0 ? "usual" : "negative");
  return name;
}
// loop() during this time; until: stop at this speed (0: no)
static Seen run(double seconds, double target, double until = 0) {
  Seen s;
  const double end = sim_truth().t + seconds;
  while (true) {
    const SimTruth x = sim_truth();  // loopFOC() reads its sensors now
    if (x.t >= end || (until && fabs(x.speed) >= until)) break;
    motor->loopFOC();
    const double e = wrap(motor->electrical_angle - x.angle_el);
    motor->move(target);
    const SimTruth y = sim_truth();
    const double a = hypot(y.id, y.iq);
    s.sin_e += sin(e), s.cos_e += cos(e), s.iq += y.iq, s.amps += a, s.speed += y.speed, s.n++;
    if (!(fabs(e) <= fabs(s.worst))) s.worst = e, s.at = y.speed;
    s.peak = fmax(s.peak, a), s.low = fmin(s.low, y.speed), s.high = fmax(s.high, y.speed);
    const double left = loop_us * 1e-6 - (sim_truth().t - x.t);
    if (left > 1e-6) delayMicroseconds((unsigned)lround(left * 1e6));
  }
  if (s.n) s.iq /= s.n, s.amps /= s.n, s.speed /= s.n;
  return s;
}

static void judgeAngle(const char* what, Seen& s, double mean_limit, double limit) {
  char name[100];
  snprintf(name, sizeof name, "%s: electrical angle", what);
  check(s.n && fabs(s.mean()) <= mean_limit && fabs(s.worst) <= limit, title(name),
        "mean error %.1f deg (limit %.0f), largest %.1f deg at %.0f rad/s (limit %.0f)", s.mean() * 180 / M_PI, mean_limit * 180 / M_PI,
        s.worst * 180 / M_PI, s.at, limit * 180 / M_PI);
}

void setup() {
  Serial.begin(115200);
  SimpleFOCDebug::enable(&Serial);
  const bool observing = sim_cfg("group", 120) == 121;
  const int pp = (int)sim_cfg("pp", 7);
  const double R = sim_cfg("R", 0.03), L = sim_cfg("L", 14e-6), KV = sim_cfg("kv", 294), supply = sim_cfg("vbus", 25.2), amps = sim_cfg("torque_a", 20);
  way = sim_cfg("way", 1);
  loop_us = sim_cfg("loop_us", 100);
  motor = new BLDCMotor(pp, R, KV, L);
  driver.voltage_power_supply = driver.voltage_limit = supply;
  driver.pwm_frequency = (long)sim_cfg("pwm", 20000);
  driver.init();
  motor->linkDriver(&driver);
  InlineCurrentSense* cs = new InlineCurrentSense((float)(sim_cfg("cs_gain", 0.5) * 1000), 14, 15, 16);
  cs->linkDriver(&driver);
  if (!cs->init()) check(false, "current sense init", "returned 0");
  cs->skip_align = true;
  motor->linkCurrentSense(cs);
  halls = new HallSensor(2, 3, 4, pp);
  halls->init();
  halls->enableInterrupts(doA, doB, doC);
  SmoothingSensor* smooth = new SmoothingSensor(*halls, *motor);
  MXLEMMINGObserverSensor* observer = new MXLEMMINGObserverSensor(*motor);
  observer->init();
  Sensor* tested = observing ? (Sensor*)observer : (Sensor*)smooth;
  magnetic.init();
  motor->linkSensor(&magnetic);
  motor->sensor_direction = Direction::CW;
  motor->zero_electric_angle = sim_cfg("true_zero", 0);
  motor->foc_modulation = FOCModulationType::SpaceVectorPWM;
  motor->torque_controller = TorqueControlType::foc_current;
  motor->controller = MotionControlType::torque;
  motor->voltage_limit = supply / _SQRT3;
  motor->current_limit = 1.5 * amps;
  motor->PID_current_q.P = motor->PID_current_d.P = sim_cfg("cur_p", 3);
  motor->PID_current_q.I = motor->PID_current_d.I = sim_cfg("cur_i", 300);
  motor->PID_current_q.output_ramp = motor->PID_current_d.output_ramp = 0;
  motor->LPF_current_q.Tf = motor->LPF_current_d.Tf = 0;
  motor->LPF_velocity.Tf = sim_cfg("vel_tf", 0.002);
  motor->init();
  if (!motor->initFOC()) check(false, "initFOC", "returned 0");
  top = supply * KV * _RPM_TO_RADS;

  // to a third of the top speed with the magnetic sensor
  run(5, way * amps, 0.3 * top);
  // the observer finds the flux in a few turns; the smoothing uses the speed measured before
  const double t0 = sim_truth().t;
  while (sim_truth().t < t0 + 0.02) {
    tested->update();
    run(loop_us * 0.9e-6, way * amps * 0.1);
  }
  // the zero of the tested sensor: 0 for the observer (its README), what the alignment finds for the halls: the middle of a
  // position is on the angle of the rotor
  motor->linkSensor(tested);
  motor->sensor_direction = observing ? Direction::CW : Direction::CCW;
  motor->zero_electric_angle = observing ? 0 : sim_cfg("hall_zero", 2 * M_PI / 3);
  run(0.05, 0);  // the filter of the speed settles on the new sensor

  Seen up = run(sim_cfg("run_s", 0.4), way * amps, 0.85 * top);
  judgeAngle("speeding up", up, 0.17, 0.52);
  check(up.n && way * up.iq >= 0.95 * up.amps && way * up.iq > 0.7 * amps, title("speeding up: torque current"),
        "%.2f A of q current for %.2f A in the motor, target %.1f A; highest %.1f A", up.iq, up.amps, way * amps, up.peak);
  Seen last = run(0.3, way * amps);
  judgeAngle("top speed", last, 0.35, 0.79);
  check(fabs(last.high * (way > 0) + last.low * (way < 0)) >= 0.9 * top, title("top speed: reached"), "%.0f rad/s, %.0f without load; highest current %.1f A",
        way > 0 ? last.high : last.low, top, last.peak);

  // speed control, well below the top speed
  motor->PID_velocity.P = sim_cfg("vel_p", 0.05), motor->PID_velocity.I = sim_cfg("vel_i", 0.5), motor->PID_velocity.output_ramp = 0;
  motor->PID_velocity.limit = amps;
  motor->controller = MotionControlType::velocity;
  for (double part : {0.7, 0.4}) {
    run(0.5, way * part * top);
    Seen v = run(0.2, way * part * top);
    char name[80];
    snprintf(name, sizeof name, "speed control, %.0f %% of the top speed", part * 100);
    judgeAngle(name, v, 0.17, 0.52);
    snprintf(name, sizeof name, "speed control, %.0f %% of the top speed: speed", part * 100);
    check(fabs(v.speed - way * part * top) <= 0.02 * part * top && v.high - v.low <= 0.1 * part * top, title(name), "%.1f rad/s (%.1f to %.1f), target %.1f; highest current %.1f A",
          v.speed, v.low, v.high, way * part * top, v.peak);
  }
  Serial.println("DONE");
  sim_end();
}
void loop() {}
