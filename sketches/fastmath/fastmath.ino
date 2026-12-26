// Lighter calculations of the current loop (foc-testbench src/fastmath/fastfoc.h) against the library, on the same
// simulated motor. kind: 0 library, 1 same formulas regrouped, 2 + float bits, 3 integers, 4 integers and hall position
// in integers. Everything is chosen in the scenario file (sim_cfg). Driven by experiments/fastmath.py.
#include <SimpleFOC.h>
#include "fastfoc.cpp"
#include "sim_truth.h"
using namespace fast;

const int ARR = 2000;  // 16 kHz at 64 MHz
struct QuantDriver : BLDCDriver3PWM {  // compare values are whole timer ticks, as on the board
  using BLDCDriver3PWM::BLDCDriver3PWM;
  static float q(float u, float vbus) { return (int)(_constrain(u / vbus, 0.0f, 1.0f) * ARR) / (float)ARR; }
  void setPwm(float a, float b, float c) override {
    const float v = voltage_power_supply;
    a = _constrain(a, 0, voltage_limit); b = _constrain(b, 0, voltage_limit); c = _constrain(c, 0, voltage_limit);
    _writeDutyCycle3PWM(q(a, v), q(b, v), q(c, v), params);
  }
} driver(9, 10, 11, 8);
float per_amp = 1 / 0.027f;  // F103 board: 0.0108 Ohm x 2.5
LowsideCurrentSense cs(27.0f, A0, A1);
HallSensor hall(2, 3, 4, 15);
void doA() { hall.handleA(); }
void doB() { hall.handleB(); }
void doC() { hall.handleC(); }

int pp = 15;
struct IdealSensor : Sensor {
  void init() override { Sensor::init(); }
  float getSensorAngle() override {
    double a = fmod(sim_truth().angle_el / pp, 2 * PI);
    return a < 0 ? a + 2 * PI : a;
  }
} ideal;

struct SimHw : Hw {
  void raw(int32_t* a, int32_t* b) override {
    const float k = 4096 / 3.3f;
    *a = (int32_t)(_readADCVoltageLowSide(A0, cs.params) * k + 0.5f);
    *b = (int32_t)(_readADCVoltageLowSide(A1, cs.params) * k + 0.5f);
  }
  void ticks(int32_t a, int32_t b, int32_t c) override {
    _writeDutyCycle3PWM(a / (float)ARR, b / (float)ARR, c / (float)ARR, driver.params);
  }
  bool phase(uint32_t* p) override { *p = hall.electric_sector * 10923u; return true; }
} hw;

BLDCMotor* motor;
int kind, sensor_kind, mode;
double t0;

void setup() {
  Serial.begin(115200);
  kind = (int)sim_cfg("kind", 0);
  sensor_kind = (int)sim_cfg("sensor", 0);  // 0 ideal, 1 halls
  mode = (int)sim_cfg("mode", 0);           // 0 current at imposed speed, 1 speed control
  pp = (int)sim_cfg("pp", 15);
  hall.cpr = 6 * pp;
  BLDCMotor* dev = new BLDCMotor(pp);
  FastMotor* f = kind == 1 ? (FastMotor*)new FastFloat<false>(pp) : kind == 2 ? (FastMotor*)new FastFloat<true>(pp)
               : kind >= 3 ? (FastMotor*)new FastFixed(pp) : nullptr;
  motor = f ? f : dev;
  const float vbus = sim_cfg("vbus", 26);
  driver.voltage_power_supply = driver.voltage_limit = vbus;
  driver.pwm_frequency = 16000;
  driver.init();
  motor->linkDriver(&driver);
  cs.linkDriver(&driver);
  cs.init();
  cs.skip_align = true;
  motor->linkCurrentSense(&cs);
  hall.init();
  hall.enableInterrupts(doA, doB, doC);
  ideal.init();
  motor->sensor_direction = sensor_kind ? Direction::CCW : Direction::CW;
  motor->zero_electric_angle = sensor_kind ? 2 * PI / 3 : 0;
  motor->linkSensor(sensor_kind ? (Sensor*)&hall : (Sensor*)&ideal);
  motor->foc_modulation = FOCModulationType::SpaceVectorPWM;
  motor->torque_controller = TorqueControlType::foc_current;
  motor->controller = mode ? MotionControlType::velocity : MotionControlType::torque;
  motor->voltage_limit = vbus / _SQRT3;
  motor->current_limit = sim_cfg("i_max", 4);
  motor->motion_downsample = (int)sim_cfg("down", 3);
  motor->PID_velocity.P = sim_cfg("vp", 0.6); motor->PID_velocity.I = sim_cfg("vi", 5);
  motor->PID_velocity.output_ramp = 0;
  motor->LPF_velocity.Tf = sim_cfg("vtf", 0.02);
  motor->init();
  motor->initFOC();
  const float bw = sim_cfg("bw", 100);
  motor->PID_current_q.P = motor->PID_current_d.P = sim_cfg("L", 4e-4) * _2PI * bw;
  motor->PID_current_q.I = motor->PID_current_d.I = sim_cfg("R", 0.155) * _2PI * bw;
  motor->PID_current_q.limit = motor->PID_current_d.limit = motor->voltage_limit;
  motor->PID_current_q.output_ramp = motor->PID_current_d.output_ramp = 0;
  motor->LPF_current_q.Tf = motor->LPF_current_d.Tf = 1 / (_2PI * bw * 5);
  if (f) {
    f->hw = &hw;
    hw.arr = ARR;
    const float conv = 3.3f / 4096;
    hw.offset_a = cs.offset_ia / conv; hw.offset_b = cs.offset_ib / conv;
    hw.amps_a = conv * cs.gain_a; hw.amps_b = conv * cs.gain_b;
    f->config();
    if (kind == 4) ((FastFixed*)f)->int_angle = true;
    if (kind >= 3 && !((FastFixed*)f)->range_ok) Serial.println("RANGE");
    f->restart();
  }
  if (!mode) sim_spin(sim_cfg("w", 10), 1e4);
  t0 = sim_truth().t;
}

void loop() {
  if (kind == 4 && mode) hall.update();  // the speed loop still needs it
  motor->loopFOC();
  const double t = sim_truth().t - t0;
  motor->move(mode ? (t < sim_cfg("t_step", 1e9) ? sim_cfg("w", 10) : sim_cfg("w2", 10))
                   : t < 0.3 ? sim_cfg("i0", 0.5) : sim_cfg("i1", 3));
}
