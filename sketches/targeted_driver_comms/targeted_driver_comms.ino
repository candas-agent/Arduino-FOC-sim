// Talking to the motors with Arduino-FOC-drivers (suite/targeted.py, docs/targeted.md): every register through PacketCommander in text and
// in binary and through I2C, the telemetries, the settings kept in an I2C memory. No motor turns. One group (sim_cfg "group") per run;
// output as in sketches/targeted_math: CHECK <ok|FAIL> <function>: <what> [<situation>] | <detail>
#include <SimpleFOC.h>
#include <SimpleFOCDrivers.h>
#include <Wire.h>
#include <stdarg.h>
#include <string>
#include <vector>
#include "sim_truth.h"
#include "comms/streams/TextIO.h"
#include "comms/streams/BinaryIO.h"
#include "comms/streams/PacketCommander.h"
#include "comms/telemetry/Telemetry.h"
#include "comms/telemetry/SimpleTelemetry.h"
#include "comms/telemetry/TeleplotTelemetry.h"
#include "comms/i2c/I2CCommander.h"
#include "comms/i2c/I2CCommanderMaster.h"
#include "settings/i2c/CAT24I2CFlashSettingsStorage.h"

static const char* g_name = "";
static void check(bool ok, const char* what, const char* kind, const char* fmt, ...) {
  char detail[500], line[640];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s: %s [%s] | %s", ok ? "ok" : "FAIL", g_name, what, kind, detail);
  Serial.println(line);
}

// ------------------------------------------------------------------------------------------ the motors and the serial line
struct Shaft : Sensor { float turns = 0.25f; float getSensorAngle() override { return (turns - floorf(turns)) * _2PI; } void init() override { Sensor::init(); } };
static Shaft shaft;
static BLDCDriver3PWM driver(9, 6, 5, 8), driver2(10, 3, 11, 7);
static BLDCMotor motor(7), motor2(11);
static void motors() {
  for (BLDCDriver3PWM* d : {&driver, &driver2}) { d->voltage_power_supply = 12; d->init(); }
  motor.linkDriver(&driver); motor2.linkDriver(&driver2);
  motor.init(); motor2.init();
  motor.disable(); motor2.disable();
}
// what the computer sends comes at once, as on a USB port, or at 115200 bauds: 87 us per byte
struct Line : Stream {
  int byte_us = 0;
  std::string out;
  std::vector<std::pair<unsigned long, uint8_t>> coming;
  size_t sent = 0;
  using Print::write;
  size_t write(uint8_t c) override { out.push_back((char)c); return 1; }
  void arrive() { while (sent < coming.size() && (long)(micros() - coming[sent].first) >= 0) in.push_back((char)coming[sent++].second); }
  int available() override { arrive(); return Stream::available(); }
  int read() override { arrive(); return Stream::read(); }
  int peek() override { arrive(); return Stream::peek(); }
  void send(const std::string& x) { unsigned long t = micros(); for (char c : x) coming.push_back({t += byte_us, (uint8_t)c}); }
  std::string take() { std::string x; x.swap(out); return x; }
};
static std::string shown(const std::string& x, bool text) {
  std::string s;
  char b[8];
  for (char c : x) if (text && c >= ' ') s += c; else { snprintf(b, sizeof b, text ? "\\%02x" : "%02x ", (uint8_t)c); s += b; }
  return s;
}

// ------------------------------------------------------------------------------------------ the registers (comms/REGISTERS.md)
struct Reg { uint8_t id; const char* name; char type; int size; bool writes; };   // type f: float, b: byte, u: 32 bits, *: several values
static const Reg regs[] = {
    {0x01, "target", 'f', 4, true}, {0x04, "enable", 'b', 1, true}, {0x05, "control mode", 'b', 1, true}, {0x06, "torque mode", 'b', 1, true}, {0x07, "modulation", 'b', 1, true},
    {0x09, "angle", 'f', 4, false}, {0x10, "position", '*', 8, false}, {0x11, "velocity", 'f', 4, false}, {0x12, "sensor angle", 'f', 4, false}, {0x13, "sensor angle in the turn", 'f', 4, false},
    {0x14, "sensor velocity", 'f', 4, false}, {0x15, "sensor time", 'u', 4, false}, {0x16, "phase voltages", '*', 12, false}, {0x17, "phase states", '*', 3, false},
    {0x1B, "telemetry number", 'b', 1, false}, {0x1C, "telemetry downsample", 'u', 4, false}, {0x1D, "loops per second", 'u', 4, false}, {0x20, "voltage q", 'f', 4, false},
    {0x21, "voltage d", 'f', 4, false}, {0x22, "current q", 'f', 4, false}, {0x23, "current d", 'f', 4, false}, {0x24, "current a", 'f', 4, false}, {0x25, "current b", 'f', 4, false},
    {0x26, "current c", 'f', 4, false}, {0x27, "phase currents", '*', 12, false}, {0x28, "DC current", 'f', 4, false}, {0x30, "velocity P", 'f', 4, true}, {0x31, "velocity I", 'f', 4, true},
    {0x32, "velocity D", 'f', 4, true}, {0x33, "velocity limit of the PID", 'f', 4, true}, {0x34, "velocity ramp", 'f', 4, true}, {0x35, "velocity filter", 'f', 4, true},
    {0x36, "angle P", 'f', 4, true}, {0x37, "angle I", 'f', 4, true}, {0x38, "angle D", 'f', 4, true}, {0x39, "angle limit", 'f', 4, true}, {0x3A, "angle ramp", 'f', 4, true},
    {0x3B, "angle filter", 'f', 4, true}, {0x40, "current q P", 'f', 4, true}, {0x41, "current q I", 'f', 4, true}, {0x42, "current q D", 'f', 4, true}, {0x43, "current q limit", 'f', 4, true},
    {0x44, "current q ramp", 'f', 4, true}, {0x45, "current q filter", 'f', 4, true}, {0x46, "current d P", 'f', 4, true}, {0x47, "current d I", 'f', 4, true}, {0x48, "current d D", 'f', 4, true},
    {0x49, "current d limit", 'f', 4, true}, {0x4A, "current d ramp", 'f', 4, true}, {0x4B, "current d filter", 'f', 4, true}, {0x50, "voltage limit", 'f', 4, true}, {0x51, "current limit", 'f', 4, true},
    {0x52, "velocity limit", 'f', 4, true}, {0x53, "driver voltage limit", 'f', 4, true}, {0x54, "PWM frequency", 'u', 4, true}, {0x55, "supply voltage", 'f', 4, true},
    {0x56, "alignment voltage", 'f', 4, true}, {0x5F, "motion downsample", 'u', 4, true}, {0x60, "electrical zero", 'f', 4, true}, {0x61, "sensor direction", 'b', 1, true},
    {0x62, "zero offset", 'f', 4, true}, {0x63, "pole pairs", 'u', 4, true}, {0x64, "phase resistance", 'f', 4, true}, {0x65, "KV", 'f', 4, true}, {0x66, "inductance", 'f', 4, true},
    {0x70, "number of motors", 'b', 1, false}, {0x71, "time", 'u', 4, false}};
// the variable behind each register that can be written
static double variable(uint8_t id, BLDCMotor& m) {
  PIDController* pid[] = {&m.PID_velocity, &m.P_angle, &m.PID_current_q, &m.PID_current_d};
  LowPassFilter* lpf[] = {&m.LPF_velocity, &m.LPF_angle, &m.LPF_current_q, &m.LPF_current_d};
  if ((id >= 0x30 && id <= 0x3B) || (id >= 0x40 && id <= 0x4B)) {
    const int i = (id & 15) % 6, k = (id >= 0x40 ? 2 : 0) + (id & 15) / 6;
    return i == 0 ? pid[k]->P : i == 1 ? pid[k]->I : i == 2 ? pid[k]->D : i == 3 ? pid[k]->limit : i == 4 ? pid[k]->output_ramp : lpf[k]->Tf;
  }
  switch (id) {
    case 0x01: return m.target; case 0x04: return m.enabled; case 0x05: return (int)m.controller; case 0x06: return (int)m.torque_controller; case 0x07: return (int)m.foc_modulation;
    case 0x50: return m.voltage_limit; case 0x51: return m.current_limit; case 0x52: return m.velocity_limit; case 0x53: return m.driver->voltage_limit; case 0x54: return m.driver->pwm_frequency;
    case 0x55: return m.driver->voltage_power_supply; case 0x56: return m.voltage_sensor_align; case 0x5F: return m.motion_downsample; case 0x60: return m.zero_electric_angle;
    case 0x61: return (int)m.sensor_direction; case 0x62: return m.sensor_offset; case 0x63: return m.pole_pairs; case 0x64: return m.phase_resistance; case 0x65: return m.KV_rating; case 0x66: return m.phase_inductance;
  }
  return NAN;
}
static double wanted(const Reg& r, int k) { return r.id == 0x54 ? 25000 : r.id == 0x5F ? 300 : r.id == 0x63 ? 12 : r.id == 0x61 ? 1 : r.type == 'b' ? 1 : 0.25 * k + 1.5; }
static std::string bytes(const Reg& r, double x) {
  const float f = (float)x; const uint32_t u = (uint32_t)x; const uint8_t b = (uint8_t)x;
  return r.type == 'f' ? std::string((const char*)&f, 4) : r.type == 'u' ? std::string((const char*)&u, 4) : std::string((const char*)&b, 1);
}
static double number(const Reg& r, const std::string& x) {
  if (r.type == 'f' && x.size() == 4) { float f; memcpy(&f, x.data(), 4); return f; }
  if (x.size() == 4) { uint32_t u; memcpy(&u, x.data(), 4); return u; }
  return x.size() == 1 ? (double)(uint8_t)x[0] : NAN;
}

// ------------------------------------------------------------------------------------------ PacketCommander
struct FlushedIO : BinaryIO { using BinaryIO::BinaryIO; void flush() { _flush(); } };
static Line line;
static TextIO text(line);
static FlushedIO binary(line);
static PacketCommander* commander;
static bool g_text;
// sends, runs the loop every 20 us until everything came and a little more, gives the answer
static std::string ask(const std::string& x, bool flush = true) {
  line.send(x);
  const unsigned long start = micros();
  while (micros() - start < line.byte_us * x.size() + 2000) { commander->run(); delayMicroseconds(20); }
  if (flush && !g_text) binary.flush();
  return line.take();
}
static std::string request(uint8_t reg, const std::string& data = "") {   // data: text or bytes
  if (g_text) return "R" + std::to_string(reg) + (data.empty() ? "" : "=" + data) + "\n";
  return std::string("\xA5") + (char)(2 + data.size()) + 'R' + (char)reg + data;
}
static std::string payload(uint8_t reg, const std::string& answer, bool* framed = nullptr) {  // what follows the number of the register
  const std::string head = g_text ? "r" + std::to_string(reg) + "=" : std::string("\xA5") + (answer.size() > 1 ? answer[1] : ' ') + 'r' + (char)reg;
  const bool ok = answer.compare(0, head.size(), head) == 0 && (g_text ? answer.back() == '\n' : (size_t)(uint8_t)answer[1] + 2 == answer.size());
  if (framed) *framed = ok;
  if (answer.size() < head.size()) return "";
  return answer.substr(head.size(), answer.size() - head.size() - g_text);
}
static void again() {   // a clean line, after a message that confused the receiver
  line.send(g_text ? "\n\n" : std::string(12, '\0'));
  for (int i = 0; i < 200; i++) { commander->run(); delayMicroseconds(20); }
  binary.flush(); line.take();
}
static void packets(bool as_text) {
  g_text = as_text;
  g_name = as_text ? "PacketCommander, text" : "PacketCommander, binary";
  static PacketCommander c(true);
  commander = &c;
  motors();
  c.addMotor(&motor); c.addMotor(&motor2);
  c.init(as_text ? (PacketIO&)text : (PacketIO&)binary);
  if (!as_text) {
    const std::string a = ask(request(0x01), false);
    check(a.size() == 8, "answer sent at once", "usual", "%d bytes sent within 2 ms of the request, 8 expected", (int)a.size());
    again();
  }
  // every register: written, answered, in the variable of the motor; the size of its value is the one of REGISTERS.md
  std::string not_written, bad_answer, bad_size, bad_frame;
  int k = 0;
  for (const Reg& r : regs) {
    k++;
    if (!r.writes) continue;
    const double x = wanted(r, k);
    char t[40];
    snprintf(t, sizeof t, r.type == 'f' ? "%.4f" : "%.0f", x);
    const bool one = r.id == 0x5F || r.id == 0x63;                      // one byte in the code: see "size", tried with what it takes
    const double y = one ? 12 : x;
    if (one) snprintf(t, sizeof t, "12");
    bool framed;
    const std::string p = payload(r.id, ask(request(r.id, g_text ? std::string(t) : one ? std::string(1, 12) : bytes(r, x))), &framed);
    if (fabs(variable(r.id, motor) - y) > 1e-4) not_written += std::string(r.name) + ", ";
    if (!framed || fabs((g_text ? atof(p.c_str()) : number(r, p)) - y) > 1e-4) bad_answer += std::string(r.name) + ", ";
    if (r.id == 0x04) motor.disable();
  }
  check(not_written.empty(), "registers written", "usual", "%s", not_written.empty() ? "all right" : ("wrong: " + not_written).c_str());
  check(bad_answer.empty(), "answer to a write", "usual", "%s", bad_answer.empty() ? "all right" : ("wrong: " + bad_answer).c_str());
  for (int sensor = 0; sensor < 2; sensor++) {
    bad_size = bad_frame = "";
    motor.sensor = sensor ? &shaft : nullptr;
    if (sensor) { shaft.init(); shaft.update(); }
    motor.shaft_angle = 7.5f;
    for (const Reg& r : regs) {
      bool framed;
      const std::string a = ask(request(r.id)), p = payload(r.id, a, &framed);
      char d[80];
      if (!framed) { snprintf(d, sizeof d, "%s (%s), ", r.name, shown(a, g_text).c_str()); bad_frame += d; again(); }
      const int values = r.type == '*' ? (r.id == 0x10 ? 2 : 3) : 1;
      int given = p.empty() ? 0 : 1;
      for (char ch : p) given += ch == ',';
      if (g_text ? given != values : (int)p.size() != r.size) { snprintf(d, sizeof d, "%s (%d, %d expected), ", r.name, g_text ? given : (int)p.size(), g_text ? values : r.size); bad_size += d; }
    }
    const char* kind = sensor ? "usual" : "no sensor";
    check(bad_frame.empty(), "answer to a read", kind, "%s", bad_frame.empty() ? "all well formed" : ("wrong: " + bad_frame).c_str());
    check(bad_size.empty(), g_text ? "number of values" : "size of the values", kind, "%s", bad_size.empty() ? "as in REGISTERS.md" : ("wrong: " + bad_size).c_str());
  }
  // position, both ways
  for (float turns : {1.19366f, 2.25f, -1.75f}) {   // the first one without a sensor: shaft_angle 7.5 rad
    motor.sensor = turns == 1.19366f ? nullptr : &shaft;
    const float from = shaft.turns;
    for (int i = 0; i < 100; i++) { shaft.turns += (turns - from) / 100; delay(1); shaft.update(); }
    const std::string p = payload(0x10, ask(request(0x10)));
    double whole = 0, part = 0;
    if (g_text) { whole = atof(p.c_str()); const size_t at = p.find(','); part = at == std::string::npos ? 0 : atof(p.c_str() + at + 1); }
    else if (p.size() == 8) { int32_t w; float f; memcpy(&w, p.data(), 4); memcpy(&f, p.data() + 4, 4); whole = w; part = f; }
    check(fabs(whole + part / _2PI - turns) < 0.001, "position", !motor.sensor ? "no sensor" : turns < 0 ? "negative turns" : "several turns", "%.9g turns and %.4f rad, %.2f turns expected", whole, part, turns);
  }
  // messages one after the other, a motor chosen, an unknown register, an error then a good message
  motor.target = motor2.target = 0;
  Reg f = {0x01, "", 'f', 4, true};
  ask(request(0x7F, g_text ? "1" : std::string(1, 1)) + request(0x01, g_text ? "3.5" : bytes(f, 3.5)) + request(0x7F, g_text ? "0" : std::string(1, 0)) + request(0x01, g_text ? "-2.25" : bytes(f, -2.25)));
  check(fabs(motor2.target - 3.5) < 1e-6 && fabs(motor.target + 2.25) < 1e-6, "two motors, four messages in a row", "usual", "targets %.3f and %.3f, -2.25 and 3.5 sent", motor.target, motor2.target);
  again();
  ask(request(0xB0, g_text ? "1" : std::string(1, 1)));
  ask(g_text ? "\n" : std::string());
  ask(request(0x01, g_text ? "4" : bytes(f, 4)));
  check(fabs(motor.target - 4) < 1e-6, "message after an unknown register", "usual", "target %.3f, 4 sent", motor.target);
  again();
  // the status: what it says must be there
  const std::string st = payload(0x00, ask(request(0x00)));
  check(!st.empty(), "status", "usual", "answer %s", st.empty() ? "without a value" : shown(st, g_text).c_str());
  again();
  // at 115200 bauds the line is slower than the loop: the value comes after the number of the register
  line.byte_us = 87;
  motor.target = 0; ask(request(0x01, g_text ? "4" : bytes(f, 4)));
  check(motor.target == 4, "register written", "115200 bauds", "target %.3f, 4 sent", motor.target);
  again();
  motor.enable();
  ask(request(0x04, g_text ? "0" : std::string(1, 0)));
  check(!motor.enabled, "motor stopped by enable = 0", "115200 bauds", "the motor is %s", motor.enabled ? "still enabled" : "disabled");
  motor.disable();
  again();
  if (g_text) {
    const struct { const char* sent; double want; const char* kind; } n[] = {{"-0.5", -0.5, "negative"}, {"0", 0, "0"}, {".5", 0.5, "small"}, {"-12.0625", -12.0625, "negative"}, {"1000000", 1e6, "large"}, {"0.30000000000000004", 0.3, "many digits"}};
    for (auto& x : n) { motor.target = 99; ask(request(1, x.sent)); char w[60]; snprintf(w, sizeof w, "number %s", x.sent); check(fabs(motor.target - x.want) < 1e-5 * (1 + fabs(x.want)), w, x.kind, "read as %.6g", motor.target); }
  }
}

// ------------------------------------------------------------------------------------------ I2C: the two boards on one bus
struct SlaveWire : TwoWire {   // the bus seen from the board of the motor
  std::vector<uint8_t> rx, tx;
  using Print::write;
  size_t write(uint8_t x) override { tx.push_back(x); return 1; }
  int available() override { return (int)rx.size(); }
  int read() override { if (rx.empty()) return -1; const int x = rx[0]; rx.erase(rx.begin()); return x; }
};
struct Board : SimI2cDevice {
  SlaveWire wire;
  I2CCommander commander{&wire};
  uint8_t address = 0x60;
  bool write(uint8_t a, const uint8_t* x, int n, bool) override { if (a != address) return false; wire.rx.assign(x, x + n); commander.onReceive(n); return true; }
  int read(uint8_t a, uint8_t* x, int n) override {
    if (a != address) return 0;
    wire.tx.clear(); commander.onRequest();
    for (int i = 0; i < n; i++) x[i] = i < (int)wire.tx.size() ? wire.tx[i] : 0xFF;
    return n;
  }
};
static void i2c() {
  g_name = "I2CCommander";
  static Board board;
  static I2CCommanderMaster master;
  sim_i2c_device = &board;
  motors();
  motor.sensor = &shaft; shaft.init(); shaft.update();
  board.commander.addMotor(&motor); board.commander.addMotor(&motor2); board.commander.init(0x60);
  master.addI2CMotors(0x60, 1); master.init();
  std::string wrote, read, size;
  int k = 0;
  for (const Reg& r : regs) {
    k++;
    uint8_t got[16] = {};
    board.wire.tx.clear();
    if (r.writes && r.id != 0x5F && r.id != 0x63) {
      const double x = wanted(r, k);
      std::string b = bytes(r, x);
      master.writeRegister(0, (SimpleFOCRegister)r.id, &b[0], (uint8_t)b.size());
      if (fabs(variable(r.id, motor) - x) > 1e-6) wrote += std::string(r.name) + ", ";
      const int n = master.readRegister(0, (SimpleFOCRegister)r.id, got, r.size);
      if (n != r.size || fabs(number(r, std::string((char*)got, r.size)) - x) > 1e-6) read += std::string(r.name) + ", ";
      if (r.id == 0x04) motor.disable();
    } else master.readRegister(0, (SimpleFOCRegister)r.id, got, r.size);
    char d[80];
    if ((int)board.wire.tx.size() != r.size) { snprintf(d, sizeof d, "%s (%d, %d expected), ", r.name, (int)board.wire.tx.size(), r.size); size += d; }
  }
  check(wrote.empty(), "registers written", "usual", "%s", wrote.empty() ? "all right" : ("wrong: " + wrote).c_str());
  check(read.empty(), "registers read back", "usual", "%s", read.empty() ? "all right" : ("wrong: " + read).c_str());
  check(size.empty(), "size of the values", "usual", "%s", size.empty() ? "as in REGISTERS.md" : ("wrong: " + size).c_str());
  uint8_t one = 1; float target = 3.5f;
  motor.target = motor2.target = 0;
  master.writeRegister(0, REG_MOTOR_ADDRESS, &one, 1); master.writeRegister(0, REG_TARGET, &target, 4);
  check(motor2.target == 3.5f && motor.target == 0, "second motor chosen", "usual", "targets %.2f and %.2f, 3.5 sent to the second", motor.target, motor2.target);
  one = 0; master.writeRegister(0, REG_MOTOR_ADDRESS, &one, 1);
  one = 1; master.writeRegister(0, REG_ENABLE_ALL, &one, 1);
  const bool on = motor.enabled && motor2.enabled;
  one = 0; master.writeRegister(0, REG_ENABLE_ALL, &one, 1);
  check(on && !motor.enabled && !motor2.enabled, "all motors enabled, then disabled", "usual", "enabled %d, then %d %d", on, motor.enabled, motor2.enabled);
  uint8_t st[5] = {9, 9, 9, 9, 9};
  const int n = master.readRegister(0, REG_STATUS, st, 5);
  check(n == 5 && st[0] == 0 && st[1] == REG_ENABLE_ALL && st[2] == 1 && st[3] == motor.motor_status && st[4] == motor2.motor_status, "status", "usual", "motor %d, last register %d, error %d, states %d %d", st[0], st[1], st[2], st[3], st[4]);
  uint8_t list[] = {0, REG_TARGET, 1, REG_TARGET};
  master.writeRegister(0, (SimpleFOCRegister)I2CCOMMANDER_REG_REPORT, list, 4);
  motor.target = 1.25f;
  float two[2] = {};
  board.wire.tx.clear();
  master.readRegister(0, (SimpleFOCRegister)I2CCOMMANDER_REG_REPORT, two, 8);
  check(board.wire.tx.size() == 8 && two[0] == 1.25f && two[1] == 3.5f, "report of chosen registers", "usual", "%d bytes sent, 8 expected for the targets of two motors", (int)board.wire.tx.size());
  board.address = 0x61;
  float x = 42;
  check(master.readRegister(0, REG_TARGET, &x, 4) == 0 && x == 42, "no answer", "lost reading", "the master says so, value left at %.0f", x);
}

// ------------------------------------------------------------------------------------------ telemetry
static std::string loops(Telemetry& t, int n, int us = 100) { line.take(); for (int i = 0; i < n; i++) { t.run(); delayMicroseconds(us); } binary.flush(); return line.take(); }
static int count(const std::string& s, const char* x) { int n = 0; for (size_t at = 0; (at = s.find(x, at)) != std::string::npos; at++) n++; return n; }
static void telemetry() {
  motors();
  motor.target = 1.5f; motor2.target = -2.25f; motor.voltage.q = 0.125f;
  uint8_t r[] = {REG_TARGET, REG_TARGET, REG_VOLTAGE_Q}, m[] = {0, 1, 0};
  static Telemetry t, b;
  static SimpleTelemetry s;
  static TeleplotTelemetry p;
  for (Telemetry* x : {&t, (Telemetry*)&s, (Telemetry*)&p, &b}) { x->addMotor(&motor); x->addMotor(&motor2); x->setTelemetryRegisters(3, r, m); x->downsample = 1; }
  t.init(text); s.init(text); p.init(text); b.init(binary);
  g_name = "Telemetry";
  const std::string a = loops(t, 2);
  check(a == "H0=0:1,1:1,0:32\nT0=1.5000,-2.2500,0.1250\n" || a == "H0=0:1,1:1,0:32\nT0=1.5000,-2.2500,0.1250\nT0=1.5000,-2.2500,0.1250\n", "text", "usual", "%s", shown(a, true).c_str());
  const std::string y = loops(b, 2);
  float v[3] = {};
  const size_t at = y.find("\xA5\x0ET\x03");
  if (at != std::string::npos && y.size() >= at + 16) memcpy(v, y.data() + at + 4, 12);
  check(y.compare(0, 10, std::string("\xA5\x08H\x03\x00\x01\x01\x01\x00\x20", 10)) == 0 && v[0] == 1.5f && v[1] == -2.25f && v[2] == 0.125f, "binary", "usual", "%s", shown(y.substr(0, 26), false).c_str());
  for (int down : {1, 2, 10}) {
    t.downsample = down; loops(t, 100);
    const int n = count(loops(t, 1000), "T0=");
    char w[60]; snprintf(w, sizeof w, "sent every downsample loops, %d", down);
    check(abs(n - 1000 / down) <= 1, w, "usual", "%d times in 1000 loops, %d expected", n, 1000 / down);
  }
  t.downsample = 0;
  check(loops(t, 1000).empty(), "off with downsample = 0", "usual", "nothing sent");
  t.downsample = 1; t.min_elapsed_time = 10000; loops(t, 300);
  const int n = count(loops(t, 2000), "T0=");
  check(abs(n - 20) <= 1, "min_elapsed_time", "usual", "%d times in 200 ms, 20 expected for 10 ms", n);
  t.min_elapsed_time = 0;
  t.downsample = 1000; loops(t, 15000, 200);
  check(labs((long)t.last_iterations - 5000) < 60, "loops per second", "usual", "%lu counted, 5000 true", (unsigned long)t.last_iterations);
  t.downsample = 1; t.setTelemetryRegisters(1, r, m);
  const std::string h = loops(t, 2);
  check(h.compare(0, 7, "H0=0:1\n") == 0, "registers changed", "usual", "%s", shown(h, true).c_str());
  // the registers of the telemetry through the commander, as the doc says
  static PacketCommander c(true);
  commander = &c; g_text = true; c.addMotor(&motor); c.addMotor(&motor2); c.init(text);
  ask("R26=2,0:1,1:1\n"); ask("R28=7\n");
  const std::string q = ask("R26\n");
  check(q == "r26=2,0,1,1,1\n" && t.downsample == 7, "chosen through PacketCommander", "usual", "%s downsample %d", shown(q, true).c_str(), t.downsample);
  g_name = "SimpleTelemetry";
  const std::string e = loops(s, 2);
  check(e.find("R1\tR1_1\tR32\n") == 0 && e.find("1.5000\t-2.2500\t0.1250\n") != std::string::npos, "text", "usual", "%s", shown(e, true).c_str());
  g_name = "TeleplotTelemetry";
  const std::string o = loops(p, 2);
  check(o.find(">1:1.5000\n>1_1:-2.2500\n>32:0.1250\n") == 0, "text", "usual", "%s", shown(o, true).c_str());
  g_name = "Telemetry";
  static Telemetry fifth;
  fifth.addMotor(&motor); fifth.setTelemetryRegisters(1, r); fifth.init(text);
  check(Telemetry::num_telemetry <= TELEMETRY_MAX_TELEMETRIES, "one more than TELEMETRY_MAX_TELEMETRIES", "large", "num_telemetry %d for a table of %d: REG_TELEMETRY_CTRL can choose past its end", Telemetry::num_telemetry, TELEMETRY_MAX_TELEMETRIES);
}

// ------------------------------------------------------------------------------------------ settings in a CAT24C64
struct Memory : SimI2cDevice {
  uint8_t data[8192];
  int at = 0;
  uint8_t address = 0x50;          // 7 bits, pins A2..A0 to ground
  double busy_until = 0;
  long refused = 0;
  Memory() { memset(data, 0xFF, sizeof data); }
  bool write(uint8_t a, const uint8_t* x, int n, bool stop) override {
    if (a != address || sim_truth().t < busy_until - 1e-6) { refused++; return false; }
    if (n < 2) return true;
    at = (x[0] << 8 | x[1]) & 8191;
    for (int i = 2; i < n; i++) { data[at] = x[i]; at = (at & ~31) | ((at + 1) & 31); }   // pages of 32 bytes: the address goes round in its page
    if (n > 2 && stop) busy_until = sim_truth().t + 0.005;
    return true;
  }
  int read(uint8_t a, uint8_t* x, int n) override {
    if (a != address || sim_truth().t < busy_until - 1e-6) { refused++; return 0; }
    for (int i = 0; i < n; i++) { x[i] = data[at]; at = (at + 1) & 8191; }
    return n;
  }
};
static void settings() {
  g_name = "SettingsStorage, CAT24C64";
  static Memory memory;
  sim_i2c_device = &memory;
  motors();
  static SimpleFOCRegister few[] = SIMPLEFOC_SETTINGS_REGISTERS_MINIMAL;
  static SimpleFOCRegister many[] = {REG_ZERO_ELECTRIC_ANGLE, REG_SENSOR_DIRECTION, REG_VEL_PID_P, REG_VEL_PID_I, REG_VEL_PID_D, REG_VEL_LPF_T, REG_VELOCITY_LIMIT, REG_VEL_PID_RAMP, REG_VOLTAGE_LIMIT,
                                     REG_CONTROL_MODE, REG_TORQUE_MODE, REG_PHASE_RESISTANCE, REG_KV, REG_INDUCTANCE};
  auto fill = [](bool good) {
    for (BLDCMotor* m : {&motor, &motor2}) {
      const float k = !good ? 0 : m == &motor ? 1 : 2;
      m->zero_electric_angle = 1.25f * k; m->sensor_direction = good ? (m == &motor ? Direction::CW : Direction::CCW) : Direction::UNKNOWN;
      int i = 0;
      for (float* x : {&m->PID_velocity.P, &m->PID_velocity.I, &m->PID_velocity.D, &m->LPF_velocity.Tf, &m->velocity_limit, &m->PID_velocity.output_ramp, &m->voltage_limit, &m->phase_resistance, &m->KV_rating, &m->phase_inductance}) *x = k * (0.1f + 0.5f * i++);
      m->controller = good ? MotionControlType::velocity : MotionControlType::torque; m->torque_controller = TorqueControlType::voltage;
    }
  };
  auto wrong = [&](const SimpleFOCRegister* list, int n, int motors_) {
    std::string bad;
    double want[2][20];
    double got[2][20];
    for (int m = 0; m < motors_; m++) for (int i = 0; i < n; i++) got[m][i] = variable(list[i], m ? motor2 : motor);
    fill(true);
    for (int m = 0; m < motors_; m++) for (int i = 0; i < n; i++) { want[m][i] = variable(list[i], m ? motor2 : motor); char d[60]; if (got[m][i] != want[m][i]) { snprintf(d, sizeof d, "motor %d register %d: %g, %g saved; ", m, list[i], got[m][i], want[m][i]); if (bad.size() < 200) bad += d; } }
    return bad;
  };
  {  // as in its README: the address by default
    static CAT24I2CFlashSettingsStorage s;
    s.addMotor(&motor); s.setRegisters(few, 2); s.init();
    fill(true); s.saveSettings(); delay(10); fill(false);
    const SettingsStatus r = s.loadSettings(); const std::string bad = wrong(few, 2, 1);
    check(r == SFOC_SETTINGS_SUCCESS && bad.empty(), "saved and loaded, address by default", "usual", "load: %d; %ld accesses without an answer; %s", r, memory.refused, bad.c_str());
  }
  struct { const char* what; SimpleFOCRegister* list; int n, motors; } set[] = {{"saved and loaded, calibration", few, 2, 1}, {"saved and loaded, calibration of two motors", few, 2, 2}, {"saved and loaded, 14 registers of two motors", many, 14, 2}};
  for (auto& x : set) {
    memset(memory.data, 0xFF, sizeof memory.data); memory.busy_until = 0;
    CAT24I2CFlashSettingsStorage s(0x50);
    s.addMotor(&motor); if (x.motors > 1) s.addMotor(&motor2);
    s.setRegisters(x.list, x.n); s.init();
    if (&x == set) check(s.loadSettings() == SFOC_SETTINGS_NONE, "new memory", "usual", "no settings found");
    fill(true); s.saveSettings(); delay(10); fill(false);
    const SettingsStatus r = s.loadSettings(); const std::string bad = wrong(x.list, x.n, x.motors);
    check(r == SFOC_SETTINGS_SUCCESS && bad.empty(), x.what, "usual", "load: %d; %s", r, bad.empty() ? "all right" : bad.c_str());
    if (&x == set) { s.settings_version = 7; check(s.loadSettings() == SFOC_SETTINGS_OLD, "other version", "usual", "old settings refused"); }
  }
  {  // "If you don't customize, only the motor calibration will be stored"
    memset(memory.data, 0xFF, sizeof memory.data); memory.busy_until = 0;
    static CAT24I2CFlashSettingsStorage s(0x50);
    s.addMotor(&motor); s.init();
    fill(true); s.saveSettings(); delay(10); fill(false);
    const SettingsStatus r = s.loadSettings(); const std::string bad = wrong(few, 2, 1);
    check(r == SFOC_SETTINGS_SUCCESS && bad.empty(), "saved and loaded, registers by default", "usual", "load: %d; %s", r, bad.empty() ? "all right" : bad.c_str());
  }
}

void setup() {
  Serial.begin(115200);
  void (*play[])() = {[] { packets(true); }, [] { packets(false); }, i2c, telemetry, settings};   // order of DRIVER_COMMS in suite/targeted.py
  play[(int)sim_cfg("use", 0)]();
  Serial.println("DONE");
  sim_end();
}
void loop() {}
