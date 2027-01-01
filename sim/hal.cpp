// Simulated hardware for an unmodified SimpleFOC example sketch.
//
// The sketch and the library are compiled as they are. This file replaces the lowest layer only: Arduino pins and
// interrupts, the 3PWM, 6PWM and stepper (2PWM, 4PWM) driver hardware API, the inline current sense ADC, Serial and time.
// All of it is bound to the motor and power stage model of model/plant.cpp (three phase motor) or model/stepper.cpp
// (stepper motor). Which pin is which signal, which motor to simulate and which serial
// commands to send over time come from a scenario file written by the test runner (suite/run_suite.py).
//
//   <binary> <scenario.cfg> <output dir>
//
// Scenario file: "key=value" lines (wiring, model, monitors, run length) and "@<s> <line>" lines (serial input sent
// <s> seconds after setup() returned; "$<s> <line>": <s> seconds after power-up, for a setup() that waits for it). Outputs in <output dir>:
//   trace.csv   true model state every rec_dt seconds (time counted from power-up)
//   fine.csv    current iq every fine_dt seconds during fine_t seconds after each command (only with fine_dt)
//   power.csv   battery, bus and MOSFET temperatures every rec_dt seconds (only with cbus or heat, docs/power.md)
//   events.csv  simulator monitors (over-current, over-speed, NaN...): first time, last time, count, peak
//   serial.log  everything the sketch printed, with the commands it received
//   serial_timed.log  what the sketch printed, each line with its simulated time (only with SIM_TIMED_SERIAL=1)
//   info.txt    end of setup(), start of the last loop() call, simulated time, wall-clock time, exit code
// Exit code: 0 run complete, 2 usage error, 3 setup() never returned within setup_max seconds, 4 frozen: the code
// computed for frozen_s seconds of processor time without any simulated time passing (endless loop), 5 one loop()
// call lasted more than loop_max simulated seconds, 6 stopped by the test runner (SIGTERM, wall-clock limit). The
// files are written in every case but 2.
#include <Arduino.h>
#include <unistd.h>
#include <SPI.h>
#include <Wire.h>
#include <PciManager.h>
#include "plant.h"
#include "stepper.h"
#include "sim_truth.h"
#include "drivers/hardware_api.h"
#include "current_sense/hardware_api.h"
#include <csignal>
#include <sys/time.h>
#include <map>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cerrno>

HardwareSerial Serial;
#ifndef SIM_MCU  // a simulated STM32 has those of its core
SPIClass SPI;
TwoWire Wire;
SimSpiDevice* sim_spi_device = nullptr;
SimI2cDevice* sim_i2c_device = nullptr;
#endif
PciManagerClass PciManager;

void setup();  // the sketch
void loop();

// The simulated motor and power stage: a three phase motor on a 3PWM inverter (model/plant), or a two phase stepper
// motor on two H-bridges (model/stepper) when the motor has stepper=1 (tests/motors.yaml). The rest of this file sees
// both through this interface. Stepper: "phase" currents and duties are those of coil A, coil B and 0.
struct Model {
  virtual ~Model() {}
  virtual double time() const = 0;
  virtual double speed() const = 0;  // mechanical [rad/s]
  virtual double angle() const = 0;  // mechanical [rad]
  virtual double id() const = 0;
  virtual double iq() const = 0;
  virtual void currents(double& a, double& b, double& c) const = 0;
  virtual double duty(int x) const = 0;
  virtual bool enabled() const = 0;
  virtual int hallCode() const = 0;
  virtual int encA() const = 0;
  virtual int encB() const = 0;
  virtual long encCount() const = 0;
  virtual void advance(double dt) = 0;
  virtual void setVbus(double v) = 0;
  virtual void setLoad(double tl) = 0;  // braking load torque [Nm] from now on
};
struct BldcModel : Model {
  Plant p;
  // motor wires: wire[k] = motor phase (0, 1, 2) connected to leg k of the driver (wire_a, wire_b, wire_c)
  int wire[3] = {0, 1, 2};
  explicit BldcModel(const PlantParams& pp) : p(pp) {}
  double time() const override { return p.time(); }
  double speed() const override { return p.w; }
  double angle() const override { return p.mechAngle(); }
  double id() const override { return p.id; }
  double iq() const override { return p.iq; }
  void currents(double& a, double& b, double& c) const override {  // of the legs
    double i[3];
    p.phaseCurrents(i[0], i[1], i[2]);
    a = i[wire[0]]; b = i[wire[1]]; c = i[wire[2]];
  }
  double duty(int x) const override { return p.duty(wire[x]); }
  void setDuty(const float* d) {
    double m[3];
    for (int k = 0; k < 3; k++) m[wire[k]] = d[k];
    p.setDuty(m[0], m[1], m[2]);
  }
  bool enabled() const override { return p.enabled(); }
  int hallCode() const override { return p.hallCode(); }
  int encA() const override { return p.encA(); }
  int encB() const override { return p.encB(); }
  long encCount() const override { return p.enc_count; }
  void advance(double dt) override { p.advance(dt); }
  void setVbus(double v) override { p.P.vbus = v; }
  void setLoad(double tl) override { p.P.tl = tl; p.P.tload = 0; }
};
struct StepperModel : Model {
  StepperPlant p;
  explicit StepperModel(const StepperParams& sp) : p(sp) {}
  double time() const override { return p.time(); }
  double speed() const override { return p.w; }
  double angle() const override { return p.mechAngle(); }
  double id() const override { return p.id(); }
  double iq() const override { return p.iq(); }
  bool hybrid = false;  // coils on a 3PWM driver (A-C, B-C): leg C carries both coil currents back
  void currents(double& a, double& b, double& c) const override { p.coilCurrents(a, b); c = hybrid ? -(a + b) : 0; }
  double duty(int x) const override { return p.duty(x); }
  bool enabled() const override { return p.enabled(); }
  int hallCode() const override { return 0; }  // no hall sensors
  int encA() const override { return p.encA(); }
  int encB() const override { return p.encB(); }
  long encCount() const override { return p.enc_count; }
  void advance(double dt) override { p.advance(dt); }
  void setVbus(double v) override { p.P.vbus = v; }
  void setLoad(double tl) override { p.P.tl = tl; p.P.tload = 0; }
};
static Model* g_m = nullptr;
static BldcModel* g_bldc = nullptr;         // three phase motor and its wires (nullptr for a stepper)
static Plant* g_plant = nullptr;            // three phase motor (nullptr for a stepper)
static StepperPlant* g_stepper = nullptr;   // stepper motor (nullptr for a three phase motor)
struct Setting { double value = 0; bool read = false; };  // read: the simulator asked for it at least once
static std::map<std::string, Setting> cfg;
static bool g_cfg_loaded = false;  // the scenario file is read: the settings do not change any more
static Setting* findSetting(const char* k) {
  auto it = cfg.find(k);
  return it == cfg.end() ? nullptr : &it->second;
}
// Value of a setting. k: a string literal, never a buffer: some settings are asked for at every step of the model, so the
// answer is remembered for the address of the name (sim_cfg() takes any string)
static double C(const char* k, double d) {
  static struct { const char* k = nullptr; Setting* s = nullptr; } memo[256];
  auto& m = memo[((uintptr_t)k ^ (uintptr_t)k >> 8) & 255];
  if (m.k != k || !g_cfg_loaded) { m.s = findSetting(k); m.k = g_cfg_loaded ? k : nullptr; }
  if (!m.s) return d;
  m.s->read = true;
  return m.s->value;
}
static int P(const char* k) { return (int)C(k, -1000); }  // pin number, -1000: not wired
#ifdef SIM_MCU  // the library runs its own STM32 code on simulated registers (stm32/board/mcu.cpp, docs/stm32.md)
double simMcuNext();
void simMcuRun();
void simMcuStart();
// the motor on the pins of the simulated STM32 (stm32/board/motor_link.h)
bool simMotorLinked();
bool simMotorLowSide();
long simMotorChanges();
bool simMotorLegEnabled(int k);
bool simMotorHigh(int k, double t);
bool simMotorLow(int k, double t);
bool simMotorSix();
double simMotorDuty(int k);
bool simMotorCoils();
int simMotorCoil(int x, double t);
double simMotorCoilDuty(int x);
double simMotorEdge(double t);
long simEdgesLost();
static double g_loop_sum = 0;  // time taken by the calls of loop(), before the wait up to loop_us
static long g_loops = 0;
void simMotorPinEdge(int which);
#endif
static std::string g_out_dir;
static FILE* g_serial = nullptr;
static FILE* g_timed = nullptr; // what the sketch prints, each line with its simulated time (SIM_TIMED_SERIAL=1)
static double g_t_setup = -1;  // end of setup() [s], -1 while setup() runs
static double g_t_loop = -1;   // start of the running loop() call [s], -1 outside
static double g_loop_max = 30; // longest loop() call allowed [simulated s]
static volatile sig_atomic_t g_stop = 0;  // SIGTERM received

static std::vector<std::pair<double, std::string>> g_early;  // "$" lines: sent during setup()
void sim_out(const char* x) {
  if (g_serial) fputs(x, g_serial);
  static bool line_start = true;
  for (const char* c = x; g_timed && *c; c++) {
    if (line_start) fprintf(g_timed, "%.3f ", g_m ? g_m->time() : 0.0);
    fputc(*c, g_timed);
    line_start = *c == '\n';
  }
}

// ---------------------------------------------------------------- monitors (true model state, every step)
struct Event { double first = 0, last = 0, peak = 0; long count = 0; std::string detail; };
static std::map<std::string, Event> g_events;
static void event(const std::string& kind, double value, const std::string& detail = "") {
  Event& e = g_events[kind];
  const double t = g_m ? g_m->time() : 0;
  if (!e.count) { e.first = t; e.detail = detail; }
  e.last = t;
  e.count++;
  if (std::fabs(value) > std::fabs(e.peak) || std::isnan(value)) e.peak = value;
}
static double g_oc_since = -1;  // over-current start time (-1: below the limit)
#ifdef SIM_MCU
double simTime() { return g_m ? g_m->time() : 0; }
void simEvent(const char* kind, double value, const char* detail) { event(kind, value, detail); }
#endif
static void monitor() {
  double a, b, c;
  g_m->currents(a, b, c);
  const double imax = std::max(std::fabs(a), std::max(std::fabs(b), std::fabs(c)));
  if (!std::isfinite(imax) || !std::isfinite(g_m->speed())) { event("model_nan", NAN, "model state is not finite"); return; }
  // during setup() the alignment current is set by the sketch (voltage_sensor_align): its own limit, if given
  const double ilim = g_t_setup < 0 ? C("mon_i_max_setup", C("mon_i_max", 0)) : C("mon_i_max", 0);
  if (ilim > 0) {
    if (imax > ilim) {
      if (g_oc_since < 0) g_oc_since = g_m->time();
      if (g_m->time() - g_oc_since >= C("mon_i_t", 1e-3)) event("overcurrent", imax, "phase current above mon_i_max for mon_i_t");
    } else g_oc_since = -1;
  }
  const double wlim = C("mon_w_max", 0);
  if (wlim > 0 && std::fabs(g_m->speed()) > wlim) event("overspeed", g_m->speed(), "mechanical speed above mon_w_max");
  if (!g_plant) return;
  // power stage (docs/power.md): only with a bus capacitor or the MOSFET temperatures switched on
  const double vlim = C("mon_vbus_max", 0);
  if (vlim > 0 && g_plant->vb > vlim) event("bus_voltage_high", g_plant->vb, "bus voltage above mon_vbus_max [V]");
  if (g_plant->bms.trip) event("battery_cut", g_plant->bms.trip, "the protection board opened the battery");
  if (g_plant->P.vbr > 0 && g_plant->e_av > 0) event("bus_overvoltage", g_plant->e_av, "the bus reached the breakdown voltage of the MOSFETs (peak: energy they took [J])");
  if (g_plant->P.heat.on && g_plant->heat.hottest() > C("mon_tj_max", 175)) event("mosfet_hot", g_plant->heat.hottest(), "junction temperature above mon_tj_max");
}

// ---------------------------------------------------------------- time
// The simulated MCU is not infinitely fast: each micros() call costs micros_us of simulated time (default 1 us), so
// that busy loops of the library that wait on the clock (index search, alignment) see time pass. ISRs and the model
// step itself read the clock for free. loop() is padded to loop_us in total (main()).
// In loop(), and everywhere with clock_free=1 (the targeted tests), the clock is free (simClockFree): its duration is a setting, and one reading more or less in the library would only move
// all its instants by 1 us, enough to change the numbers of every run (docs/false-alarms.md). Only the first readings at the same
// instant: a loop that waits on the clock, in a calibration asked while running, still sees the time pass.
static void advance(double s);
static bool g_in_advance = false;
#ifdef SIM_MCU
void simAdvance(double s) { advance(s); }
bool simInAdvance() { return g_in_advance; }
#endif
static const int FREE_READINGS = 50;  // at one instant; loopFOC() and move() do less than 20
bool simClockFree() {
  static double at = -1;
  static int n = 0;
  if (g_t_loop < 0 && !C("clock_free", 0)) return false;
  if (g_m->time() != at) { at = g_m->time(); n = 0; }
  return ++n <= FREE_READINGS;
}
static double g_clock_skip = 0;  // [us] sim_clock_skip()
void sim_clock_skip(double s) { g_clock_skip += s * 1e6; }
#ifndef SIM_MCU  // a simulated STM32 has its own (sim/stm32/board/io.h)
unsigned long micros() {
  if (!g_m) return 0;
  if (!g_in_advance && !simClockFree()) advance(C("micros_us", 1) * 1e-6);
  // micros_start: clock value at power-up [us] (e.g. close to 2^32 to see the wrap of a 32-bit micros())
  return (unsigned long)(uint64_t)(g_m->time() * 1e6 + C("micros_start", 0) + g_clock_skip);
}
unsigned long millis() {
  micros();
  return (unsigned long)(uint64_t)((g_m->time() * 1e6 + C("micros_start", 0) + g_clock_skip) / 1000);
}
#endif
void delay(unsigned long ms) { advance(ms * 1e-3); }
void delayMicroseconds(unsigned int us) { advance(us * 1e-6); }
void yield() {}

// ---------------------------------------------------------------- pins
struct Isr { void (*call)(); int mode; };  // mode: CHANGE, RISING or FALLING
static std::map<int, Isr> g_isr;
static std::map<int, int> g_out;
static int g_index = 0;  // encoder index level
#include "magnetic.h"  // the magnetic angle sensors: SPI, I2C, analog, PWM
static void stepperEnable();
static int g_coil_open = 0;  // bit 0: coil A unplugged, bit 1: coil B (fault "coil_open")
static std::map<int, int> g_pin_mode;
void pinMode(int pin, int mode) { g_pin_mode[pin] = mode; }
int sim_pin_mode(int pin) { return g_pin_mode.count(pin) ? g_pin_mode[pin] : -1; }
// one enable pin per leg (pin_en_a, pin_en_b, pin_en_c: BLDCDriver3PWM with three enable pins): a leg whose pin is
// low has both MOSFETs off, its phase floats (Trapezoid_120 disables the third phase this way, setPhaseState)
static void legEnable() {
  static const char* k[3] = {"pin_en_a", "pin_en_b", "pin_en_c"};
  int m = 0;
  for (int x = 0; x < 3; x++) if (g_out[P(k[x])] != 0) m |= 1 << g_bldc->wire[x];
  g_plant->setPhaseEnable(m);
}
static bool g_six = false;  // the driver is a 6PWM one (_configure6PWM)
static void sixGates();
void digitalWrite(int pin, int v) {
  i2cPinWrite(pin, g_out[pin], v);
  if (pin == P("pin_led") && g_out[pin] != v) {  // a light that the sketch switches: shown where it prints
    char s[32];
    snprintf(s, sizeof s, "[led] %s\n", v ? "on" : "off");
    sim_out(s);
  }
  g_out[pin] = v;
  if (sim_spi_device) sim_spi_device->pin(pin, v);
  if (g_six) { if (pin == P("pin_en")) sixGates(); return; }
  if (g_plant && pin == P("pin_en")) g_plant->setEnabled(v != 0);
  if (g_plant && P("pin_en_a") > -999 && (pin == P("pin_en_a") || pin == P("pin_en_b") || pin == P("pin_en_c")))
    legEnable();
  if (g_stepper) stepperEnable();
}
// sensor faults injected by the scenario ("!" lines, applyFault): g_hall_map[j] = which model hall drives hall pin j
// (a wire swap), g_hall_open bit j = hall pin j unplugged (reads 1 through its pull-up, no edges), g_hall_drop = the
// next n hall edges raise no interrupt (the pin level still changes)
static int g_hall_map[3] = {0, 1, 2};
static int g_hall_open = 0;
static long g_hall_drop = 0;
static double g_loop_pause = 0;
static int hallPinIndex(int pin) {
  return pin == P("pin_hall_a") ? 0 : pin == P("pin_hall_b") ? 1 : pin == P("pin_hall_c") ? 2 : -1;
}
int digitalRead(int pin) {
  if (!g_m) return 0;
  const int hj = hallPinIndex(pin);
  if (hj >= 0) return (g_hall_open >> hj & 1) ? 1 : g_m->hallCode() >> (2 - g_hall_map[hj]) & 1;
  // sensor_rev: encoder mounted the other way round (counts down when the motor turns forward)
  const bool rev = C("sensor_rev", 0) != 0;
  if (pin == P("pin_enc_a")) return rev ? g_m->encB() : g_m->encA();
  if (pin == P("pin_enc_b")) return rev ? g_m->encA() : g_m->encB();
  if (pin == P("pin_enc_i")) return g_index;
  if (pin == P("pin_mag_pwm")) return g_mp.level;
  int line;
  if (i2cPin(pin, line)) return line;
  auto it = g_out.find(pin);
  return it == g_out.end() ? 0 : it->second;
}
// inline current sense amplifier: cs_gain [V/A] around cs_mid [V], cs_bits ADC (default 12) on a cs_vref reference
static bool g_hybrid = false;  // stepper motor on a 3PWM driver (HybridStepperMotor): coils between legs A-C, B-C
// lowside: read by the low-side current sense. On the H-bridge of a stepper coil the shunt is in the common low-side
// return of the bridge: it carries the coil current whichever way it flows, so it reads its magnitude (sampled while
// the bridge drives the coil). Hybrid wiring: the phase current, as the inline sense. On a three phase motor: lowSideRead().
static bool g_lowside = false;  // three phase motor with a low-side current sense
// Low-side sense of leg x: what the ADC sampled in the middle of the period (all low sides on), held until the next
// conversions, whenever the library reads it. Too little time with the low side on: the reading is wrong, and the event
// lowside_window says so when it is wrong by more than mon_ls_err [A] (default: 5 % of the full scale; 0: no event).
static double lowSideRead(int x) {
  const int m = g_bldc->wire[x];
  const double err = g_plant->adc_last[m] - g_plant->adc_true[m];
  const double lim = C("mon_ls_err", 0.05 * C("cs_vref", 5) / 2 / C("cs_gain", 0.5));
  if (lim > 0 && std::fabs(err) > lim)
    event("lowside_window", err, "low side on for too short a time for the current reading: error [A] above mon_ls_err");
  return g_plant->adc_last[m];
}
static double senseVolts(int pin, double i);
static bool g_amps_given = false;  // the currents of the legs come from outside ("!amps", a sketch without a motor driver)
static double g_amps[3] = {0, 0, 0};
[[maybe_unused]] static int adcCounts(int pin, bool lowside) {
  if (!g_m) return 0;
  double a, b, c;
  g_m->currents(a, b, c);
  double i;
  const int leg = pin == P("pin_cs_a") ? 0 : pin == P("pin_cs_b") ? 1 : pin == P("pin_cs_c") ? 2 : -1;
  if (leg < 0) {  // another voltage on this pin: adc_<pin> [counts]
    Setting* x = findSetting(("adc_" + std::to_string(pin)).c_str());
    if (x) x->read = true;
    return x ? (int)x->value : 0;
  }
  if (g_amps_given) i = g_amps[leg];
  else i = lowside && g_lowside ? lowSideRead(leg) : leg == 0 ? a : leg == 1 ? b : c;
  if (lowside && g_stepper && !g_hybrid) i = std::fabs(i);
  const double full = std::pow(2.0, C("cs_bits", 12)), v = senseVolts(pin, i);
  return (int)std::max(0.0, std::min(full - 1, std::floor(v / C("cs_vref", 5) * full + 0.5)));
}
// output of the amplifier on this pin for the current i [A]
static double senseVolts(int pin, double i) {
  // sense errors (variants): noise sd cs_noise [A] (fixed seed); gain error cs_gain_err and offset drift cs_off [A]
  // of phase A (an offset after the start-up calibration)
  static uint32_t rng = 987654321u;
  auto gauss = [&]() {  // Box-Muller on a xorshift generator: same sequence on every platform
    auto u = [&]() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (rng + 0.5) / 4294967296.0; };
    const double a = u(), b = u();
    return std::sqrt(-2 * std::log(a)) * std::cos(2 * M_PI * b);
  };
  // cs_inv_a / cs_inv_b / cs_inv_c: amplifier inputs of that phase wired the other way round (sign of the reading inverted)
  if ((pin == P("pin_cs_a") && C("cs_inv_a", 0) != 0) || (pin == P("pin_cs_b") && C("cs_inv_b", 0) != 0) ||
      (pin == P("pin_cs_c") && C("cs_inv_c", 0) != 0)) i = -i;
  if (pin == P("pin_cs_a")) i = i * (1 + C("cs_gain_err", 0)) + C("cs_off", 0);
  if (C("cs_noise", 0) > 0) i += C("cs_noise", 0) * gauss();
  return C("cs_mid", 2.5) + i * C("cs_gain", 0.5) +
      // cs_zero_a / cs_zero_b / cs_zero_c: zero of that amplifier away from cs_mid [V], from power-up
      (pin == P("pin_cs_a") ? C("cs_zero_a", 0) : pin == P("pin_cs_b") ? C("cs_zero_b", 0) : C("cs_zero_c", 0))
      // cs_shift: the zero of every amplifier moves by so much [V] after the start-up calibration
      + (g_t_setup >= 0 ? C("cs_shift", 0) : 0);
}
#ifndef SIM_MCU
int analogRead(int pin) {
  if (g_m && pin == P("pin_mag_analog")) return magAnalog();
  if (g_m && (pin == P("pin_lin_a") || pin == P("pin_lin_b"))) return magLinearHall(pin == P("pin_lin_b"));
  return adcCounts(pin, false);
}
// ADC counts to volts for the inline current sense, at the simulated ADC's resolution: the library's generic version
// assumes a 10-bit 5 V ADC; an MCU port provides its own, as the simulated board does here
#ifdef SIM_HWAPI_V22
float _readADCVoltageInline(const int pinA) {
#else
float _readADCVoltageInline(const int pinA, const void*) {
#endif
  return analogRead(pinA) * (float)(C("cs_vref", 5) / std::pow(2.0, C("cs_bits", 12)));
}
#endif
#if !defined(SIM_HWAPI_V22) && !defined(SIM_MCU)
// low-side current sense: same ADC, started by the PWM timer when the three low sides are on. Three phase motor: one
// conversion after the other from the middle of the period, ls_tsamp [s] of sampling each, one every ls_tconv [s] (0: all
// at once), amplifier with the time constant ls_settle [s], ls_off [A] read
// while the low side is off (docs/faults.md)
static int g_lowside_params = 0;
void* _configureADCLowSide(const void*, const int, const int, const int) {
  if (g_plant) {
    PlantParams& p = g_plant->P;
    p.adc_shunt = p.adc3 = g_lowside = true;
    p.adc_tsamp = C("ls_tsamp", 0); p.adc_tconv = C("ls_tconv", 0); p.tset = C("ls_settle", 0);
    p.adc_off = C("ls_off", 0);
  }
  return &g_lowside_params;
}
void* _driverSyncLowSide(void*, void* cs_params) { return cs_params; }
float _readADCVoltageLowSide(const int pinA, const void*) {
  // pin_vbus: the bus voltage through a divider by vbus_div, converted with the phase currents (as the B-G431B-ESC1 does)
  if (g_plant && pinA == P("pin_vbus"))
    return (float)(std::floor(g_plant->vb / C("vbus_div", 10) / C("cs_vref", 5) * std::pow(2.0, C("cs_bits", 12)) + .5) * C("cs_vref", 5) / std::pow(2.0, C("cs_bits", 12)));
  return adcCounts(pinA, true) * (float)(C("cs_vref", 5) / std::pow(2.0, C("cs_bits", 12)));
}
#endif
void analogWrite(int, int) {}
#ifndef SIM_MCU
void analogReadResolution(int) {}
void analogWriteResolution(int) {}
#endif
void attachInterrupt(int irq, void (*isr)(), int mode) { g_isr[irq] = {isr, mode}; }
void detachInterrupt(int irq) { g_isr.erase(irq); }
unsigned long pulseIn(int pin, int state, unsigned long timeout) {
  return g_m && pin == P("pin_mag_pwm") ? magPulseIn(state, timeout) : 0;
}
long random(long a, long b) { return b ? a + rand() % (b - a) : rand() % a; }
void randomSeed(unsigned long s) { srand((unsigned)s); }

static std::vector<PciListener*> g_pci;
void PciManagerClass::registerListener(PciListener* l) { g_pci.push_back(l); }

static void pinEdge(int pin) {
  auto it = g_isr.find(pin);
  if (it != g_isr.end() && it->second.call) {
    const Isr isr = it->second;
    if (isr.mode == CHANGE || (isr.mode == RISING) == (digitalRead(pin) == HIGH)) isr.call();
  }
  for (auto* l : g_pci) if (l->pciPin == pin) l->pciHandleChange(digitalRead(pin));
}
void sim_pin(int pin, int level) {
  const int before = digitalRead(pin);
  g_out[pin] = level;
  if (digitalRead(pin) != before) pinEdge(pin);
}
static void hallEdge(int k) {
  for (int j = 0; j < 3; j++) {
    if (g_hall_map[j] != k || (g_hall_open >> j & 1)) continue;
    if (g_hall_drop > 0) { g_hall_drop--; continue; }
#ifdef SIM_MCU
    if (simMotorLinked()) { simMotorPinEdge(j); g_plant->pause = true; }
#endif
    pinEdge(j == 0 ? P("pin_hall_a") : j == 1 ? P("pin_hall_b") : P("pin_hall_c"));
  }
}
// What is connected from outside: step and direction pulses (pin_step, pin_dir), step_hz of them per second [Hz], high for half
// of the time. The direction is set before the first one.
static struct { long left = 0; bool high = false; double next = 1e30; } g_steps;
static void stepEvent() {
  if (g_m->time() < g_steps.next - 1e-12) return;
  g_steps.high = !g_steps.high;
  if (!g_steps.high) g_steps.left--;
  g_steps.next = g_steps.left > 0 ? g_steps.next + 0.5 / C("step_hz", 1000) : 1e30;
  sim_pin(P("pin_step"), g_steps.high);
}
// "!key=value" scenario lines: faults and supply changes applied by the simulator at their time
//   hall_drop=n        the next n hall edges raise no interrupt (lost interrupts)
//   hall_swap=ab|bc|ca swap two hall wires (applied to the current wiring); hall_swap=none restores it
//   hall_open=a|b|c    unplug a hall wire (reads 1); hall_open=none plugs them back
//   loop_pause=s       the next loop() starts s seconds late (blocking code in the sketch)
//   vbus=V             supply voltage (the sketch keeps its own voltage_power_supply)
//   load=Nm            braking load torque from now on
//   battery_open=1|0   the battery is unplugged / plugged back (needs the bus capacitor cbus)
//   i2c_lost, i2c_stuck, pwm_lost, pwm_late  magnetic sensors (magnetic.h)
//   hand=w             a hand turns the shaft at w [rad/s] from now on (0: holds it), whatever the motor does
//   steps=n            n pulses on the step pin, backwards if n < 0
//   amps=a,b,c         currents given to the current sensors [A]
//   coil_open=a|b|none stepper motor: unplug coil A or B (its current decays to zero and stays there); none plugs back
static void finish(int code);
static void applyFault(const std::string& line) {
  int before[3];
  for (int j = 0; j < 3; j++) before[j] = digitalRead(j == 0 ? P("pin_hall_a") : j == 1 ? P("pin_hall_b") : P("pin_hall_c"));
  const size_t eq = line.find('=');
  const std::string k = line.substr(1, eq == std::string::npos ? std::string::npos : eq - 1);
  const std::string v = eq == std::string::npos ? "" : line.substr(eq + 1);
  auto idx = [](char c) { return c == 'a' ? 0 : c == 'b' ? 1 : c == 'c' ? 2 : -1; };
  if (k == "hall_drop") g_hall_drop = atol(v.c_str());
  else if (k == "hall_swap" && v == "none") { for (int j = 0; j < 3; j++) g_hall_map[j] = j; }
  else if (k == "hall_swap" && v.size() == 2 && idx(v[0]) >= 0 && idx(v[1]) >= 0) std::swap(g_hall_map[idx(v[0])], g_hall_map[idx(v[1])]);
  else if (k == "hall_open" && v == "none") g_hall_open = 0;
  else if (k == "hall_open" && v.size() == 1 && idx(v[0]) >= 0) g_hall_open |= 1 << idx(v[0]);
  else if (k == "loop_pause") g_loop_pause = atof(v.c_str());
  else if (k == "vbus") g_m->setVbus(atof(v.c_str()));
  else if (k == "load") g_m->setLoad(atof(v.c_str()));  // braking load torque [Nm]
  else if (k == "hand" && g_plant) {
    const double w = atof(v.c_str());
    g_plant->energy.in += g_plant->P.J * (w * w - g_plant->w * g_plant->w) / 2;  // the hand gives it
    g_plant->P.locked = true;
    g_plant->w = w;
  }
  else if (k == "steps" && P("pin_step") > -1000) {
    const long n = atol(v.c_str());
    g_out[P("pin_dir")] = n > 0;
    g_steps.left = std::labs(n);
    g_steps.next = g_m->time() + 0.5 / C("step_hz", 1000);
  }
  else if (k == "amps" && sscanf(v.c_str(), "%lf,%lf,%lf", &g_amps[0], &g_amps[1], &g_amps[2]) == 3) g_amps_given = true;
  else if (k == "battery_open" && g_plant && g_plant->P.cbus > 0) g_plant->P.supply_open = atof(v.c_str()) != 0;
  else if (k == "coil_open" && g_stepper && (v == "a" || v == "b" || v == "none")) {
    g_coil_open = v == "a" ? 1 : v == "b" ? 2 : 0;
    stepperEnable();
  }
#ifdef SIM_MCU
  else if (simMotorLinked() && (k == "i2c_stuck" || k == "pwm_late")) { fprintf(stderr, "%s: not on a simulated STM32\n", line.c_str()); finish(2); }
#endif
  else if (sim_magnetic_fault(k.c_str(), atof(v.c_str()))) {}
  else { fprintf(stderr, "unknown simulator command %s\n", line.c_str()); finish(2); }
  if (k == "hall_open" || k == "hall_swap") {  // a level that changes raises an edge on the pin
    for (int j = 0; j < 3; j++) {
      const int pin = j == 0 ? P("pin_hall_a") : j == 1 ? P("pin_hall_b") : P("pin_hall_c");
      if (digitalRead(pin) == before[j]) continue;
#ifdef SIM_MCU
      if (simMotorLinked()) simMotorPinEdge(j);
#endif
      pinEdge(pin);
    }
  }
}
// encoder: A/B edges from the model; index high during one line per mechanical turn, enc_index turn (default 0.3)
// after the power-up position. sensor_rev: mounted the other way round (A and B exchanged: counts down going forward)
static void encEdge(int k) {
  if (C("sensor_rev", 0) != 0) k = 1 - k;
  pinEdge(k == 0 ? P("pin_enc_a") : P("pin_enc_b"));
#ifdef SIM_MCU
  if (simMotorLinked()) { simMotorPinEdge(3 + k); (g_plant ? g_plant->pause : g_stepper->pause) = true; }
#endif
  const long cpr = (long)(4 * C("ppr", 0));
  if (cpr > 0 && P("pin_enc_i") > -1000) {
    const long at = (long)(C("enc_index", 0.3) * cpr);
    const long pos = (((g_m->encCount() - at) % cpr) + cpr) % cpr;
    const int idx = pos < 4;
    if (idx != g_index) {
      g_index = idx; pinEdge(P("pin_enc_i"));
#ifdef SIM_MCU
      simMotorPinEdge(5);
#endif
    }
  }
}

// ---------------------------------------------------------------- SimpleFOC hardware_api (overrides the weak generic ones)
struct SimPwm { long freq; };
static SimPwm g_pwm;
// Time that the board needs between the reading of the sensors and the new duty cycles (calc_us), in loop() only: the
// motor turns and its current changes meanwhile. The PWM timer then takes the duty cycles at its next update.
static void calculate() { if (g_t_loop >= 0 && C("calc_us", 0) > 0) advance(C("calc_us", 0) * 1e-6); }
static void configureStepper(long f);
static void writeCoils(float ua, float ub);
[[maybe_unused]] static void configure3(long f) {
  if (g_stepper) { g_hybrid = true; static_cast<StepperModel*>(g_m)->hybrid = g_stepper->P.hybrid = true; configureStepper(f); return; }
  if (!f || f == NOT_SET) f = (long)C("pwm", 25000);
  g_pwm = {f};
  g_plant->configure((double)f, C("td", 0));  // 3PWM: the driver chip makes the dead time (perfect board: none)
}
static void writeDuty3(float a, float b, float c) {
  if (g_stepper) {  // hybrid wiring: coil A between legs A and C, coil B between legs B and C
    if (!std::isfinite(c)) { event("nan_duty", NAN, "the library wrote a duty cycle that is not finite"); c = 0; }
    writeCoils(a - c, b - c);
    return;
  }
  float d[3] = {a, b, c};
  for (float& x : d)
    if (!std::isfinite(x)) { event("nan_duty", NAN, "the library wrote a duty cycle that is not finite"); x = 0; }
  g_bldc->setDuty(d);
  if (P("pin_en") < -999 && P("pin_en_a") < -999) g_plant->setEnabled(true);  // no enable pin: always switching
}
// ---------------------------------------------------------------- stepper drivers (2PWM, 4PWM): two H-bridges
// The positive coil voltage is the one the library sets for a positive phase voltage, so that a correctly wired
// current sense reads it positive: 4PWM, each coil between two PWM legs, coil voltage (duty 1B - duty 1A) x bus
// (StepperDriver4PWM drives 1B for a positive voltage); 2PWM, one PWM per coil and direction pins (pin_dir_a,
// pin_dir_b: the first direction pin of each coil, low = positive voltage, as StepperDriver2PWM writes them before the
// duty). Enable: pin_en switches the bridge of coil A (and of coil B when pin_en2 is not
// wired), pin_en2 the bridge of coil B; no enable pin: both switch from the first duty written.
static void stepperEnable() {
  int mask;
  if (P("pin_en") < -999) mask = 3;
  else {
    const int a = digitalRead(P("pin_en")) != 0;
    mask = P("pin_en2") < -999 ? (a ? 3 : 0) : (a ? 1 : 0) | (digitalRead(P("pin_en2")) != 0 ? 2 : 0);
  }
  g_stepper->setCoilEnable(mask & ~g_coil_open);  // an unplugged coil carries no current, as a disabled bridge
}
static void configureStepper(long f) {
  if (!g_stepper) { event("wrong_driver", 0, "stepper driver on a three phase motor (motor without stepper=1)"); return; }
  if (!f || f == NOT_SET) f = (long)C("pwm", 25000);
  g_pwm = {f};
  g_stepper->configure((double)f);
}
static void writeCoils(float ua, float ub) {
  if (!g_stepper) return;
  float d[2] = {ua, ub};
  for (float& x : d)
    if (!std::isfinite(x)) { event("nan_duty", NAN, "the library wrote a duty cycle that is not finite"); x = 0; }
  g_stepper->setCoils(d[0], d[1]);
  stepperEnable();
}
static double dirSign(const char* pin) { return P(pin) < -999 || digitalRead(P(pin)) == 0 ? 1 : -1; }

#if !defined(SIM_HWAPI_V22) && !defined(SIM_MCU)
void* _configure2PWM(long f, const int, const int) { configureStepper(f); return &g_pwm; }
void _writeDutyCycle2PWM(float a, float b, void*) { calculate(); writeCoils(dirSign("pin_dir_a") * a, dirSign("pin_dir_b") * b); }
void* _configure4PWM(long f, const int, const int, const int, const int) { configureStepper(f); return &g_pwm; }
void _writeDutyCycle4PWM(float a1, float b1, float a2, float b2, void*) { calculate(); writeCoils(b1 - a1, b2 - a2); }
#endif

#if !defined(SIM_HWAPI_V22) && !defined(SIM_MCU)
void* _configure3PWM(long f, const int, const int, const int) { configure3(f); return &g_pwm; }
void _writeDutyCycle3PWM(float a, float b, float c, void*) { calculate(); writeDuty3(a, b, c); }
#elif !defined(SIM_MCU)  // library versions before v2.3.0: no driver parameter structure
void _configure3PWM(long f, const int, const int, const int) { configure3(f); }
void _writeDutyCycle3PWM(float a, float b, float c, int, int, int) { calculate(); writeDuty3(a, b, c); }
#endif

// ---------------------------------------------------------------- 6PWM driver: the six MOSFETs commanded one by one
// Wiring: pin_ah, pin_al, pin_bh... the pin on the gate driver input of the high and low side of each leg, optional
// pin_en. Two ways to make the dead time, as the MCU ports have (six_pwm_software):
//   0: complementary outputs of one timer, its dead time generator delays each switching on by dead_zone / frequency
//   1: six independent outputs, the code subtracts dead_zone / 2 from the high side duty and adds it to the low side
//      one: half of that time with a centre-aligned timer, and no full conduction of the low side at duty 0
// This is a perfect low level: the code of the MCU ports is not run here (sketches/targeted_stm32 does, for STM32).
#if !defined(SIM_HWAPI_V22) && !defined(SIM_MCU)
static int g_six_leg[3] = {0, 1, 2};  // leg of the inverter on the pins given as phase A, B, C
static int g_six_hi = 0, g_six_lo = 0;  // bit k: high / low side of leg k switches
static void sixGates() {
  int hi = 0, lo = 0;
  if (P("pin_en") < -999 || digitalRead(P("pin_en")) != 0)
    for (int k = 0; k < 3; k++) {
      hi |= (g_six_hi >> k & 1) << g_bldc->wire[k];
      lo |= (g_six_lo >> k & 1) << g_bldc->wire[k];
    }
  g_plant->setGates(hi, lo);
}
void* _configure6PWM(long f, float dead_zone, const int ah, const int al, const int bh, const int bl, const int ch, const int cl) {
  static const char* key[3][2] = {{"pin_ah", "pin_al"}, {"pin_bh", "pin_bl"}, {"pin_ch", "pin_cl"}};
  const int pin[3][2] = {{ah, al}, {bh, bl}, {ch, cl}};
  if (!g_plant) { event("wrong_driver", 0, "6PWM driver on a stepper motor"); return SIMPLEFOC_DRIVER_INIT_FAILED; }
  int legs = 0;
  for (int k = 0; k < 3; k++)
    for (int leg = 0; leg < 3; leg++)
      if (pin[k][0] == P(key[leg][0]) && pin[k][1] == P(key[leg][1])) { g_six_leg[k] = leg; legs |= 1 << leg; }
  if (legs != 7) {  // on a board: the wrong MOSFET conducts
    event("wrong_gate", 0, "the pins given to the 6PWM hardware function are not the high and low sides of the three legs");
    return SIMPLEFOC_DRIVER_INIT_FAILED;
  }
  if (!f || f == NOT_SET) f = (long)C("pwm", 25000);
  if (!std::isfinite(dead_zone) || dead_zone < 0 || dead_zone >= 1) { event("bad_dead_zone", dead_zone, "dead zone outside 0..1"); dead_zone = 0; }
  const bool software = C("six_pwm_software", 0) != 0;
  g_pwm = {f};
  g_plant->configure((double)f, dead_zone / (double)f * (software ? 0.5 : 1));
  g_plant->setSplitCompare(software);
  g_six = true; g_six_hi = g_six_lo = 0;
  sixGates();
  return &g_pwm;
}
void _writeDutyCycle6PWM(float a, float b, float c, PhaseState* ps, void*) {
  calculate();
  const float in[3] = {a, b, c};
  float d[3];
  g_six_hi = g_six_lo = 0;
  for (int k = 0; k < 3; k++) {
    const int leg = g_six_leg[k];
    d[leg] = in[k];
    if (!std::isfinite(d[leg])) { event("nan_duty", NAN, "the library wrote a duty cycle that is not finite"); d[leg] = 0; }
    if (ps[k] == PhaseState::PHASE_ON || ps[k] == PhaseState::PHASE_HI) g_six_hi |= 1 << leg;
    if (ps[k] == PhaseState::PHASE_ON || ps[k] == PhaseState::PHASE_LO) g_six_lo |= 1 << leg;
  }
  g_bldc->setDuty(d);
  sixGates();
}
#else
static void sixGates() {}
#endif

// ---------------------------------------------------------------- hooks for the suite sketches of this repository
// sim_cfg: a value of the scenario file (e.g. the true sensor zero to skip the alignment when a run starts at a later
// phase). sim_script_next: the next "%<line>" of the scenario (script lines given to the sketch's own code instead of
// the Commander; the sketch reads them where it would run the Commander, so both arrive in the same loop).
// sim_truth: the true state of the model now, as the library should see it (sim_truth.h). sim_end: end of the run.
// sim_check_hall: the hall state the library decoded (HallSensor::hall_state), compared after every loop with the
// true hall state of the model: events hall_state_invalid (000 / 111) and hall_state_wrong (other than the model).
static std::vector<std::string> g_script;
double sim_cfg(const char* k, double d) {
  Setting* s = findSetting(k);
  if (!s) return d;
  s->read = true;
  return s->value;
}
bool sim_script_next(char* buf, int n) {
  if (g_script.empty()) return false;
  snprintf(buf, n, "%s", g_script.front().c_str());
  g_script.erase(g_script.begin());
  return true;
}
void sim_check_hall(int state) {
  if (!g_m || g_t_setup < 0) return;
  if (state == 0 || state == 7) event("hall_state_invalid", state, "the library's hall state is 000 or 111");
  if (state != g_m->hallCode()) event("hall_state_wrong", state, "the library's hall state differs from the model's");
}

SimLeg sim_leg(int k) {
  SimLeg x;
  if (g_bldc) g_plant->gates(g_bldc->wire[k], x.high, x.low, x.dead);
  return x;
}
double sim_low_side_current(int k) { return g_bldc ? g_plant->adc_true[g_bldc->wire[k]] : 0; }
static void finish(int code);
void sim_end() { finish(0); }
void sim_load(double nm) { g_m->setLoad(nm); }
SimTruth sim_truth() {
  SimTruth x;
  g_m->currents(x.ia, x.ib, x.ic);
  x.t = g_m->time();
  x.id = g_m->id(); x.iq = g_m->iq(); x.speed = g_m->speed();
  if (!g_bldc) { x.angle_el = g_stepper->elAngle(); return x; }
  // electrical frame of the driver legs: leg A is the axis of motor phase wire[0]; two motor wires swapped (odd
  // order) mirror it, the motor then turns the other way for the same field
  const int* w = g_bldc->wire;
  const double s = (w[1] - w[0] + 3) % 3 == 1 ? 1 : -1;
  x.angle_el = s * (g_plant->th - w[0] * 2 * M_PI / 3);
  x.iq *= s; x.speed *= s;
  return x;
}

// ---------------------------------------------------------------- simulation and trace
static FILE* g_trace = nullptr;
static double g_next_rec = 0;
static FILE* g_power = nullptr;
static FILE* g_fine = nullptr;  // the current rises in a few ms: too fast for the trace
static double g_fine_next = 0, g_fine_end = -1;
static void fineFrom(double t) {
  if (!g_fine) return;
  if (t > g_fine_end) g_fine_next = t;
  g_fine_end = t + C("fine_t", 0.05);
}
static void record() {
  double a, b, c;
  g_m->currents(a, b, c);
  fprintf(g_trace, "%.6f,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%.6g,%.5f,%.5f,%.5f,%d\n", g_m->time(), g_m->speed(),
          g_m->angle(), g_m->id(), g_m->iq(), a, b, c, g_m->duty(0), g_m->duty(1), g_m->duty(2),
          g_m->enabled() ? 1 : 0);
  if (!g_power) return;
  static double t0 = 0, q0 = 0, i = 0;  // battery current: mean since the last line
  const Plant& p = *g_plant;
  if (p.time() > t0) { i = (p.isup_acc - q0) / (p.time() - t0); t0 = p.time(); q0 = p.isup_acc; }
  fprintf(g_power, "%.6f,%.6g,%.6g,%d,%.6g,%.5g,%.5g,%.5g,%.5g,%.5g,%.5g,%.5g,%.6g\n", p.time(), p.vb, i, p.bms.trip, p.e_av,
          p.heat.tj[0], p.heat.tj[1], p.heat.tj[2], p.heat.tj[3], p.heat.tj[4], p.heat.tj[5], p.heat.ts, p.e_brake);
}
#ifdef SIM_MCU
// ---------------------------------------------------------------- the motor on the pins of the simulated STM32
static int g_leg_state[3] = {0, 0, 0};  // asked by the pins: 1 high side on, 0 low side on, 2 none
static double g_leg_edge[3] = {-1, -1, -1};  // last switching of the leg
static bool g_side_on[3][2];                 // low, high side asked on by the pins
static double g_side_off[3][2] = {{-1, -1}, {-1, -1}, {-1, -1}};  // the last time it was switched off
static double legDead() { return C("td", 0) + C("tsw", 0); }  // made by the driver chip; 6PWM: only tsw, what a MOSFET takes more to switch on than off
// stepper motor: two H-bridges (2PWM, 4PWM), or the three legs of a 3PWM driver (hybrid), without dead time as on the generic board
static void linkCoils(double t) {
  int v[2], mask = 0;
  double duty[2];
  if (simMotorCoils()) {
    for (int x = 0; x < 2; x++) { v[x] = simMotorCoil(x, t); duty[x] = simMotorCoilDuty(x); mask |= simMotorLegEnabled(x) << x; }
  } else {
    static_cast<StepperModel*>(g_m)->hybrid = g_stepper->P.hybrid = g_hybrid = true;
    const int c = simMotorHigh(2, t);
    for (int x = 0; x < 2; x++) {
      v[x] = simMotorHigh(x, t) - c;
      duty[x] = simMotorDuty(x) - simMotorDuty(2);
      mask |= (simMotorLegEnabled(x) && simMotorLegEnabled(2)) << x;
    }
  }
  g_stepper->setBridges(v, duty, mask & ~g_coil_open);
}
static double linkLegs() {  // the state of the legs now; returns the instant of the next change
  const double t = g_m->time();
  static double until = -1;
  static long changes = -1;
  if (t < until - 1e-12 && changes == simMotorChanges()) return until;
  changes = simMotorChanges();
  int st[3], mask = 0;
  double duty[3], next = simMotorEdge(t);
  if (g_stepper) { linkCoils(t); return until = next; }
  for (int k = 0; k < 3; k++) {
    const int m = g_bldc->wire[k];
    const bool high = simMotorHigh(k, t), low = simMotorLow(k, t);
    if (simMotorSix()) {
      if (high && low) event("shoot_through", k, "6PWM: the high and the low side of a leg are on at the same time (leg)");
      for (int s = 0; s < 2; s++) {
        const bool now = s ? high : low;
        const double gap = t - g_side_off[k][!s];
        if (now && !g_side_on[k][s] && g_side_off[k][!s] >= 0 && gap < C("dead_min", 40e-9))
          event("short_dead_time", gap, "6PWM: a side of a leg switched on less than dead_min after the other one was switched off [s]");
        if (!now && g_side_on[k][s]) g_side_off[k][s] = t;
      }
      g_side_on[k][0] = low; g_side_on[k][1] = high;
    }
    const int state = high ? 1 : low ? 0 : 2;
    if (state != g_leg_state[k]) { g_leg_state[k] = state; g_leg_edge[k] = t; }
    const double ready = g_leg_edge[k] + legDead();
    const bool on = simMotorLegEnabled(k), wait = t < ready - 1e-12;
    if (wait) next = std::min(next, ready);
    st[m] = !on || wait ? 2 : state;
    duty[m] = simMotorDuty(k);
    mask |= on << m;
  }
  g_plant->setLegs(st, duty, mask);
  return until = next;
}
double simSenseVolts(int k, double t) {
  double x[3];
  g_m->currents(x[0], x[1], x[2]);
  double i = x[k];
  if (simMotorLowSide()) {
    // the shunt carries the current while the low side is on; amplifier with the time constant ls_settle
    const double on = t - g_leg_edge[k] - legDead(), settle = C("ls_settle", 0);
    if (!simMotorLow(k, t) || on < 0) i = C("ls_off", 0);
    else if (settle > 0) i *= 1 - std::exp(-on / settle);
  }
  return senseVolts(P(k == 0 ? "pin_cs_a" : k == 1 ? "pin_cs_b" : "pin_cs_c"), i);
}
bool simMotorPinLevel(int which) {
  static const char* k[7] = {"pin_hall_a", "pin_hall_b", "pin_hall_c", "pin_enc_a", "pin_enc_b", "pin_enc_i", "pin_mag_pwm"};
  return digitalRead(P(k[which])) != 0;
}
void simMotorCalculate(float a, float b, float c) {
  if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c)) event("nan_duty", NAN, "the library wrote a duty cycle that is not finite");
  if (g_t_loop < 0) advance(C("micros_us", 1) * 1e-6);  // start-up: a turn of less than 1 us is not one of 0 us (search of the index on an H7)
  calculate();
}
#endif
static void finish(int code);
static void advance(double s) {
  if (!g_m) return;
  // sim_h: physics step (investigation: event timing resolution); default 10 us
  const double h = C("sim_h", 10e-6), rec_dt = C("rec_dt", 1e-3);
  const double end = g_m->time() + s;
  g_in_advance = true;
  while (g_m->time() < end - 1e-12) {
    double dt = std::min(std::min(h, end - g_m->time()), std::max(1e-12, std::min(magNext(), g_steps.next) - g_m->time()));
#ifdef SIM_MCU
    dt = std::min(dt, std::max(1e-12, simMcuNext() - g_m->time()));
    if (simMotorLinked()) dt = std::min(dt, std::max(1e-12, linkLegs() - g_m->time()));
#endif
    g_m->advance(dt);
#ifdef SIM_MCU
    if (simMcuNext() <= g_m->time() + 1e-12) simMcuRun();
#endif
    while (g_m->time() >= magNext() - 1e-12) magEvent();
    stepEvent();
    monitor();
    while (g_m->time() >= g_next_rec) { record(); g_next_rec += rec_dt; }
    if (g_m->time() < g_fine_end && g_m->time() >= g_fine_next - 1e-12) {
      fprintf(g_fine, "%.6f,%.6g\n", g_m->time(), g_m->iq());
      g_fine_next += C("fine_dt", 0);
    }
    if (g_t_setup < 0 && g_m->time() > C("setup_max", 30)) {
      event("setup_timeout", g_m->time(), "setup() did not return within setup_max seconds");
      finish(3);
    }
    if (g_t_loop >= 0 && g_m->time() - g_t_loop > g_loop_max) finish(5);
    if (g_stop) finish(6);
  }
  g_in_advance = false;
}

// A setup() that waits for a command: each look at the port takes 10 us, and the "$" lines come at their time
void sim_serial_poll() {
  if (g_early.empty() || g_t_setup >= 0 || g_in_advance) return;
  advance(10e-6);
  if (g_m->time() < g_early.front().first) return;
  for (char c : g_early.front().second + "\n") Serial.in.push_back(c);
  fprintf(g_serial, "\n[sim] > %s\n", g_early.front().second.c_str());
  g_early.erase(g_early.begin());
}

static std::chrono::steady_clock::time_point g_wall0;
static double g_t_last_loop = -1;
// energy that the model made or lost (0 in a right model), and the size of all the energy that went through it [J]
static double energyMissing() { return g_stepper ? g_stepper->energy.missing() : g_plant->energyMissing(); }
static double energySize() { return g_stepper ? g_stepper->energy.size() : g_plant->energy.size(); }
static void finish(int code) {
#ifdef SIM_MCU
  if (simMotorLinked() && simEdgesLost()) event("mcu_edges_lost", simEdgesLost(), "edges of the sensor that came while the interrupt of the one before was still waiting");
#endif
  if (std::fabs(energyMissing()) > 0.005 * energySize() + 1e-3)
    event("energy_balance", energyMissing(), "fault of the simulator: energy made or lost by the motor model [J]");
  const itimerval off = {};
  setitimer(ITIMER_PROF, &off, nullptr);
  FILE* f = fopen((g_out_dir + "/events.csv").c_str(), "w");
  fprintf(f, "kind,first,last,count,peak,detail\n");
  for (auto& kv : g_events)
    fprintf(f, "%s,%.6f,%.6f,%ld,%.6g,%s\n", kv.first.c_str(), kv.second.first, kv.second.last, kv.second.count,
            kv.second.peak, kv.second.detail.c_str());
  fclose(f);
  f = fopen((g_out_dir + "/info.txt").c_str(), "w");
  const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_wall0).count();
  fprintf(f, "t_setup=%.6f\nt_loop=%.6f\nt_end=%.6f\nwall_s=%.3f\nexit=%d\n", g_t_setup, g_t_last_loop, g_m->time(),
          wall, code);
#ifdef SIM_MCU
  if (g_loops) fprintf(f, "loop_taken_us=%.3f\n", g_loop_sum / g_loops * 1e6);
#endif
  fprintf(f, "energy_missing=%.6g\nenergy_size=%.6g\n", energyMissing(), energySize());
  fclose(f);
  f = fopen((g_out_dir + "/unread.txt").c_str(), "w");  // settings of the scenario that nothing asked for (suite/idle.py)
  for (auto& kv : cfg) if (!kv.second.read) fprintf(f, "%s\n", kv.first.c_str());
  fclose(f);
  fclose(g_trace);
  if (g_fine) fclose(g_fine);
  if (g_power) fclose(g_power);
  fclose(g_serial);
  if (g_timed) fclose(g_timed);
#ifdef SIM_MCU
  fflush(nullptr);
  _exit(code);  // a board never ends: no destructor of the program runs
#endif
  exit(code);
}

// Endless loop in the tested code: a tick every second of processor time (so a busy computer does not matter) looks
// whether the simulated time still moves. The run is over then, so the files are written from the signal handler.
static int g_frozen_s = 10;
static void onTick(int) {
  static double last = -1;
  static int same = 0;
  if (g_m->time() != last) { last = g_m->time(); same = 0; return; }
  if (++same >= g_frozen_s) finish(4);
}
static void startTicks() {
  const itimerval every = {{1, 0}, {1, 0}};
  setitimer(ITIMER_PROF, &every, nullptr);
}
#include "shared_start.h"
static void onTerm(int) { g_stop = 1; if (g_child > 0) kill(g_child, SIGTERM); }
static void watch() {
  g_frozen_s = (int)C("frozen_s", 10);
  g_loop_max = C("loop_max", 30);
  struct sigaction sa = {};
  sa.sa_flags = SA_RESTART;
  sa.sa_handler = onTick;
  sigaction(SIGPROF, &sa, nullptr);
  sa.sa_handler = onTerm;
  sigaction(SIGTERM, &sa, nullptr);
  startTicks();
}

static bool readScenario(const char* path, const char* dir, std::map<std::string, Setting>& settings) {
  std::ifstream f(path);
  if (!f) { fprintf(stderr, "cannot read %s\n", path); return false; }
  Scenario s;
  s.dir = dir;
  std::string ln;
  while (std::getline(f, ln)) {
    if (ln.empty() || ln[0] == '#') continue;
    if (ln[0] == '@') {
      const size_t sp = ln.find(' ');
      s.cmds.push_back({atof(ln.c_str() + 1), sp == std::string::npos ? "" : ln.substr(sp + 1)});
      continue;
    }
    const size_t eq = ln.find('=');
    if (ln[0] == '$') {
      const size_t sp = ln.find(' ');
      if (sp != std::string::npos) g_early.push_back({atof(ln.c_str() + 1), ln.substr(sp + 1)});
      continue;
    }
    if (eq != std::string::npos) settings[ln.substr(0, eq)].value = atof(ln.c_str() + eq + 1);
  }
  s.tsim = settings.count("tsim") ? settings["tsim"].value : 5;
  g_group.push_back(s);
  return true;
}

int main(int argc, char** argv) {
  if (argc < 3 || argc % 2 == 0) { fprintf(stderr, "usage: %s <scenario.cfg> <output dir> [more of them, same settings]\n", argv[0]); return 2; }
  g_wall0 = std::chrono::steady_clock::now();
  g_out_dir = argv[2];
  if (!readScenario(argv[1], argv[2], cfg)) return 2;
  for (int k = 3; k + 1 < argc; k += 2) {
    std::map<std::string, Setting> other;
    if (!readScenario(argv[k], argv[k + 1], other)) return 2;
    bool same = other.size() == cfg.size();
    for (auto& kv : cfg) same = same && other.count(kv.first) && (kv.first == "tsim" || other[kv.first].value == kv.second.value);
    if (!same) { fprintf(stderr, "%s: not the settings of %s\n", argv[k], argv[1]); return 2; }
  }
  g_cfg_loaded = true;
  g_trace = fopen((g_out_dir + "/trace.csv").c_str(), "w");
  g_serial = fopen((g_out_dir + "/serial.log").c_str(), "w");
  if (getenv("SIM_TIMED_SERIAL")) g_timed = fopen((g_out_dir + "/serial_timed.log").c_str(), "w");
  if (!g_trace || !g_serial) { fprintf(stderr, "cannot write in %s\n", argv[2]); return 2; }
  fprintf(g_trace, "t,w,angle,id,iq,ia,ib,ic,da,db,dc,en\n");
  if (C("fine_dt", 0) > 0) {
    g_fine = fopen((g_out_dir + "/fine.csv").c_str(), "w");
    if (!g_fine) { fprintf(stderr, "cannot write in %s\n", argv[2]); return 2; }
    fprintf(g_fine, "t,iq\n");
  }

  // perfect board: ideal bus, no dead time, no switching delay, no current sense error or noise
  PlantParams pp;
  // perfect board by default; the variants of tests/variants.yaml set the imperfections
  pp.vbus = C("vbus", 12); pp.td = C("td", 0); pp.tsw = C("tsw", 0); pp.coss = C("coss", 0); pp.tasym = C("tasym", 0); pp.qboot = C("qboot", 0); pp.noise = 0;
  pp.vf = C("vf", 0.8); pp.rds = C("rds", 0.005);
  pp.dta = C("dta", 0); pp.dtb = C("dtb", 0); pp.dtc = C("dtc", 0);  // per leg dead time and edge shift [s]
  pp.dsa = C("dsa", 0); pp.dsb = C("dsb", 0); pp.dsc = C("dsc", 0);
  pp.cog = C("cog", 0); pp.ncog = C("ncog", 132); pp.cogph = C("cogph", 0);
  pp.cog2 = C("cog2", 0); pp.ncog2 = C("ncog2", 0); pp.cogph2 = C("cogph2", 0); pp.cog3 = C("cog3", 0); pp.ncog3 = C("ncog3", 0); pp.cogph3 = C("cogph3", 0);
  pp.h5 = C("h5", 0); pp.h7 = C("h7", 0);
  pp.hea = C("hea", 0); pp.heb = C("heb", 0); pp.hec = C("hec", 0); pp.hjit = C("hjit", 0);
  pp.R = C("R", 5); pp.Ld = C("Ld", C("L", 2e-3)); pp.Lq = C("Lq", C("L", 2e-3)); pp.kv = C("kv", 100);
  pp.lsat = C("lsat", 0); pp.isat = C("isat", 10);  // magnetic saturation, eddy currents (sim/model/plant.h)
  pp.ed = C("ed", 0); pp.eq = C("eq", 0); pp.fe = C("fe", 3000); pp.feq = C("feq", 0);
  pp.ed2 = C("ed2", 0); pp.eq2 = C("eq2", 0); pp.fe2 = C("fe2", 15000); pp.feq2 = C("feq2", 0);
  pp.pp = (int)C("pp", 11);
  pp.J = C("J", 1e-4); pp.tc = C("tc", 0.002); pp.B = C("B", 1e-5); pp.ts = C("ts", 0); pp.vs = C("vs", 0.05);
  pp.tl = C("tl", 0); pp.tload = C("tload", 0); pp.brake = C("brake", 1) != 0;
  pp.th0 = C("th0", 20) * M_PI / 180; pp.ppr = C("ppr", 0); pp.fpwm = C("pwm", 25000);
  pp.seed = (uint32_t)C("seed", 12345);
  pp.hdiv = C("model_div", 48);  // long scenarios: coarser model steps (faster)
  // power stage: bus capacitor and battery, MOSFET losses (docs/power.md)
  pp.cbus = C("cbus", 0); pp.rsup = C("rsup", 0.1); pp.esr = C("esr", 0); pp.isink = C("isink", 0); pp.isrc = C("isrc", 0); pp.vbr = C("vbr", 0);
  pp.rbrake = C("rbrake", 0); pp.vbrake = C("vbrake", 0); pp.vbrake_hyst = C("vbrake_hyst", pp.vbrake_hyst);
  BmsParams& bp = pp.bms;
  bp.idis = C("bms_idis", bp.idis); bp.tdis = C("bms_tdis", bp.tdis); bp.idis2 = C("bms_idis2", bp.idis2);
  bp.tdis2 = C("bms_tdis2", bp.tdis2); bp.ichg = C("bms_ichg", bp.ichg); bp.tchg = C("bms_tchg", bp.tchg);
  bp.vmax = C("bms_vmax", bp.vmax); bp.tvmax = C("bms_tvmax", bp.tvmax); bp.vmin = C("bms_vmin", bp.vmin);
  bp.tvmin = C("bms_tvmin", bp.tvmin);
  HeatParams& hp = pp.heat;
  hp.on = C("heat", 0) != 0; hp.rds_tc = C("rds_tc", hp.rds_tc); hp.ton = C("sw_on", hp.ton); hp.toff = C("sw_off", hp.toff);
  hp.qrr = C("qrr", hp.qrr); hp.rjc = C("rth_jc", hp.rjc); hp.cj = C("cth_j", hp.cj); hp.rcs = C("rth_cs", hp.rcs);
  hp.cc = C("cth_c", hp.cc); hp.rsa = C("rth_sa", hp.rsa); hp.cs = C("cth_s", hp.cs); hp.tamb = C("tamb", hp.tamb);
  if (C("stepper", 0) != 0) {  // two phase stepper motor on two H-bridges, or on a three phase driver
    StepperParams sp;
    sp.vbus = pp.vbus; sp.vf = pp.vf; sp.fpwm = pp.fpwm; sp.pp = pp.pp; sp.R = pp.R; sp.L = C("L", 2.8e-3);
    sp.kt = C("kt", 0.17); sp.det = C("det", 0.01); sp.J = pp.J; sp.B = pp.B; sp.tc = pp.tc; sp.tl = pp.tl;
    sp.tload = pp.tload; sp.th0 = C("th0", 0) * M_PI / 180; sp.ppr = pp.ppr; sp.hdiv = C("model_div", 16); sp.td = pp.td;
    StepperModel* m = new StepperModel(sp);
    g_stepper = &m->p;
    g_stepper->onEnc = encEdge;
    g_m = m;
  } else {
    BldcModel* m = new BldcModel(pp);
    g_bldc = m;
    g_plant = &m->p;
    m->wire[0] = (int)C("wire_a", 0); m->wire[1] = (int)C("wire_b", 1); m->wire[2] = (int)C("wire_c", 2);
    g_plant->onHall = hallEdge;
    g_plant->onEnc = encEdge;
    g_m = m;
  }
  // hall_swap0: hall wires A and B swapped from power-up (a wiring mistake the start-up must find or survive)
  if (C("hall_swap0", 0) != 0) std::swap(g_hall_map[0], g_hall_map[1]);
  if (g_plant && (pp.cbus > 0 || hp.on)) {
    g_power = fopen((g_out_dir + "/power.csv").c_str(), "w");
    if (!g_power) { fprintf(stderr, "cannot write in %s\n", argv[2]); return 2; }
    fprintf(g_power, "t,vbus,ibat,trip,e_av,tj_ah,tj_al,tj_bh,tj_bl,tj_ch,tj_cl,t_sink,e_brake\n");
  }
  record();
  g_next_rec = C("rec_dt", 1e-3);

  const double loop_s = C("loop_us", 100) * 1e-6;
  C("tsim", 5);  // read above
  watch();
  // start_us: the board starts a little later (suite/spread.py): the program runs at other instants of the PWM period
  // and of the trace. Once more after setup(): a setup() that waits for a pulse of the sensor (MagneticSensorPWM) is
  // back in step with it, whatever the time it started
  const double start_s = C("start_us", 0) * 1e-6;
  if (start_s > 0) advance(start_s);
#ifdef SIM_MCU
  simMcuStart();
#endif
  setup();
  // loop() starts at a whole number of GRID, whatever the time setup() took: a longer alignment or wait does not move the instants
  // of all that follows within the period of the PWM
  const double GRID = 0.1;
  advance(std::ceil(g_m->time() / GRID - 1e-9) * GRID - g_m->time());
  if (start_s > 0) advance(start_s);
  g_t_setup = g_m->time();
  fprintf(g_serial, "\n[sim] setup() returned at %.3f s\n", g_t_setup);
  size_t ci = 0;
  while (true) {
    separateIfNeeded(g_m->time(), g_t_setup);
    const std::vector<Command>& cmds = g_group[0].cmds;
    if (!(g_m->time() < g_t_setup + g_group[0].tsim)) break;
    while (ci < cmds.size() && g_t_setup + cmds[ci].t <= g_m->time()) {
      fineFrom(g_m->time());
      if (!cmds[ci].line.empty() && cmds[ci].line[0] == '!') {
        fprintf(g_serial, "\n[sim %.3f s] simulator: %s\n", g_m->time() - g_t_setup, cmds[ci].line.c_str() + 1);
        applyFault(cmds[ci].line);
        ci++;
        continue;
      }
      if (!cmds[ci].line.empty() && cmds[ci].line[0] == '%') {
        fprintf(g_serial, "\n[sim %.3f s] script: %s\n", g_m->time() - g_t_setup, cmds[ci].line.c_str() + 1);
        g_script.push_back(cmds[ci].line.substr(1));
        ci++;
        continue;
      }
      for (char c : cmds[ci].line) Serial.in.push_back(c);
      Serial.in.push_back('\n');
      fprintf(g_serial, "\n[sim %.3f s] > %s\n", g_m->time() - g_t_setup, cmds[ci].line.c_str());
      ci++;
    }
    if (g_loop_pause > 0) { const double d = g_loop_pause; g_loop_pause = 0; advance(d); }
    const double t_loop = g_m->time();
    g_t_loop = g_t_last_loop = t_loop;
    loop();
    g_t_loop = -1;
#ifdef SIM_MCU
    g_loop_sum += g_m->time() - t_loop;
    g_loops++;
#endif
    advance(std::max(0.0, loop_s - (g_m->time() - t_loop)));
  }
  finish(0);
}
