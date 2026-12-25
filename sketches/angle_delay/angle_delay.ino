// Delay between the angle reading and the voltage at high speed: how much torque per ampere it costs, and what an
// advance of the voltage angle (FOCMotor::voltage_delay) gives back. The simulator imposes the speed (dynamometer);
// everything is chosen in the scenario file (sim_cfg). Driven by experiments/angle_delay.py.
#include <SimpleFOC.h>
#include "encoders/smoothing/SmoothingSensor.h"
#include "encoders/MXLEMMING_observer/MXLEMMINGObserverSensor.h"
#include "sim_truth.h"

float wrapPi(float a) { a = fmodf(a, _2PI); return a > _PI ? a - _2PI : a < -_PI ? a + _2PI : a; }

BLDCDriver3PWM driver(9, 10, 11, 8);
LowsideCurrentSense cs(10.0f, A0, A1, A2);  // 10 mV/A
BLDCMotor motor(7);
HallSensor hall(2, 3, 4, 7);
void doA() { hall.handleA(); }
void doB() { hall.handleB(); }
void doC() { hall.handleC(); }
SmoothingSensor smooth(hall, motor);
MXLEMMINGObserverSensor observer(motor);

struct IdealSensor : Sensor {
  void init() override { Sensor::init(); }
  float getSensorAngle() override {
    double a = fmod(sim_truth().angle_el / motor.pole_pairs, 2 * PI);
    return a < 0 ? a + 2 * PI : a;
  }
} ideal;

// A sensor whose angle is an electrical angle computed at each update, 0 = rotor d axis on phase A
struct ElectricalSensor : Sensor {
  float el = 0;
  int sign = 1;  // -1: turns the other way round, as the halls here
  virtual float compute() = 0;
  void update() override {
    const float next = compute();
    float mech = angle_prev + sign * wrapPi(next - el) / motor.pole_pairs;
    el = next;
    if (mech >= _2PI) { mech -= _2PI; full_rotations++; }
    if (mech < 0) { mech += _2PI; full_rotations--; }
    angle_prev = mech;
    angle_prev_ts = _micros();
  }
  float getSensorAngle() override { return angle_prev; }
  void init() override { el = 0; angle_prev = 0; angle_prev_ts = vel_angle_prev_ts = _micros(); }
};

float observer_shift = 0;  // [s] the observer integrates the last voltage written, which is not applied yet: it is
                           // ahead by about that time. Taken off here
float observerAngle() {
  observer.update();
  return observer.electrical_angle - motor.shaft_velocity * motor.pole_pairs * observer_shift;
}
struct ObserverSensor : ElectricalSensor {
  float compute() override { return observerAngle(); }
} observer_only;

// Halls at low speed, observer at high speed, progressive between blend_lo and blend_hi [rad/s]. Above blend_hi both
// should be right: the halls are declared faulty, and not used any more, while their distance to the observer (mean
// over about 20 ms: a cut wire is wrong only part of the turn, a shock lasts a few ms) stays large.
struct HallObserver : ElectricalSensor {
  float lo = 100, hi = 200;
  bool detect = true, hall_bad = false;
  float gap = 0;  // mean distance [rad]
  unsigned long gap_ts = 0;
  float hall_zero = 0;
  float compute() override {
    const float o = observerAngle();
    smooth.update();
    const float h = -smooth.getMechanicalAngle() * motor.pole_pairs - hall_zero;
    float w = _constrain((fabsf(motor.shaft_velocity) - lo) / (hi - lo), 0.0f, 1.0f);
    const float diff = wrapPi(o - h);
    const unsigned long now = _micros();
    if (w >= 1) {
      gap += (_constrain(fabsf(diff), 0.0f, _PI_3) - gap) * _constrain((now - gap_ts) / 20e3f, 0.0f, 1.0f);
      if (detect && gap > 0.35f) hall_bad = true;   // 20 deg
      if (gap < 0.17f) hall_bad = false;            // 10 deg: they agree again
    }
    gap_ts = now;
    if (hall_bad) w = 1;
    return h + w * diff;
  }
} both;

int kind;         // 0 ideal, 1 halls, 2 smoothed halls, 3 observer, 4 halls + observer
int mode;         // 0 voltage, 1 estimated current, 2 current loop
float i_target;   // [A]
float uq = 0;
unsigned long uq_ts = 0;
double err_s = 0, err_c = 0, err_max = 0;
long err_n = 0, loops = 0;
double t0, next_print;

void setup() {
  Serial.begin(115200);
  kind = (int)sim_cfg("kind", 0);
  mode = (int)sim_cfg("mode", 2);
  i_target = sim_cfg("i_target", 20);
  const float vbus = sim_cfg("vbus", 25.2);
  motor.pole_pairs = (int)sim_cfg("pp", 7);
  hall.cpr = 6 * motor.pole_pairs;
  driver.voltage_power_supply = driver.voltage_limit = vbus;
  driver.pwm_frequency = (long)sim_cfg("pwm", 20000);
  driver.init();
  motor.linkDriver(&driver);
  cs.linkDriver(&driver);
  cs.init();
  cs.skip_align = true;
  motor.linkCurrentSense(&cs);
  motor.phase_resistance = sim_cfg("R", 0.03) * sim_cfg("known_r", 1);
  motor.phase_inductance = sim_cfg("L", 14e-6) * sim_cfg("known_l", 1);
  motor.axis_inductance = {motor.phase_inductance, motor.phase_inductance};
  motor.KV_rating = sim_cfg("kv", 294) * sim_cfg("known_kv", 1);
  motor.sensor_direction = Direction::CW;
  motor.zero_electric_angle = 0;
  hall.init();
  hall.enableInterrupts(doA, doB, doC);
  const float hall_zero = 2 * PI / 3;
  both.hall_zero = hall_zero;
  both.lo = sim_cfg("blend_lo", 100);
  both.hi = sim_cfg("blend_hi", 200);
  both.detect = sim_cfg("detect", 1) != 0;
  observer_shift = sim_cfg("observer_shift", 0);
  if (kind == 1 || kind == 2) { motor.sensor_direction = Direction::CCW; motor.zero_electric_angle = hall_zero; }
  // the smoothing of the halls uses the direction of the motor: the mixed sensor turns as the halls
  if (kind == 4) { motor.sensor_direction = Direction::CCW; both.sign = -1; }
  Sensor* s[5] = {&ideal, &hall, &smooth, &observer_only, &both};
  observer.flux_alpha = 1e-6;  // _atan2(0, 0) is NaN and stays: only on a perfect board, with currents exactly 0
  ideal.init(); observer_only.init(); both.init();
  motor.linkSensor(s[kind]);
  motor.foc_modulation = FOCModulationType::SpaceVectorPWM;
  motor.voltage_limit = vbus / _SQRT3;
  motor.current_limit = 100;
  motor.controller = MotionControlType::torque;
  motor.torque_controller = mode == 0 ? TorqueControlType::voltage
                          : mode == 1 ? TorqueControlType::estimated_current : TorqueControlType::foc_current;
  motor.LPF_velocity.Tf = sim_cfg("vel_tf", 0.005);
  motor.init();
  motor.initFOC();
  const float bw = sim_cfg("bw", 1000);  // current loop bandwidth [Hz], as tuneCurrentController()
  motor.PID_current_q.P = motor.PID_current_d.P = motor.phase_inductance * _2PI * bw;
  motor.PID_current_q.I = motor.PID_current_d.I = motor.phase_resistance * _2PI * bw;
  motor.PID_current_q.limit = motor.PID_current_d.limit = motor.voltage_limit;
  motor.PID_current_q.output_ramp = motor.PID_current_d.output_ramp = 0;
  motor.LPF_current_q.Tf = motor.LPF_current_d.Tf = 1 / (_2PI * bw * 5);
  motor.voltage_delay = sim_cfg("delay", 0);
  // speed: 0 to w_top in t_up seconds
  sim_spin(sim_cfg("w_top", 680), sim_cfg("w_top", 680) / sim_cfg("t_up", 1));
  t0 = sim_truth().t;
  next_print = t0 + 0.01;
  uq_ts = _micros();
}

void loop() {
  SimTruth s = sim_truth();
  // a shock: the speed falls to w_shock at a_shock [rad/s2], then goes back up
  const double t = s.t - t0, ts = sim_cfg("t_shock", 1e9);
  static int phase = 0;
  if (phase == 0 && t > ts) { sim_spin(sim_cfg("w_shock", 100), sim_cfg("a_shock", 1e5)); phase = 1; }
  if (phase == 1 && t > ts + sim_cfg("shock_len", 0.2)) { sim_spin(sim_cfg("w_after", 680), sim_cfg("a_after", 680)); phase = 2; }

  const double before = s.angle_el;
  motor.loopFOC();
  double e = fmod(motor.electrical_angle - before, 2 * PI);
  err_s += sin(e); err_c += cos(e); err_n++;
  e = fabs(atan2(sin(e), cos(e)));
  if (e > err_max) err_max = e;

  if (mode == 0) {
    // voltage control: something above it (throttle, speed loop) finds the voltage that gives the asked torque.
    // Here: the back-EMF and an integrator on the true torque-producing current
    const unsigned long now = _micros();
    s = sim_truth();
    uq += 10 * (i_target - s.iq) * (now - uq_ts) * 1e-6f;
    uq_ts = now;
    const float bemf = s.speed / (sim_cfg("kv", 294) * _SQRT3) / _RPM_TO_RADS;
    uq = _constrain(uq, -bemf, motor.voltage_limit - bemf);
    motor.move(bemf + uq);
  } else motor.move(i_target);
  loops++;
  if (s.t >= next_print) {
    // t, mean angle error [deg], largest one [deg], hall fault seen, loops, voltages
    Serial.print(t, 4); Serial.print(',');
    Serial.print(atan2(err_s, err_c) * 180 / PI, 2); Serial.print(',');
    Serial.print(err_max * 180 / PI, 1); Serial.print(',');
    Serial.print(both.hall_bad ? 1 : 0); Serial.print(',');
    Serial.print((int)loops); Serial.print(',');
    Serial.print(motor.voltage.q, 3); Serial.print(','); Serial.println(motor.voltage.d, 3);
    err_s = err_c = err_max = 0; err_n = 0;
    next_print += 0.01;
  }
}
