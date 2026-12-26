// Low-side current sense and the time it has to measure (suite/targeted.py, tests/targeted.yaml, docs/targeted.md).
// The current of a leg goes through its shunt only while its low side is on: the ADC samples from the middle of that time
// on, one phase after the other. The higher the duty cycle, the shorter that time.
// Rotor held, a voltage vector turns slowly: what the library reads for each phase is compared with the true current of
// the phase at the instant of its sample.
//   group: 100 driver->voltage_limit leaves enough time, 101 modulation_centered = 0, 102 no margin, 103 enable(),
//          104 current control up to the top speed with driver->voltage_limit, 105 without
#include <SimpleFOC.h>
#include <stdarg.h>
#include "sim_truth.h"

static BLDCDriver6PWM driver(5, 7, 6, 11, 9, 12, 8);
static BLDCMotor* motor;
static LowsideCurrentSense* cs;
static double supply, duty_max;  // highest duty cycle with the low side on until the last conversion

static void check(bool ok, const char* name, const char* fmt, ...) {
  char detail[300], line[400];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s | %s", ok ? "ok" : "FAIL", name, detail);
  Serial.println(line);
}

struct Worst { double err = 0, truth = 0, duty = 0; char phase = '-'; int deg = 0; };
// a voltage vector of this size over one electrical turn: the largest error of a phase
static Worst turn(double volts) {
  Worst w;
  for (int deg = 0; deg < 360; deg += 5) {
    motor->setPhaseVoltage(volts, 0, deg * _PI / 180);
    delay(4);  // 10 L / R
    const PhaseCurrent_s m = cs->getPhaseCurrents();
    const double read[3] = {m.a, m.b, m.c}, duty[3] = {driver.dc_a, driver.dc_b, driver.dc_c};
    for (int k = 0; k < 3; k++) {
      const double truth = sim_low_side_current(k), err = read[k] - truth;
      if (!(fabs(err) <= fabs(w.err))) { w.err = err; w.truth = truth; w.duty = duty[k]; w.phase = 'A' + k; w.deg = deg; }
    }
  }
  return w;
}
static const char* modulation(int m) {
  motor->foc_modulation = m ? FOCModulationType::SpaceVectorPWM : FOCModulationType::SinePWM;
  return m ? "SpaceVectorPWM" : "SinePWM";
}
// one ADC step, noise of one reading and of the zero offset, 1 % of the largest current
static double tolerance() { return 5.0 / 4096 / sim_cfg("cs_gain", 0.5) + 5 * sim_cfg("cs_noise", 0) + 0.01 * supply / sim_cfg("R", 5) / 2; }
static void judge(const char* name, const Worst& w, bool judged) {
  check(!judged || fabs(w.err) <= tolerance(), name, "%slargest error %.3f A: phase %c at %d deg reads %.3f A, true %.3f A, duty cycle %.3f (tolerance %.3f)",
        judged ? "" : "noted: ", w.err, w.phase, w.deg, w.truth + w.err, w.truth, w.duty, tolerance());
}

// driver.voltage_limit is the highest voltage of a phase: it keeps the low side on long enough, whatever is asked
static void limitGroup() {
  for (int m = 0; m < 2; m++)
    for (double part : {0.3, 0.57, 1.0}) {
      char name[100];
      snprintf(name, sizeof name, "%s with driver.voltage_limit: %.0f %% of it asked [usual]", modulation(m), part * 100);
      judge(name, turn(part * driver.voltage_limit), true);
    }
}
// modulation_centered = 0 pulls the lowest phase to 0: more time than centered for the same voltage between phases
static void pulledGroup() {
  const double volts = duty_max * supply / _SQRT3;  // highest duty cycle when pulled to 0: duty_max
  for (int m = 0; m < 2; m++) {
    char name[100];
    motor->modulation_centered = 0;
    snprintf(name, sizeof name, "%s, modulation_centered = 0: current [usual]", modulation(m));
    judge(name, turn(volts), true);
    motor->modulation_centered = 1;
    snprintf(name, sizeof name, "%s, centered: same voltage [usual]", modulation(m));
    judge(name, turn(volts), false);
  }
}
static void noMarginGroup() {
  for (int m = 0; m < 2; m++) {
    char name[100];
    snprintf(name, sizeof name, "%s, driver.voltage_limit = supply: highest voltage [usual]", modulation(m));
    judge(name, turn(supply / (m ? _SQRT3 : 2)), false);
  }
}
// Current control on a motor of low resistance, from standstill to the top speed and back through 0: near the top speed
// the duty cycles are the highest, and a wrong reading there is a large current. The current of the target must not be
// exceeded, whatever the voltage left.
static void topSpeedGroup(bool judged) {
  const double target = sim_cfg("torque_a", 2), seconds = sim_cfg("run_s", 0.6);
  motor->controller = MotionControlType::torque;
  motor->torque_controller = TorqueControlType::foc_current;
  motor->foc_modulation = FOCModulationType::SpaceVectorPWM;
  motor->LPF_current_q.Tf = motor->LPF_current_d.Tf = 0;
  motor->updateCurrentLimit(1.5 * target);
  motor->updateVoltageLimit(driver.voltage_limit / _SQRT3);  // the longest voltage vector the driver makes at every angle
  motor->enable();
  double peak = 0, duty = 0, top = 0, peak_speed = 0, sum = 0, turned = -1;
  long n = 0;
  Worst w;
  for (int way = 1; way >= -1; way -= 2) {
    for (double t = 0; t < seconds * (way > 0 ? 1 : 2); t += 50.3e-6) {
      motor->loopFOC();
      motor->move(way * target);
      delayMicroseconds(50);
      const SimTruth x = sim_truth();
      const PhaseCurrent_s m = cs->getPhaseCurrents();
      const double read[3] = {m.a, m.b, m.c}, d[3] = {driver.dc_a, driver.dc_b, driver.dc_c};
      for (int k = 0; k < 3; k++) {
        const double truth = sim_low_side_current(k), err = read[k] - truth;
        duty = max(duty, d[k]);
        if (!(fabs(err) <= fabs(w.err))) { w.err = err; w.truth = truth; w.duty = d[k]; w.phase = 'A' + k; }
      }
      const double amps = sqrt(x.id * x.id + x.iq * x.iq);
      if (amps > peak) { peak = amps; peak_speed = x.speed; }
      if (way < 0 && turned < 0 && x.iq < -0.9 * target) turned = t;
      top = max(top, fabs(x.speed));
      // well below the top speed there is voltage left: the current must be the target
      if (way > 0 && t > 0.01 && fabs(x.speed) < 0.3 * supply * sim_cfg("kv", 100) * _RPM_TO_RADS) { sum += x.iq; n++; }
    }
  }
  const double no_load = driver.voltage_limit * sim_cfg("kv", 100) * _RPM_TO_RADS;
  const char* note = judged ? "" : "noted: ";
  check(!judged || peak <= 1.6 * target, "highest true current [usual]", "%s%.1f A at %.0f rad/s, target %.1f A (limit %.1f A)",
        note, peak, peak_speed, target, 1.6 * target);
  check(!judged || fabs(w.err) <= 0.1 * target, "reading [usual]", "%slargest error %.2f A: phase %c reads %.2f A, true %.2f A, duty cycle %.3f (tolerance %.2f A)",
        note, w.err, w.phase, w.truth + w.err, w.truth, w.duty, 0.1 * target);
  check(n && fabs(sum / max(n, 1L) - target) <= 0.1 * target, "mean current at low speed [usual]", "%.2f A, target %.2f A (tolerance %.2f A)",
        n ? sum / n : 0.0, target, 0.1 * target);
  // the controllers have waited at their limit: they must leave it at once
  check(turned >= 0 && turned <= 0.01, "current after the target changes sign at the top speed [usual]", "%.1f ms to 90 %% of the new target (limit 10 ms; -1: never)",
        turned < 0 ? -1.0 : turned * 1000);
  // the test is only worth something if the voltage limit was reached
  check(duty >= 0.97 * driver.voltage_limit / supply, "voltage limit reached [usual]", "duty cycle up to %.3f, highest possible %.3f; %.0f rad/s, %.0f without load",
        duty, driver.voltage_limit / supply, top, no_load);
}
// 6PWM: the low sides are off while the driver is disabled, a reading of that time is wrong (ls_off). The first voltages
// after enable() must not come from it.
static void enableGroup() {
  motor->controller = MotionControlType::torque;
  motor->torque_controller = TorqueControlType::foc_current;
  motor->LPF_current_q.Tf = motor->LPF_current_d.Tf = 0;
  double peak = 0, amps = 0;
  for (int k = 0; k < 20; k++) {  // at 20 instants of the PWM period
    motor->disable();
    delay(20);
    delayMicroseconds(3 * k);
    motor->enable();
    for (int n = 0; n < 40; n++) {
      motor->loopFOC();
      motor->move(0);
      peak = max(peak, (double)max(fabs(motor->voltage.q), fabs(motor->voltage.d)));
      delayMicroseconds(25);
      amps = max(amps, fabs(sim_truth().iq));
    }
  }
  const double limit = 0.05 * motor->voltage_limit;
  // not judged when the reading is wrong with the low sides off: this class is made for shunts, which read 0 A then
  const bool shunt = sim_cfg("ls_off", 0) == 0;
  check(!shunt || peak <= limit, "enable() with a target of 0 A: highest voltage [usual]", "%s%.3f V, true current up to %.3f A (limit %.3f V)",
        shunt ? "" : "noted: ", peak, amps, limit);
}

void setup() {
  Serial.begin(115200);
  SimpleFOCDebug::enable(&Serial);
  const int group = (int)sim_cfg("group", 100);
  supply = sim_cfg("vbus", 12);
  // after the middle of the period: two more conversions, then the sampling of the third one; 1 % in hand
  const double needed = 2 * sim_cfg("ls_tconv", 0) + sim_cfg("ls_tsamp", 0);
  duty_max = 1 - 2 * needed * sim_cfg("pwm", 20000) - 0.01;
  motor = new BLDCMotor((int)sim_cfg("pp", 11));
  driver.voltage_power_supply = supply;
  driver.pwm_frequency = (long)sim_cfg("pwm", 20000);
  driver.dead_zone = 0.01;
  driver.voltage_limit = group == 100 || group == 104 ? duty_max * supply : supply;
  driver.init();
  motor->linkDriver(&driver);
  MagneticSensorSPI* sensor = new MagneticSensorSPI(AS5147_SPI, 10);
  sensor->init();
  motor->linkSensor(sensor);
  cs = new LowsideCurrentSense((float)(sim_cfg("cs_gain", 0.5) * 1000), 14, 15, group == 103 ? _NC : 16);
  cs->linkDriver(&driver);
  driver.enable();  // the zero is measured with the low sides on: what they read when off may not be 0 (ls_off)
  if (!cs->init()) check(false, "current sense init", "returned 0");
  cs->skip_align = true;
  motor->linkCurrentSense(cs);
  motor->voltage_limit = 1000;  // init() brings it down to the limit of the driver
  motor->PID_current_q.P = motor->PID_current_d.P = sim_cfg("cur_p", 3);
  motor->PID_current_q.I = motor->PID_current_d.I = sim_cfg("cur_i", 300);
  motor->sensor_direction = Direction::CW;
  motor->zero_electric_angle = sim_cfg("true_zero", 0);
  motor->init();
  if (!motor->initFOC()) check(false, "initFOC", "returned 0");
  if (group < 104) sim_load(1000);
  switch (group) {
    case 100: limitGroup(); break;
    case 101: pulledGroup(); break;
    case 102: noMarginGroup(); break;
    case 103: enableGroup(); break;
    case 104: topSpeedGroup(true); break;
    case 105: topSpeedGroup(false); break;
  }
  Serial.println("DONE");
  sim_end();
}
void loop() {}
