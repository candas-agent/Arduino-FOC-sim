// Targeted tests of a motor object with given readings, without a simulated motor (suite/targeted.py, docs/targeted.md):
// the lines of motor.monitor() and its effect on the torque control; the Commander: targets with limits, commands of the
// motor, lines that are too long; the feed-forward terms of the torque control; the angle and speed of the open loop;
// disable(), enable() and the limits of a torque target. One group (sim_cfg "group") per run; same output as
// sketches/targeted:
//   CHECK <ok|FAIL> <function>[: what] [<kind of value>] | <detail>
#include <SimpleFOC.h>
#include <algorithm>
#include <stdarg.h>
#include "sim_truth.h"

static void check(bool ok, const char* name, const char* fmt, ...) {
  char detail[300], line[400];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  for (char* c = detail; *c; c++) if (*c == '\n' || *c == '\t') *c = '~';  // the check stays on one line
  snprintf(line, sizeof line, "CHECK %s %s | %s", ok ? "ok" : "FAIL", name, detail);
  Serial.println(line);
}

// a serial port that the test writes to and reads
struct Port : Stream {
  std::string out;
  size_t write(uint8_t c) override { out += (char)c; return 1; }
  void send(const char* text) { for (; *text; text++) in.push_back(*text); }
};

// The motor as init() and initFOC() leave it, without playing them. sensor_calibrated: only in versions that have it.
template <class M> static auto calibrated(M& m, int) -> decltype(m.sensor_calibrated, void()) { m.sensor_calibrated = true; }
template <class M> static void calibrated(M&, long) {}
static void make_ready(FOCMotor& motor) {
  motor.enabled = 1;
  motor.motor_status = FOCMotorStatus::motor_ready;
  calibrated(motor, 0);
}

struct FakeDriver : BLDCDriver {
  FakeDriver() { voltage_power_supply = voltage_limit = 12; initialized = true; }
  int init() override { return 1; }
  void enable() override {}
  void disable() override {}
  void setPwm(float, float, float) override {}
  void setPhaseState(PhaseState, PhaseState, PhaseState) override {}
};
struct FakeSensor : Sensor {
  float getSensorAngle() override { return 1; }
};
struct FakeSense : CurrentSense {
  FakeSense() { driver_type = DriverType::BLDC; pinA = pinB = pinC = 1; }
  int init() override { return 1; }
  PhaseCurrent_s getPhaseCurrents() override {  // 0.5 A on q, 0.3 A on d, at the angle of FakeSensor
    const double al = 0.3 * cos(1) - 0.5 * sin(1), be = 0.3 * sin(1) + 0.5 * cos(1);
    return {(float)al, (float)(-al / 2 + sqrt(3.0) / 2 * be), (float)(-al / 2 - sqrt(3.0) / 2 * be)};
  }
};

struct Bench {
  FakeDriver driver;
  FakeSensor sensor;
  FakeSense sense;
  BLDCMotor motor = BLDCMotor(1);
  Bench() {
    motor.linkDriver(&driver);
    motor.linkSensor(&sensor);
    motor.linkCurrentSense(&sense);
    motor.voltage_limit = 12;
    motor.current_limit = 5;
    motor.sensor_direction = Direction::CW;
    motor.zero_electric_angle = 0;
    make_ready(motor);
  }
};

static void monitor_lines() {
  Bench b;
  Port port;
  b.motor.useMonitoring(port);
  port.out.clear();
  b.motor.controller = MotionControlType::torque;
  b.motor.torque_controller = TorqueControlType::foc_current;
  b.motor.monitor_downsample = 1;
  b.motor.monitor_decimals = 2;
  b.motor.target = 1.25;
  b.motor.voltage = {-3.5, 2.75};   // d, q
  b.motor.current = {-0.5, 0.25};
  b.motor.shaft_velocity = -7;
  b.motor.shaft_angle = 6.5;
  // in the order of the bits of monitor_variables, the highest first
  const char* const text[7] = {"1.25", "2.75", "-3.50", "250.00", "-500.00", "-7.00", "6.50"};
  int wrong = 0;
  char at[160] = "";
  for (int style = 0; style < 2; style++) {
    b.motor.monitor_separator = style ? ';' : '\t';
    b.motor.monitor_start_char = style ? '<' : '\0';
    b.motor.monitor_end_char = style ? '>' : '\0';
    for (int vars = 0; vars < 128; vars++) {
      std::string want;
      for (int k = 0; k < 7; k++) if (vars & (1 << (6 - k))) want += (want.empty() ? "" : style ? ";" : "\t") + std::string(text[k]);
      if (vars) want = (style ? "<" : "") + want + (style ? ">" : "") + "\n";
      b.motor.monitor_variables = vars;
      port.out.clear();
      b.motor.monitor();
      if (port.out != want && !wrong++) snprintf(at, sizeof at, ", first: %s for %s", port.out.c_str(), want.c_str());
    }
  }
  check(!wrong, "monitor(): variables and separators [usual]", "%d wrong lines of 256 (every choice of variables, two sets of separators)%s", wrong, at);
  for (int every : {0, 1, 10}) {
    Bench c;
    c.motor.useMonitoring(port);
    c.motor.monitor_variables = _MON_TARGET;
    c.motor.monitor_downsample = every;
    port.out.clear();
    for (int k = 0; k < 100; k++) c.motor.monitor();
    const int lines = std::count(port.out.begin(), port.out.end(), '\n'), want = every ? 100 / every : 0;
    check(lines == want, every ? "monitor(): one line every monitor_downsample calls [usual]" : "monitor(): one line every monitor_downsample calls [0]",
          "monitor_downsample %d: %d lines for 100 calls, %d expected", every, lines, want);
  }
}

// two motors with the same readings, one of them monitored: the control must give the same current and voltage
static void monitor_effect() {
  const struct { TorqueControlType type; const char* name; } modes[] = {
    {TorqueControlType::voltage, "voltage"}, {TorqueControlType::estimated_current, "estimated_current"},
    {TorqueControlType::dc_current, "dc_current"}, {TorqueControlType::foc_current, "foc_current"}};
  for (auto& m : modes) {
    static Port port;
    Bench quiet, watched;
    for (Bench* b : {&quiet, &watched}) {
      b->motor.controller = MotionControlType::torque;
      b->motor.torque_controller = m.type;
      b->motor.phase_resistance = 2;
      b->motor.PID_current_q.P = b->motor.PID_current_d.P = 1;   // no integral: the voltage shows the filtered current
      b->motor.PID_current_q.I = b->motor.PID_current_d.I = 0;
      b->motor.PID_current_q.limit = b->motor.PID_current_d.limit = 12;
      b->motor.current_sp = 1;
    }
    watched.motor.useMonitoring(port);
    watched.motor.monitor_downsample = 1;
    watched.motor.monitor_variables = _MON_TARGET | _MON_CURR_Q | _MON_CURR_D;
    for (int k = 0; k < 2000; k++) {   // loopFOC(), then monitor() a little later, as loop() does
      delayMicroseconds(100);
      quiet.motor.loopFOC();
      watched.motor.loopFOC();
      delayMicroseconds(100);
      watched.motor.monitor();
    }
    char name[120];
    snprintf(name, sizeof name, "monitor() of the currents, no effect on the control: %s [usual]", m.name);
    const double off = watched.motor.voltage.q - quiet.motor.voltage.q;
    check(fabs(off) < 0.01, name, "q voltage %.3f V monitored, %.3f V not monitored", watched.motor.voltage.q, quiet.motor.voltage.q);
  }
}

static Commander* command;
static FOCMotor* commanded;
static int calls;
static void on_target(char* text) { calls++; command->target(commanded, text); }
static void on_motor(char* text) { calls++; command->motor(commanded, text); }

static bool near(double x, double want) { return fabs(x - want) < 1e-4; }

// "T<target> <velocity limit> <voltage or current limit>": which values a motion mode takes, and which it leaves
static void target_limits() {
  const struct { MotionControlType type; const char* name; bool velocity, torque; } modes[] = {
    {MotionControlType::torque, "torque", false, false}, {MotionControlType::velocity, "velocity", false, true},
    {MotionControlType::angle, "angle", true, true}, {MotionControlType::velocity_openloop, "velocity_openloop", false, true},
    {MotionControlType::angle_openloop, "angle_openloop", true, true}, {MotionControlType::angle_nocascade, "angle_nocascade", false, false}};
  for (auto& m : modes) {
    for (int current = 0; current < 2; current++) {
      for (int given = 1; given <= 1 + m.velocity + m.torque; given++) {
        Bench b;
        Port port;
        Commander com(port);
        com.add('T', on_target, "target");
        command = &com;
        commanded = &b.motor;
        b.motor.torque_controller = current ? TorqueControlType::foc_current : TorqueControlType::voltage;
        b.motor.controller = m.type;
        b.motor.velocity_limit = 20;
        port.send(given == 1 ? "T-2.5\n" : given == 2 ? "T-2.5 7\n" : "T-2.5 7 3\n");
        com.run();
        const double vel = m.velocity && given >= 2 ? 7 : 20;
        const double tq = !m.torque || given < 2 + m.velocity ? 0 : m.velocity ? 3 : 7;   // 0: not changed
        const double volt = tq && !current ? tq : 12, amp = tq && current ? tq : 5;
        const bool ok = near(b.motor.target, -2.5) && near(b.motor.velocity_limit, vel) && near(b.motor.voltage_limit, volt) &&
                        near(b.motor.current_limit, amp) && (!tq || near(b.motor.PID_velocity.limit, tq)) &&
                        (vel == 20 || near(b.motor.P_angle.limit, vel));
        char name[120];
        snprintf(name, sizeof name, "Commander, target and limits: %s, %s, %d value%s [usual]", m.name, current ? "current" : "voltage",
                 given, given > 1 ? "s" : "");
        check(ok, name, "target %g, velocity limit %g (%g expected), voltage limit %g (%g), current limit %g (%g)", b.motor.target,
              b.motor.velocity_limit, vel, b.motor.voltage_limit, volt, b.motor.current_limit, amp);
      }
    }
  }
}

static void command_lines() {
  Bench b;
  Port port;
  Commander com(port);
  com.add('T', on_target, "target");
  com.add('M', on_motor, "motor");
  command = &com;
  commanded = &b.motor;
  b.motor.controller = MotionControlType::angle;
  b.motor.velocity_limit = 20;
  auto play = [&](const char* text) { calls = 0; port.out.clear(); port.send(text); com.run(); };
  auto shown = [&](const char* name, const char* sent, const char* want) {
    play(sent);
    check(port.out == want, name, "%s sent, answer: %s, expected: %s", sent, port.out.c_str(), want);
  };
  shown("Commander, list of the commands [usual]", "?\n", "T:target\nM:motor\n");
  shown("Commander, target without a value: not changed [usual]", "T3\nT\n", "Target: 3.000\n");
  shown("Commander, number of decimals [usual]", "#1\nT4.26\n", "Decimal:1\nTarget: 4.3\n");
  com.echo = true;
  shown("Commander, echo [usual]", "T1.5\n", "T1.5\nTarget: 1.5\n");
  com.echo = false;
  shown("Commander, machine readable [usual]", "@3\nT5\nT\n", "@machine\nT5.0\nT5.0\n");
  shown("Commander, silent: the target is still taken [usual]", "@0\nT6\n", "");
  check(near(b.motor.target, 6), "Commander, silent: the target is still taken [usual]", "target %g, 6 sent", b.motor.target);
  play("@2\nT2\n");
  play("T7.25 10.5 1.25\n");   // 16 characters
  check(calls == 1 && near(b.motor.target, 7.25) && near(b.motor.voltage_limit, 1.25), "Commander, long line that fits [large]",
        "target %g (7.25), voltage limit %g (1.25)", b.motor.target, b.motor.voltage_limit);
  play("T8.250000 11.500000 1.500000\n");   // more than MAX_COMMAND_LENGTH: must not be taken in part
  check(near(b.motor.target, 7.25) && near(b.motor.velocity_limit, 10.5) && near(b.motor.voltage_limit, 1.25), "Commander, line too long: nothing changed [large]",
        "target %g (7.25), velocity limit %g (10.5), voltage limit %g (1.25)", b.motor.target, b.motor.velocity_limit, b.motor.voltage_limit);
  play("T9\n");
  check(calls == 1 && near(b.motor.target, 9), "Commander, command after a line too long [usual]", "target %g, 9 sent", b.motor.target);
}

// commands of the motor that the scenario commander_params does not send: values read, monitoring, down-sampling, modulation
static void motor_commands() {
  Bench b;
  Port port;
  Commander com(port);
  com.add('M', on_motor, "motor");
  command = &com;
  commanded = &b.motor;
  com.verbose = VerboseMode::on_request;   // the values alone
  com.decimal_places = 2;
  b.motor.target = 1.25;
  b.motor.voltage = {-3.5, 2.75};   // d, q
  b.motor.current = {-0.5, 0.25};
  b.motor.shaft_velocity = -7;
  b.motor.shaft_angle = 6.5;
  auto shown = [&](const char* what, const char* sent, const char* want) {
    char name[120];
    snprintf(name, sizeof name, "Commander, %s [usual]", what);
    port.out.clear();
    port.send(sent);
    com.run();
    check(port.out == want, name, "%s sent, answer: %s, expected: %s", sent, port.out.c_str(), want);
  };
  shown("values of the motor: one by one", "MMG0\nMMG1\nMMG2\nMMG3\nMMG4\nMMG5\nMMG6\n", "1.25\n2.75\n-3.50\n0.25\n-0.50\n-7.00\n6.50\n");
  shown("values of the motor: all", "MMG7\n", "1.25;2.75;-3.50;0.25;-0.50;-7.00;6.50\n");
  shown("monitoring: variables", "MMS1000011\n", "1000011\n");
  check(b.motor.monitor_variables == (_MON_TARGET | _MON_VEL | _MON_ANGLE), "Commander, monitoring: variables [usual]", "monitor_variables %d after MMS1000011", b.motor.monitor_variables);
  shown("monitoring: variables read", "MMS\n", "1000011\n");
  shown("monitoring: down-sampling", "MMD25\nMMD\n", "25\n25\n");
  shown("monitoring: decimals", "MM#3\n", "3\n");
  check(b.motor.monitor_downsample == 25 && b.motor.monitor_decimals == 3, "Commander, monitoring: values taken [usual]", "monitor_downsample %d (25), monitor_decimals %d (3)", (int)b.motor.monitor_downsample, (int)b.motor.monitor_decimals);
  shown("monitoring: decimals read", "MM#\n", "3\n");
  shown("monitoring: stopped", "MMC\nMMS\n", "clear\n0000000\n");
  shown("motion down-sampling", "MCD4\nMCD\n", "4\n4\n");
  check(b.motor.motion_downsample == 4, "Commander, motion down-sampling [usual]", "motion_downsample %d (4)", (int)b.motor.motion_downsample);
  b.motor.motion_downsample = 0;
  shown("modulation", "MWT0\nMWT1\nMWT2\nMWT3\nMWT1\nMWT\n", "SinePWM\nSVPWM\nTrap 120\nTrap 150\nSVPWM\nSVPWM\n");
  shown("modulation centered", "MWC0\nMWC\nMWC1\n", "0\n0\n1\n");
  // a number that is no mode: the mode stays
  const MotionControlType motion = b.motor.controller;
  const TorqueControlType torque = b.motor.torque_controller;
  port.send("MC9\nMT9\nMWT9\n");
  com.run();
  check(b.motor.controller == motion, "Commander, a mode that does not exist: motion [usual]", "MC9: controller %d (%d)", (int)b.motor.controller, (int)motion);
  check(b.motor.torque_controller == torque, "Commander, a mode that does not exist: torque [usual]", "MT9: torque_controller %d (%d)", (int)b.motor.torque_controller, (int)torque);
  check(b.motor.foc_modulation == FOCModulationType::SpaceVectorPWM, "Commander, a mode that does not exist: modulation [usual]", "MWT9: foc_modulation %d (1)", (int)b.motor.foc_modulation);
}

// a limit that makes no sense must not be taken: with a negative one the controllers give their limit whatever the error, so
// a motor asked to stand still gets a torque; NaN removes the limit. Refusing the value or taking its size are both right.
static void bad_limits() {
  const struct { const char* line; const char* name; bool current; } limits[] = {
    {"MLC", "current limit", true}, {"MLU", "voltage limit", false}};
  const struct { const char* value; const char* kind; } values[] = {{"0.5", "usual"}, {"-0.5", "negative"}, {"nan", "NaN"}};
  for (auto& l : limits) for (auto& v : values) {
    Bench b;
    Port port;
    Commander com(port);
    com.add('M', on_motor, "motor");
    command = &com;
    commanded = &b.motor;
    b.motor.controller = MotionControlType::velocity;
    b.motor.torque_controller = l.current ? TorqueControlType::foc_current : TorqueControlType::voltage;
    b.motor.updateTorqueControlType(b.motor.torque_controller);
    b.motor.PID_velocity.P = 1;
    b.motor.PID_velocity.I = b.motor.PID_velocity.D = b.motor.PID_velocity.output_ramp = 0;
    port.send((std::string(l.line) + v.value + "\n").c_str());
    com.run();
    const double limit = l.current ? b.motor.current_limit : b.motor.voltage_limit, before = l.current ? 5 : 12;
    const double rest = b.motor.PID_velocity(0), most = b.motor.PID_velocity(1000);   // no error, then a large one
    char name[120];
    snprintf(name, sizeof name, "Commander, %s: no torque without an error [%s]", l.name, v.kind);
    check(fabs(rest) < 1e-6, name, "%s%s sent, limit now %g: the velocity controller gives %g for an error of 0", l.line, v.value, limit, rest);
    snprintf(name, sizeof name, "Commander, %s: still a limit [%s]", l.name, v.kind);
    check(limit >= 0 && limit <= before && fabs(most - limit) < 1e-4, name, "%s%s sent, limit now %g (%g before): the velocity controller gives %g for an error of 1000",
          l.line, v.value, limit, before, most);
  }
}

// the commands that nothing else sends: each one must change the value it names, show it, and leave the rest
struct Turning : Sensor {
  double angle = 1;   // [rad]
  float getSensorAngle() override { return angle - floor(angle / _2PI) * _2PI; }
};
static float user_control(FOCMotor* motor) { return 2 * motor->target; }
static void on_scalar(char*);
static float number;
static PIDController* tuned_pid;
static LowPassFilter* tuned_filter;
static void on_scalar(char* text) { command->scalar(&number, text); }
static void on_pid(char* text) { command->pid(tuned_pid, text); }
static void on_filter(char* text) { command->lpf(tuned_filter, text); }
static void on_motion(char* text) { command->motion(commanded, text); }
static void other_commands() {
  Bench b;
  Turning shaft;
  Port port;
  Commander com(port);
  BLDCMotor& m = b.motor;
  m.linkSensor(&shaft);
  com.add('M', on_motor, "motor");
  com.add('N', on_scalar, "number");
  com.add('P', on_pid, "pid");
  com.add('F', on_filter, "filter");
  com.add('O', on_motion, "motion");
  command = &com;
  commanded = &m;
  com.verbose = VerboseMode::on_request;
  char name[140];
  auto play = [&](const char* sent) { port.out.clear(); port.send(sent); com.run(); return port.out; };
  auto shown = [&](const char* what, const char* sent, const char* want) {
    const std::string got = play(sent);
    snprintf(name, sizeof name, "Commander, %s [usual]", what);
    check(got == want, name, "%s sent, answer: %s, expected: %s", sent, got.c_str(), want);
  };
  // the target in the custom mode, and what the function of the user does with it
  m.linkCustomMotionControl(user_control);
  m.PID_velocity.output_ramp = 0;
  shown("custom motion mode", "MC6\nM0.75\nMC\n", "custom\n0.750\ncustom\n");
  m.move();
  check(near(m.target, 0.75) && near(m.current_sp, 1.5), "Commander, custom motion mode: target used [usual]", "target %g (0.75), torque asked %g (1.5)", m.target, m.current_sp);
  shown("angle_nocascade mode", "MC5\nMC\n", "angle nocascade\nangle nocascade\n");
  shown("estimated_current mode", "MT3\nMT\n", "est. curr\nest. curr\n");
  // times: two different ones
  m.loopfoc_time_us = 123;
  m.move_time_us = 456;
  shown("times of move() and loopFOC()", "MCT\nMTT\n", "456\n123\n");
  // the inductance of both axes, or of one; a value that was never given reads 0
  m.phase_inductance = m.axis_inductance.d = m.axis_inductance.q = m.phase_resistance = m.KV_rating = NOT_SET;
  shown("values never given read 0", "MI\nMID\nMIQ\nMR\nMK\n", "0\n0\n0\n0\n0\n");
  play("MI0.25\n");
  check(near(m.phase_inductance, 0.25) && near(m.axis_inductance.d, 0.25) && near(m.axis_inductance.q, 0.25), "Commander, inductance of both axes [usual]",
        "MI0.25: phase %g, d %g, q %g", m.phase_inductance, m.axis_inductance.d, m.axis_inductance.q);
  play("MIQ0.5\n");
  check(near(m.axis_inductance.d, 0.25) && near(m.axis_inductance.q, 0.5), "Commander, inductance of both axes [usual]", "then MIQ0.5: d %g (0.25), q %g (0.5)", m.axis_inductance.d, m.axis_inductance.q);
  // offsets of the sensor: MSM moves the angle of the shaft and nothing else, MSE the electrical angle and nothing else
  for (Direction dir : {Direction::CW, Direction::CCW}) {
    m.sensor_direction = dir;
    m.sensor_offset = m.zero_electric_angle = 0;
    shaft.angle = 1;
    shaft.update();
    const double a0 = m.shaftAngle(), e0 = m.electricalAngle();
    const char* const kind = dir == Direction::CW ? "usual" : "sensor reversed";
    play("MSM0.5\n");
    snprintf(name, sizeof name, "Commander, offset of the shaft angle [%s]", kind);
    check(near(m.shaftAngle(), a0 - 0.5) && near(m.electricalAngle(), e0), name, "MSM0.5: angle %g (%g), electrical angle %g (%g)", m.shaftAngle(), a0 - 0.5, m.electricalAngle(), e0);
    play("MSE0.25\n");
    snprintf(name, sizeof name, "Commander, offset of the electrical angle [%s]", kind);
    check(near(m.shaftAngle(), a0 - 0.5) && fabs(remainder(m.electricalAngle() - (e0 - 0.25), 2 * M_PI)) < 1e-4, name, "MSE0.25: angle %g (%g), electrical angle %g (%g)",
          m.shaftAngle(), a0 - 0.5, m.electricalAngle(), e0 - 0.25);
  }
  play("MST0.002\n");
  check(near(shaft.min_elapsed_time * 100, 0.2), "Commander, shortest time of the speed calculation [usual]", "MST0.002: %g s", shaft.min_elapsed_time);
  // from the open loop to the angle control: the motor must stay where it is, the target takes the angle of the sensor
  m.sensor_direction = Direction::CW;
  m.sensor_offset = 0;
  for (int mode : {2, 5}) {
    m.controller = MotionControlType::velocity_openloop;
    for (double turn = 0; turn < 30; turn += 0.5) { shaft.angle += 0.5; shaft.update(); delay(1); m.move(3); }
    char sent[20];
    snprintf(sent, sizeof sent, "MC%d\n", mode);
    play(sent);
    snprintf(name, sizeof name, "Commander, open loop then %s: the motor stays where it is [usual]", mode == 2 ? "angle" : "angle_nocascade");
    check(fabs(m.target - m.shaftAngle()) < 0.1, name, "target %.2f rad, sensor at %.2f rad", m.target, m.shaftAngle());
  }
  // the parts of the Commander a sketch can use alone
  PIDController pid(1, 2, 0, 0, 5);
  LowPassFilter filter(0.01f);
  tuned_pid = &pid;
  tuned_filter = &filter;
  shown("scalar()", "N1.25\nN\nN-3\n", "1.250\n1.250\n-3.000\n");
  shown("pid()", "PP3\nPI4\nPD0.5\nPR100\nPL6\nPP\nPX1\n", "3.000\n4.000\n0.500\n100.000\n6.000\n3.000\nerr\n");
  check(near(pid.P, 3) && near(pid.I, 4) && near(pid.D, 0.5) && near(pid.output_ramp, 100) && near(pid.limit, 6), "Commander, pid() [usual]", "P %g, I %g, D %g, ramp %g, limit %g", pid.P, pid.I, pid.D, pid.output_ramp, pid.limit);
  shown("lpf()", "FF0.05\nFF\nFX\n", "0.050\n0.050\nerr\n");
  m.controller = MotionControlType::velocity;
  m.torque_controller = TorqueControlType::voltage;
  shown("motion(): target and limit", "O4 2\nO\nOC\nOE0\nOE1\n", "4.000\nvel\n0\n1\n");
  check(near(m.target, 4) && near(m.voltage_limit, 2), "Commander, motion(): target and limit [usual]", "O4 2: target %g, voltage limit %g", m.target, m.voltage_limit);
  // a command that fails must say so
  m.sensor_direction = Direction::CW;
  port.out.clear();
  shown("measurement without current sense or voltage: error code", "MFP\n", "1\n");
  b.driver.voltage_limit = 12;
  const std::string got = play("MFR\n");   // the shaft does not move: the calibration cannot succeed
  check(m.motor_status == FOCMotorStatus::motor_calib_failed, "Commander, calibration again: shaft blocked [usual]", "motor_status %d", (int)m.motor_status);
  check(got.find("done") == std::string::npos, "Commander, calibration again: a failure is said [usual]", "MFR, calibration failed, answer: %s", got.c_str());
}

// 20 commands are the room of the Commander: one more must not break the others
static int called[24];
template <int N> static void on_number(char*) { called[N]++; }
template <int N> static void add_commands(Commander& com, int n) {
  if (N < n) com.add('a' + N, on_number<N>, "x");
  if constexpr (N < 22) add_commands<N + 1>(com, n);
}
static void command_list() {
  for (int n : {20, 21}) {
    static Port port;
    static Commander* com;
    com = new Commander(port);   // never deleted: what follows it in the memory may be damaged
    add_commands<0>(*com, n);
    for (int& c : called) c = 0;
    int lost = 0;
    for (int k = 0; k < 20; k++) {
      const char text[3] = {(char)('a' + k), '\n', 0};
      port.send(text);
      com->run();
      lost += called[k] != 1;
    }
    check(!lost, n == 20 ? "Commander, 20 commands [usual]" : "Commander, one command too many [large]", "%d commands added: %d of the first 20 do not answer", n, lost);
  }
}

// a motor without a sensor (open loop): the commands of the sensor must do nothing
static void no_sensor(std::initializer_list<const char*> sent) {
  static FakeDriver driver;
  static BLDCMotor motor(7);
  motor.linkDriver(&driver);
  motor.controller = MotionControlType::velocity_openloop;
  static Port port;
  Commander com(port);
  com.add('M', on_motor, "motor");
  command = &com;
  commanded = &motor;
  for (const char* text : sent) {
    port.out.clear();
    port.send(text);
    com.run();
    char name[120];
    snprintf(name, sizeof name, "Commander, motor without a sensor: %.*s [usual]", (int)strlen(text) - 1, text);
    check(!port.out.empty(), name, "answer: %s", port.out.c_str());
  }
}

// a motor that stands still: the current read is the voltage set divided by 2 Ohm, reached with a time constant of 300 us (0.6 mH)
static const float RISE_US = 300;
struct TwoCoils : StepperDriver {
  float a = 0, b = 0;
  TwoCoils() { voltage_power_supply = voltage_limit = 12; initialized = true; }
  int init() override { return 1; }
  void enable() override {}
  void disable() override {}
  unsigned long since = 0;
  void setPwm(float Ua, float Ub) override { a = Ua, b = Ub, since = _micros(); }
  void setPhaseState(PhaseState, PhaseState) override {}
};
struct ThreeLegs : FakeDriver {
  float a = 0, b = 0, c = 0;
  unsigned long since = 0;
  void setPwm(float Ua, float Ub, float Uc) override { a = Ua, b = Ub, c = Uc, since = _micros(); }
};
struct Resistor : CurrentSense {
  TwoCoils* coils = nullptr;
  ThreeLegs* legs = nullptr;
  Resistor() { pinA = pinB = pinC = 1; initialized = true; }
  int init() override { return 1; }
  PhaseCurrent_s getPhaseCurrents() override {
    const float ohm = 2 / (1 - expf(-(float)(_micros() - (coils ? coils->since : legs->since)) / RISE_US));
    if (coils) return {coils->a / ohm, coils->b / ohm, 0};
    const float mid = (legs->a + legs->b + legs->c) / 3;
    return {(legs->a - mid) / ohm, (legs->b - mid) / ohm, (legs->c - mid) / ohm};
  }
};

// MFP<voltage> must measure the same resistance as characteriseMotor() of that motor
static void measure() {
  for (int stepper = 0; stepper < 2; stepper++) {
    double found[2];
    for (int by_command = 0; by_command < 2; by_command++) {
      static Port port;
      TwoCoils coils;
      ThreeLegs legs;
      FakeSensor sensor;
      Resistor sense;
      BLDCMotor bldc(1);
      StepperMotor two(1);
      FOCMotor& motor = stepper ? (FOCMotor&)two : (FOCMotor&)bldc;
      if (stepper) two.linkDriver(&coils), sense.coils = &coils, sense.driver_type = DriverType::Stepper;
      else bldc.linkDriver(&legs), sense.legs = &legs, sense.driver_type = DriverType::BLDC;
      motor.linkSensor(&sensor);
      motor.linkCurrentSense(&sense);
      motor.voltage_limit = 6;
      motor.sensor_direction = Direction::CW;
      motor.zero_electric_angle = 0;
      make_ready(motor);
      if (by_command) {
        Commander com(port);
        com.add('M', on_motor, "motor");
        command = &com;
        commanded = &motor;
        port.send("MFP2\n");
        com.run();
      } else if (stepper) two.characteriseMotor(2);
      else bldc.characteriseMotor(2);
      found[by_command] = motor.phase_resistance;
    }
    check(found[0] > 0 && fabs(found[1] / found[0] - 1) < 0.01, stepper ? "Commander, resistance measured as by characteriseMotor(): stepper [usual]" : "Commander, resistance measured as by characteriseMotor(): BLDC [usual]",
          "MFP2: %.3f Ohm, characteriseMotor(2): %.3f Ohm", found[1], found[0]);
  }
}

// feed-forward: the voltage for readings that do not change, with one or several loopFOC() for each move(), as with
// motion_downsample or a move() called less often. Proportional gain of 1 V/A and 2 Ohm: the voltage is known.
static void feed_forward() {
  const struct { TorqueControlType type; const char* name; } modes[] = {
    {TorqueControlType::voltage, "voltage"}, {TorqueControlType::estimated_current, "estimated_current"},
    {TorqueControlType::dc_current, "dc_current"}, {TorqueControlType::foc_current, "foc_current"}};
  const double iq = 0.5, id = 0.3, dc = sqrt(iq * iq + id * id);   // readings of FakeSense
  for (auto& m : modes) for (int loops : {1, 10}) for (int which = 0; which < 2; which++) for (double sign : {1.0, -1.0}) {
    const bool current = m.type != TorqueControlType::voltage;
    if (which && !current) continue;
    Bench b;
    BLDCMotor& motor = b.motor;
    motor.controller = MotionControlType::torque;
    motor.torque_controller = m.type;
    motor.phase_resistance = 2;
    motor.PID_current_q.P = motor.PID_current_d.P = 1;
    motor.PID_current_q.I = motor.PID_current_d.I = 0;
    motor.PID_current_q.output_ramp = motor.PID_current_d.output_ramp = 0;
    motor.PID_current_q.limit = motor.PID_current_d.limit = 12;
    motor.LPF_current_q.Tf = motor.LPF_current_d.Tf = 0;
    if (which) motor.feed_forward_current = {(float)(0.4 * sign), (float)(0.2 * sign)};   // d, q
    else motor.feed_forward_voltage = {(float)(0.4 * sign), (float)(0.2 * sign)};
    for (int k = 0; k < 20; k++) {
      motor.move(1);
      for (int n = 0; n < loops; n++) { delayMicroseconds(100); motor.loopFOC(); }
    }
    const double ff_q = 0.2 * sign, ff_d = 0.4 * sign, sp = 1 + (which ? ff_q : 0);
    double q, d = 0;
    switch (m.type) {
      case TorqueControlType::estimated_current: q = 2 * sp; break;
      case TorqueControlType::dc_current: q = sp - dc; break;
      case TorqueControlType::foc_current: q = sp - iq; d = (which ? ff_d : 0) - id; break;
      default: q = 1;
    }
    if (!which) { q += ff_q; d += ff_d; }
    char name[140];
    snprintf(name, sizeof name, "feed_forward_%s, %s loopFOC() per move(): %s [%s]", which ? "current" : "voltage",
             loops > 1 ? "several" : "one", m.name, sign > 0 ? "usual" : "negative");
    // 0.02 A: error of the fast square root of the library in getDCCurrent()
    const double tol = m.type == TorqueControlType::dc_current ? 0.022 : 0.002;
    check(fabs(motor.voltage.q - q) < tol && fabs(motor.voltage.d - d) < 0.002, name, "%d loopFOC() per move(): q voltage %.3f V (%.3f expected), d voltage %.3f V (%.3f)",
          loops, motor.voltage.q, q, motor.voltage.d, d);
  }
}

// open loop: the angle and the speed that the library gives itself, move() every 1 ms
static void open_loop() {
  for (int angle = 0; angle < 2; angle++) for (double sign : {1.0, -1.0}) {
    Bench b;
    BLDCMotor& motor = b.motor;
    motor.controller = angle ? MotionControlType::angle_openloop : MotionControlType::velocity_openloop;
    motor.velocity_limit = 10;
    motor.shaft_angle = 0;
    motor.move(0);
    double way = 0, last = 0;
    for (int k = 0; k < 200; k++) {   // 2 rad in 0.2 s
      delay(1);
      motor.move(angle ? 5 * sign : 10 * sign);
      way += remainder(motor.shaft_angle - last, 2 * M_PI);
      last = motor.shaft_angle;
    }
    char name[120];
    const char* const mode = angle ? "angle_openloop" : "velocity_openloop", * const kind = sign > 0 ? "usual" : "negative";
    snprintf(name, sizeof name, "%s: angle [%s]", mode, kind);
    check(fabs(way - 2 * sign) < 0.02, name, "%.3f rad in 0.2 s at 10 rad/s, %.3f expected", way, 2 * sign);
    snprintf(name, sizeof name, "%s: speed [%s]", mode, kind);
    check(fabs(motor.shaft_velocity - 10 * sign) < 0.01, name, "shaft_velocity %.3f rad/s, %.3f expected", motor.shaft_velocity, 10 * sign);
    if (!angle) continue;
    for (int k = 0; k < 500; k++) { delay(1); motor.move(5 * sign); }
    snprintf(name, sizeof name, "%s: stop at the target [%s]", mode, kind);
    check(motor.shaft_angle == 5 * sign && motor.shaft_velocity == 0, name, "angle %.4f rad (%.4f), speed %.3f rad/s", motor.shaft_angle, 5 * sign, motor.shaft_velocity);
  }
}

// drivers that remember whether they are on and the largest duty cycle written since they were cut
struct SwitchedLegs : FakeDriver {
  bool on = true;
  float most = 0;
  void enable() override { on = true; }
  void disable() override { on = false; most = 0; }
  void setPwm(float Ua, float Ub, float Uc) override { most = max(most, max(Ua, max(Ub, Uc))); }
};
struct SwitchedCoils : TwoCoils {
  bool on = true;
  float most = 0;
  void enable() override { on = true; }
  void disable() override { on = false; most = 0; }
  void setPwm(float Ua, float Ub) override { most = max(most, (float)max(fabs(Ua), fabs(Ub))); }
};

// disable() cuts the driver, and nothing is written afterwards; enable() switches it on, with controllers that have
// forgotten what they did before (their integral would give a torque with no error)
static void stop_restart() {
  for (int stepper = 0; stepper < 2; stepper++) {
    SwitchedLegs legs;
    SwitchedCoils coils;
    FakeSensor sensor;
    BLDCMotor bldc(1);
    StepperMotor two(1);
    FOCMotor& motor = stepper ? (FOCMotor&)two : (FOCMotor&)bldc;
    if (stepper) two.linkDriver(&coils);
    else bldc.linkDriver(&legs);
    motor.linkSensor(&sensor);
    motor.voltage_limit = 12;
    motor.sensor_direction = Direction::CW;
    motor.zero_electric_angle = 0;
    motor.controller = MotionControlType::torque;
    motor.torque_controller = TorqueControlType::voltage;
    make_ready(motor);
    const char* const which = stepper ? "stepper" : "BLDC";
    auto on = [&]() { return stepper ? coils.on : legs.on; };
    auto most = [&]() { return stepper ? coils.most : legs.most; };
    char name[120];
    auto run = [&]() { for (int k = 0; k < 20; k++) { delayMicroseconds(100); motor.loopFOC(); motor.move(3); } };
    run();
    motor.disable();
    snprintf(name, sizeof name, "disable(): %s, driver cut [usual]", which);
    check(!on() && !motor.enabled, name, "driver %s, motor.enabled %d", on() ? "still on" : "off", (int)motor.enabled);
    run();
    snprintf(name, sizeof name, "disable(): %s, no voltage afterwards [usual]", which);
    check(most() == 0, name, "largest voltage written %.3f V", most());
    PIDController* const pid[] = {&motor.PID_velocity, &motor.PID_current_q, &motor.PID_current_d};
    for (PIDController* p : pid) {
      p->P = 1; p->I = 10; p->D = 0; p->output_ramp = 0; p->limit = 5;
      for (int k = 0; k < 100; k++) { delay(1); (*p)(1); }
    }
    motor.enable();
    float left = 0;
    for (PIDController* p : pid) { delay(1); left = max(left, (float)fabs((*p)(0))); }
    snprintf(name, sizeof name, "enable(): %s, driver on [usual]", which);
    check(on() && motor.enabled, name, "driver %s, motor.enabled %d", on() ? "on" : "still off", (int)motor.enabled);
    snprintf(name, sizeof name, "enable(): %s, controllers start again from 0 [usual]", which);
    check(left < 1e-6, name, "largest output of the velocity and current controllers for an error of 0: %.3f", left);
  }
}

// a torque target above the limit: current_limit, or voltage_limit in voltage mode. Proportional gain of 1 V/A and 2 Ohm:
// the voltage shows the current asked for
static void torque_limit() {
  const struct { TorqueControlType type; const char* name; } modes[] = {
    {TorqueControlType::voltage, "voltage"}, {TorqueControlType::estimated_current, "estimated_current"},
    {TorqueControlType::dc_current, "dc_current"}, {TorqueControlType::foc_current, "foc_current"}};
  const double iq = 0.5, id = 0.3, dc = sqrt(iq * iq + id * id);   // readings of FakeSense
  for (auto& m : modes) for (double sign : {1.0, -1.0}) {
    Bench b;
    BLDCMotor& motor = b.motor;
    motor.controller = MotionControlType::torque;
    motor.torque_controller = m.type;
    motor.phase_resistance = 2;
    motor.current_limit = 2;
    motor.voltage_limit = m.type == TorqueControlType::voltage ? 3 : 12;
    motor.PID_current_q.P = motor.PID_current_d.P = 1;
    motor.PID_current_q.I = motor.PID_current_d.I = 0;
    motor.PID_current_q.output_ramp = motor.PID_current_d.output_ramp = 0;
    motor.PID_current_q.limit = motor.PID_current_d.limit = 12;
    motor.LPF_current_q.Tf = motor.LPF_current_d.Tf = 0;
    for (int k = 0; k < 20; k++) { motor.move(5 * sign); delayMicroseconds(100); motor.loopFOC(); }
    double q = 3 * sign;
    if (m.type == TorqueControlType::estimated_current) q = 2 * 2 * sign;
    else if (m.type == TorqueControlType::dc_current) q = 2 * sign - dc;
    else if (m.type == TorqueControlType::foc_current) q = 2 * sign - iq;
    char name[120];
    snprintf(name, sizeof name, "torque target above the limit: %s [%s]", m.name, sign > 0 ? "usual" : "negative");
    check(fabs(motor.voltage.q - q) < 0.022, name, "5 %s asked, limit %g: q voltage %.3f V, %.3f V expected",
          m.type == TorqueControlType::voltage ? "V" : "A", m.type == TorqueControlType::voltage ? 3. : 2., motor.voltage.q, q);
  }
}

void setup() {
  Serial.begin(115200);
  switch ((int)sim_cfg("group", 0)) {
    case 70: monitor_lines(); break;
    case 71: monitor_effect(); break;
    case 72: target_limits(); break;
    case 73: command_lines(); break;
    case 74: motor_commands(); break;
    case 75: bad_limits(); break;
    case 76: measure(); break;
    case 77: other_commands(); break;
    case 78: command_list(); break;
    case 79: no_sensor({"MSM\n", "MSE\n", "MFR\n", "MFP1\n", "MFC100\n"}); break;
    case 84: no_sensor({"MST\n"}); break;
    case 80: feed_forward(); break;
    case 81: open_loop(); break;
    case 82: stop_restart(); break;
    case 83: torque_limit(); break;
  }
  Serial.println("DONE");
  sim_end();
}
void loop() {}
