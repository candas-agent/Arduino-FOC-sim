// The gate driver chips of Arduino-FOC-drivers (suite/targeted.py, docs/targeted.md), each one against the registers of its datasheet:
// what init() leaves, every setting, every flag, the enable pin. No motor turns. One chip (sim_cfg "use") and 3 or 6 PWM inputs
// (sim_cfg "six") per run; output as in sketches/targeted_math: CHECK <ok|FAIL> <chip>: <what> [<situation>] | <detail>
#include <SimpleFOC.h>
#include <SimpleFOCDrivers.h>
#include <stdarg.h>
#include "spi_chip.h"
#include "drivers/drv8316/drv8316.h"
// DRV8316 and DRV832x declare the same names: only one of them fits in a program without these lines
#define PWM6_Mode PWM6_Mode832x
#define PWM3_Mode PWM3_Mode832x
#include "drivers/drv832x/drv832x.h"
#undef PWM6_Mode
#undef PWM3_Mode
#include "drivers/drv8376/drv8376.h"
#include "drivers/tmc6200/TMC6200.hpp"
#define ARDUINO_AVR_NANO   // the board of the SimpleFOCNano shield; its pins are those of the simulated board
#include "drivers/simplefocnano/SimpleFOCNanoDriver.h"
#include "drivers/simplefocnano/SimpleFOCNanoDriver.cpp"

static constexpr int CS = 10, EN = 8;
static const char* g_name = "";
static void check(bool ok, const char* what, const char* kind, const char* fmt, ...) {
  char detail[300], line[420];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s: %s [%s] | %s", ok ? "ok" : "FAIL", g_name, what, kind, detail);
  Serial.println(line);
}

// the registers of any of these chips, and the pin that puts it to sleep (registers back to their defaults) or cuts its outputs
struct GateChip : SpiChip {
  uint32_t reg[128] = {}, defaults[128] = {};
  long refused = 0;
  bool sleeps, awake = true;      // sleeps: a low level on EN puts the chip to sleep, else a high level only cuts the outputs
  int level = 0;                  // of the pin EN, held low by the chip
  GateChip(int mode, bool sleeps) : SpiChip(CS, mode), sleeps(sleeps) {}
  void reset() { memcpy(reg, defaults, sizeof reg); }
  void wired(bool pin) { awake = !(sleeps && pin); reset(); }
  void pin(int p, int v) override {
    if (p == EN && v != level) { level = v; if (sleeps) { awake = v; reset(); } }
    SpiChip::pin(p, v);
  }
  bool driving() { return sleeps ? level == 1 : level == 0; }
};
// DRV8316: read, 6 bits of address, even parity of the 16 bits, 8 of data; the answer in the same frame
struct Drv8316Chip : GateChip {
  Drv8316Chip() : GateChip(1, false) { defaults[3] = 3; defaults[4] = 0x60 & 0x3F; defaults[5] = 0x46 & 0x1F; defaults[6] = 0x10; defaults[0] = 8; }
  void got(size_t k) override { if (k == 0) out = {(uint8_t)reg[0], (uint8_t)reg[in[0] >> 1 & 0x3F]}; }
  void done() override {
    const int a = in[0] >> 1 & 0x3F;
    if (in.size() != 2 || ones(in16()) & 1) { refused++; return; }
    if (in[0] >> 7 || a < 3) return;
    if (reg[3] == 6 && a != 3) { refused++; return; }   // locked
    reg[a] = in[1];
    if (a == 4 && in[1] & 1) { reg[4] &= ~1u; reg[0] = reg[1] = reg[2] = 0; }
  }
};
// DRV832x: read, 4 bits of address, 11 of data. Asleep when ENABLE is low: no answer (the line stays high), registers lost
struct Drv832xChip : GateChip {
  Drv832xChip() : GateChip(1, true) { defaults[3] = 0x3FF; defaults[4] = 0x7FF; defaults[5] = 0x159; defaults[6] = 0x283; }
  void got(size_t k) override {
    if (!awake) { out = {0xFF, 0xFF}; return; }
    if (k == 0) out = {0, (uint8_t)reg[in[0] >> 3 & 15]};
  }
  void start() override { if (!awake) out = {0xFF, 0xFF}; }
  uint8_t transfer(uint8_t sent, const SPISettings& s) override {   // the address is known before the first bit of data
    if (awake && selected && in.empty()) { const int a = sent >> 3 & 15; out = {(uint8_t)(reg[a] >> 8), (uint8_t)reg[a]}; }
    return SpiChip::transfer(sent, s);
  }
  void done() override {
    const int a = in[0] >> 3 & 15;
    if (!awake || in.size() != 2) { refused++; return; }
    if (in[0] >> 7 || a < 2 || a > 6) return;
    if (reg[3] >> 8 == 6 && a != 3 && !(a == 2 && (in[0] & 7) == (reg[2] >> 8 & 7))) { refused++; return; }
    reg[a] = in16() & 0x7FF;
    if (a == 2 && reg[2] & 1) { reg[2] &= ~1u; reg[0] = reg[1] = 0; }
  }
};
// DRV8376: parity, 6 bits of address, read, then parity and 15 bits; the parity is not checked as long as SPI_PEN is 0
struct Drv8376Chip : GateChip {
  Drv8376Chip() : GateChip(1, false) { defaults[0] = 0x80; }
  void got(size_t k) override { if (k == 0) { const uint32_t v = reg[in[0] >> 1 & 0x3F]; out = {0, (uint8_t)(v >> 8), (uint8_t)v}; } }
  void done() override {
    const int a = in[0] >> 1 & 0x3F;
    if (in.size() != 3) { refused++; return; }
    if (in[0] & 1 || a < 0x10) return;
    const uint16_t v = (in[1] << 8 | in[2]) & 0x7FFF;
    if (a == 0x3F) { if (v >> 12 == 5) reg[a] = v & 0xFFF; else refused++; return; }
    if (reg[0x3F] & 0x80) { refused++; return; }        // locked
    if (a == 0x17) { if (v & 1) reg[0] = reg[2] = reg[4] = reg[5] = reg[6] = reg[7] = 0; return; }
    reg[a] = v;
  }
};
// TMC6200: write, 7 bits of address, 32 of data; the answer in the same frame
struct Tmc6200Chip : GateChip {
  Tmc6200Chip() : GateChip(3, false) { defaults[4] = 0x10000000; defaults[1] = 1; defaults[9] = 0x13010606; defaults[10] = 0x00080000; }
  void got(size_t k) override { if (k == 0) { const uint32_t v = reg[in[0] & 127]; out = {0, (uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v}; } }
  void done() override {
    if (in.size() != 5) { refused++; return; }
    if (!(in[0] >> 7)) return;
    const int a = in[0] & 127;
    const uint32_t v = (uint32_t)in[1] << 24 | in[2] << 16 | in[3] << 8 | in[4];
    if (a == 1) reg[1] &= ~v; else if (a != 4) reg[a] = v;
  }
  bool driving() { return level == 1; }                  // DRV_EN
};

// one setting: the field takes each value, the others of the register stay, the driver reads it back
template <class S, class G> static void field(GateChip& c, const char* what, int address, int low, int bits, S set, G get, bool inverted = false) {
  const uint32_t mask = (1u << bits) - 1;
  char bad[120] = "";
  for (uint32_t fill : {0u, 1u})
    for (uint32_t v = 0; v <= mask; v++) {
      const uint32_t others = (c.reg[address] & ~(mask << low)), in_chip = inverted ? v ^ 1 : v;
      c.reg[address] = others | (fill ? mask << low : 0);
      set(v);
      const uint32_t back = get(v);
      if (!*bad && (c.reg[address] != (others | in_chip << low) || back != v))
        snprintf(bad, sizeof bad, "%u sent: register %x, %x expected; read back %u", v, c.reg[address], others | in_chip << low, back);
    }
  check(!*bad, what, "settings", "%s", *bad ? bad : "every value right");
}
#define FIELD(what, type, name, address, low, bits) field(c, what, address, low, bits, [&](uint32_t v) { d.set##name((type)v); }, [&](uint32_t) { return (uint32_t)d.get##name(); })
#define SWITCH(what, name, address, low) field(c, what, address, low, 1, [&](uint32_t v) { d.set##name(v); }, [&](uint32_t) { return (uint32_t)d.is##name(); })
#define SWITCH_OFF(what, name, address, low) field(c, what, address, low, 1, [&](uint32_t v) { d.set##name(v); }, [&](uint32_t) { return (uint32_t)d.is##name(); }, true)
#define SET_ONLY(what, call, address, low, bits) field(c, what, address, low, bits, [&](uint32_t v) { call; }, [&](uint32_t v) { return v; })
#define SET_OFF(what, call, address, low) field(c, what, address, low, 1, [&](uint32_t v) { call; }, [&](uint32_t v) { return v; }, true)

// power-up, init(), enable() as in a sketch; mode: the PWM mode the chip must be in, in `address`
template <class D> static void startUp(GateChip& c, D& d, bool pin, int address, int low, int bits, uint32_t want) {
  sim_spi_device = &c;
  c.wired(pin);
  d.voltage_power_supply = 12;
  d.init();
  if (!pin) check(SPI.begun, "init() starts the SPI bus", "usual", SPI.begun ? "SPI.begin() called" : "SPI.begin() is not called, nor asked for in the README");
  SPI.begin();
  if (!pin) check(sim_pin_mode(CS) == OUTPUT, "init() prepares the chip select pin", "usual", "pinMode %d (OUTPUT is %d)", sim_pin_mode(CS), OUTPUT);
  if (!pin) check(c.wrong_mode == 0, "edge of the clock", "usual", "%ld bytes sent with the wrong SPI mode", c.wrong_mode);
  const char* kind = pin ? "enable pin" : "usual";
  d.enable();
  if (pin) check(c.driving(), "enabled by enable()", kind, "level %d on the pin: %s", c.level, c.driving() ? "drives the motor" : c.sleeps ? "asleep" : "outputs cut");
  delay(2);
  const uint32_t got = c.reg[address] >> low & ((1u << bits) - 1);
  check(got == want, "PWM mode after init() and enable()", kind, "%u in the chip, %u expected (%ld frames refused)", got, want, c.refused);
  d.disable();
  if (pin) check(!c.driving(), "stopped by disable()", kind, "level %d on the pin", c.level);
  d.enable();
}
// the rest is tried even if the above failed: whatever the SPI mode, and the chip awake
static void rescue(GateChip& c) { c.any_mode = true; c.awake = true; c.sleeps = false; c.reset(); }

template <class D> static void drv8316(D& d, D& with_pin, D& limited, uint32_t mode) {
  static Drv8316Chip c;
  startUp(c, d, false, 4, 1, 2, mode);
  startUp(c, with_pin, true, 4, 1, 2, mode);
  sim_spi_device = &c; c.reset(); limited.init();
  check((c.reg[4] >> 1 & 3) == (mode | 1), "PWM mode, currentLimit = true", "usual", "%u in the chip, %u expected (with the current limit)", c.reg[4] >> 1 & 3, mode | 1);
  rescue(c);
  FIELD("PWM mode", DRV8316_PWMMode, PWMMode, 4, 1, 2); FIELD("slew rate", DRV8316_Slew, Slew, 4, 3, 2); FIELD("output of the SPI", DRV8316_SDOMode, SDOMode, 4, 5, 1);
  SWITCH("temperature warning", OvertemperatureReporting, 5, 0); SWITCH_OFF("SPI fault", SPIFaultReporting, 5, 1); SWITCH("overvoltage", OvervoltageProtection, 5, 2);
  FIELD("overvoltage level", DRV8316_OVP, OvervoltageLevel, 5, 3, 1); FIELD("frequency at 100 %", DRV8316_PWM100DUTY, PWM100Frequency, 5, 4, 1);
  FIELD("overcurrent mode", DRV8316_OCPMode, OCPMode, 6, 0, 2); FIELD("overcurrent level", DRV8316_OCPLevel, OCPLevel, 6, 2, 1);
  FIELD("overcurrent retry", DRV8316_OCPRetry, OCPRetryTime, 6, 3, 1); FIELD("overcurrent delay", DRV8316_OCPDeglitch, OCPDeglitchTime, 6, 4, 2);
  SWITCH("overcurrent cleared each period", OCPClearInPWMCycleChange, 6, 6); SWITCH("outputs off", DriverOffEnabled, 6, 7);
  FIELD("current sense gain", DRV8316_CSAGain, CurrentSenseGain, 7, 0, 2); SWITCH("synchronous rectification", ActiveSynchronousRectificationEnabled, 7, 2);
  SWITCH("asynchronous rectification", ActiveAsynchronousRectificationEnabled, 7, 3); FIELD("recirculation", DRV8316_Recirculation, RecirculationMode, 7, 6, 1);
  SWITCH_OFF("buck", BuckEnabled, 8, 0); FIELD("buck voltage", DRV8316_BuckVoltage, BuckVoltage, 8, 1, 2); FIELD("buck current", DRV8316_BuckCurrentLimit, BuckCurrentLimit, 8, 3, 1);
  SWITCH_OFF("buck sequencing", BuckPowerSequencingEnabled, 8, 4); FIELD("delay target", DRV8316_DelayTarget, DelayTarget, 12, 0, 4); SWITCH("delay compensation", DelayCompensationEnabled, 12, 4);
  d.setRegistersLocked(true);
  const uint32_t before = c.reg[4]; d.setSlew(before >> 3 & 1 ? Slew_25Vus : Slew_200Vus);
  check(c.reg[3] == 6 && d.isRegistersLocked() && c.reg[4] == before, "lock", "settings", "lock %u", c.reg[3]);
  d.setRegistersLocked(false); d.setSlew(Slew_150Vus);
  check(c.reg[3] == 3 && !d.isRegistersLocked() && (c.reg[4] >> 3 & 3) == 2, "unlock", "settings", "lock %u", c.reg[3]);
  bool ok = true;
  for (int r = 0; r < 3; r++) for (int b = 0; b < 8 - (r != 1); b++) {
    c.reg[0] = c.reg[1] = c.reg[2] = 0; c.reg[r] = 1 << b;
    DRV8316Status s = d.getStatus();
    const int flag[3][8] = {{s.isFault(), s.isOverTemperature(), s.isOverVoltage(), s.isPowerOnReset(), s.isOverCurrent(), s.isSPIError(), s.isBuckError()},
                            {s.isOverCurrent_Al(), s.isOverCurrent_Ah(), s.isOverCurrent_Bl(), s.isOverCurrent_Bh(), s.isOverCurrent_Cl(), s.isOverCurrent_Ch(), s.isOverTemperatureShutdown(), s.isOverTemperatureWarning()},
                            {s.isSPIAddressError(), s.isSPIClockFramingError(), s.isSPIParityError(), s.isChargePumpUnderVoltage(), s.isBuckUnderVoltage(), s.isBuckOverCurrent(), s.isOneTimeProgrammingError()}};
    for (int i = 0; i < 3; i++) for (int j = 0; j < 8; j++) ok = ok && flag[i][j] == (i == r && j == b);
  }
  check(ok, "flags", "settings", "the 22 flags one by one");
  c.reg[0] = 1; d.clearFault();
  check(c.reg[0] == 0, "clearFault()", "settings", "fault %u", c.reg[0]);
}

template <class D> static void drv832x(D& d, D& with_pin, uint32_t mode) {
  static Drv832xChip c;
  startUp(c, d, false, 2, 5, 2, mode);
  startUp(c, with_pin, true, 2, 5, 2, mode);
  rescue(c);
  SWITCH("brake", Brake, 2, 1); SWITCH("coast", Coast, 2, 2); SWITCH("direction of the 1PWM mode", OnePWMInvertDirection, 2, 3); SWITCH("rectification of the 1PWM mode", OnePWMAsynchronousRectification, 2, 4);
  FIELD("PWM mode", DRV832x_PWMMode, PWMMode, 2, 5, 2); SWITCH("temperature warning", OvertemperatureReporting, 2, 7); SWITCH("gate fault off", DisableGateDriveFault, 2, 8);
  SWITCH("charge pump fault off", DisableChargePumpUndervoltage, 2, 9);
  FIELD("high side charge current", DRV832x_IDRIVEP, HighSideChargeCurrent, 3, 4, 4); FIELD("high side discharge current", DRV832x_IDRIVEN, HighSideDischargeCurrent, 3, 0, 4);
  FIELD("low side charge current", DRV832x_IDRIVEP, LowSideChargeCurrent, 4, 4, 4); FIELD("low side discharge current", DRV832x_IDRIVEN, LowSideDischargeCurrent, 4, 0, 4);
  FIELD("drive time", DRV832x_TDRIVE, DriveTime, 4, 8, 2); SWITCH("fault cleared each period", CycleByCycle, 4, 10);
  FIELD("overcurrent level", DRV832x_VDS_LVL, VDSLevel, 5, 0, 4); FIELD("overcurrent delay", DRV832x_OCPDeglitch, OCPDeglitchTime, 5, 4, 2); FIELD("overcurrent mode", DRV832x_OCPMode, OCPMode, 5, 6, 2);
  FIELD("dead time", DRV832x_DEADTIME, DeadTime, 5, 8, 2); SWITCH("retry time", RetryTime, 5, 10);
  FIELD("shunt overcurrent level", DRV832x_CS_VSEN_LVL, CurrentSenseOvercurrentSensitivity, 6, 0, 2); SWITCH("calibration C", CurrentSenseCalibrateC, 6, 2); SWITCH("calibration B", CurrentSenseCalibrateB, 6, 3);
  SWITCH("calibration A", CurrentSenseCalibrateA, 6, 4); SWITCH("shunt overcurrent off", CurrentSenseOvercurrentDisable, 6, 5); FIELD("current sense gain", DRV832x_CSAGain, CurrentSenseGain, 6, 6, 2);
  SWITCH("overcurrent across the shunt", CurrentSenseOvercurrentResistor, 6, 8); SWITCH("two way current sense", CurrentSenseBidirectionnal, 6, 9); SWITCH("current sense across the FET", CurrentSenseFET, 6, 10);
  c.reg[6] = 0x283; d.calibrate_current_sense();
  check(c.reg[6] == 0x283, "calibrate_current_sense()", "settings", "register %x afterwards, 283 before", c.reg[6]);
  d.setRegistersLocked(true); const bool locked = c.reg[3] >> 8 == 6 && d.isRegistersLocked(); d.setRegistersLocked(false);
  check(locked && c.reg[3] >> 8 == 3 && !d.isRegistersLocked(), "lock and unlock", "settings", "lock %u", c.reg[3] >> 8);
  c.reg[0] = 0x400 | 0x200; c.reg[1] = 0x80;
  DRV832xStatus s = d.getStatus();
  check(s.fault_reg.FAULT && s.fault_reg.VDS_OCP && !s.fault_reg.UVLO && s.vgs_reg.OTW && !s.vgs_reg.CPUV, "flags", "settings", "fault %d, overcurrent %d, temperature warning %d", s.fault_reg.FAULT, s.fault_reg.VDS_OCP, s.vgs_reg.OTW);
  d.clearFault();
  check(c.reg[0] == 0, "clearFault()", "settings", "fault %x", c.reg[0]);
}

template <class D> static void drv8376(D& d, D& with_pin, uint32_t mode) {
  static Drv8376Chip c;
  startUp(c, d, false, 0x20, 1, 1, mode);
  startUp(c, with_pin, true, 0x20, 1, 1, mode);
  rescue(c);
#define WORD(what, type, name, address, set_fields, want) { type r; r.reg = 0; set_fields; d.write##name(r); check(c.reg[address] == (want) && d.read##name().reg == (want), what, "settings", "register %x, %x expected", c.reg[address], want); }
  d.setRegistersLocked(true);
  check(c.reg[0x3F] == 0x80, "lock", "settings", "register %x, 80 expected", c.reg[0x3F]);
  d.setRegistersLocked(false);
  check(c.reg[0x3F] == 0, "unlock", "settings", "register %x, 0 expected", c.reg[0x3F]);
  WORD("faults", DRV8376_FaultMode_Reg, FaultMode, 0x10, (r.OTW_MODE = 1, r.OCP_MODE = 2, r.SPIFLT_MODE = 1, r.OVP_MODE = 1, r.ILIMFLT_MODE = 1), 0x22A1u);
  WORD("limits of the faults", DRV8376_DriverFaultCtrl_Reg, DriverFaultCtrl, 0x13, (r.OCP_LVL = 1, r.OCP_TRETRY = 1, r.OCP_DEG = 2, r.OVP_SEL = 1), 0x125u);
  WORD("PWM", DRV8376_PWMCtrl1_Reg, PWMCtrl1, 0x20, (r.PWM_MODE = 2, r.EN_ASR = 1, r.EN_AAR = 1, r.ILIM_MODE = 1, r.PWM_100_FREQ_SEL = 2), 0xAEu);
  WORD("slew rate", DRV8376_PreDriverCtrl_Reg, PreDriverCtrl, 0x22, (r.SLEW_RATE = 2, r.AD_COMP_TH_HS = 1, r.ADMAG_TMARGIN = 5, r.ILIM_BLANK_SEL = 3), 0x35Au);
  WORD("current sense gain", DRV8376_CSAControl_Reg, CSAControl, 0x23, (r.CSA_GAIN = 3), 3u);
  c.reg[0] = 1 | 1 << 5 | 1 << 9; c.reg[6] = 1 << 5; c.reg[4] = 2; c.reg[5] = 1 << 6; c.reg[7] = 4; c.reg[2] = 1 << 12;
  check(d.readStatus().FAULT && d.readStatus().OCP && d.readStatus().DNRDY_STS && !d.readStatus().OVP && d.readDriverStatus().OCPB_HS && !d.readDriverStatus().OCPB_LS && d.readTempStatus().OTW &&
        d.readSupplyStatus().VM_OV && d.readIntfStatus().SPI_PARITY && d.readRawStatus().DRVOFF_RSTS, "flags", "settings", "one or more flags of each register");
  d.clearFault();
  check(c.reg[0] == 0, "clearFault()", "settings", "fault %x", c.reg[0]);
}

template <class D> static void tmc6200(D& d, D& with_pin, uint32_t mode) {
  static Tmc6200Chip c;
  startUp(c, d, false, 0, 1, 1, mode);
  c.sleeps = false;
  sim_spi_device = &c; c.reset(); c.level = 0;
  with_pin.voltage_power_supply = 12; with_pin.init(); with_pin.enable();
  check(c.Tmc6200Chip::driving(), "enabled by enable()", "enable pin", "level %d on the pin", c.level);
  check((c.reg[0] >> 1 & 1) == mode, "PWM mode after init() and enable()", "enable pin", "%u in the chip, %u expected", c.reg[0] >> 1 & 1, mode);
  with_pin.disable();
  check(!c.Tmc6200Chip::driving(), "stopped by disable()", "enable pin", "level %d on the pin", c.level);
  rescue(c);
  SET_OFF("driver on", d.setDriverState(v), 0, 0); SET_ONLY("PWM mode", d.setPWMMode((TMC6200_PWMMode)v), 0, 1, 1); SET_ONLY("fault output", d.setFaultDirect((TMC6200_FaultDirect)v), 0, 2, 1);
  SET_ONLY("current sense gain", d.setCurrentSenseGain((TMC6200_AmplificationGain)v), 0, 4, 2); SET_OFF("current sense on", d.setCurrentSenseAmplifierState(v), 0, 6);
  SET_ONLY("dead time", d.setBBMCycles(v), 10, 0, 5); SET_ONLY("temperature level", d.setOverTemperatureThreshold((TMC6200_OTSelect)v), 10, 16, 2); SET_ONLY("driver strength", d.setDriverStrength((TMC6200_DRVStrength)v), 10, 18, 2);
  SET_ONLY("short to supply level", d.setShortToSupplySensitivityLevel(v), 9, 0, 4); SET_ONLY("short to ground level", d.setShortToGroundSensitivityLevel(v), 9, 8, 4);
  SET_ONLY("short filter", d.shortFilter((TMC6200_ShortFilter)v), 9, 16, 2); SET_ONLY("short delay", d.setShortDelay((TMC6200_ShortDelay)v), 9, 20, 1);
  SET_ONLY("short retries", d.setShortRetries(v), 9, 24, 2); SET_ONLY("short, all bridges off", d.setParallelProtect((TMC6200_ParallelProtect)v), 9, 28, 1);
  SET_OFF("short to ground detection", d.setShortToGroundDetectionState(v), 9, 29); SET_OFF("short to supply detection", d.setShortToSupplyDetectionState(v), 9, 30);
  bool ok = true;
  for (int b = 0; b < 15; b++) if (b != 7 && b != 11) {
    c.reg[1] = 1u << b;
    const TMC6200GStatus s = d.getStatus();
    const int flag[15] = {s.isReset(), s.isOverTemperaturePreWarning(), s.isOverTemperature(), s.isChargePumpUnderVoltage(), s.hasUShorted(), s.isUShortedToGround(), s.isUShortedToSupply(), 0,
                          s.hasVShorted(), s.isVShortedToGround(), s.isVShortedToSupply(), 0, s.hasWShorted(), s.isWShortedToGround(), s.isWShortedToSupply()};
    for (int j = 0; j < 15; j++) ok = ok && flag[j] == (j == b);
    d.setStatus(s.status);
    ok = ok && c.reg[1] == 0;
  }
  check(ok, "flags", "settings", "the 13 flags one by one, each one cleared");
  c.reg[4] = 0x10000000 | 1 << 6 | 1 << 11;
  check(d.getInputs().VERSION == TMC6200_VERSION && d.getInputs().DRV_EN && d.getInputs().OT150C && !d.getInputs().OTPW, "inputs", "settings", "version %x", d.getInputs().VERSION);
}

static int faults;
static void nano() {
  static SimpleFOCNanoDriver d;
  d.voltage_power_supply = 12;
  sim_pin(PIN_nFAULT, 1);
  const int ok = d.init();
  check(ok == 1, "init()", "usual", "returns %d", ok);
  d.enable();
  check(digitalRead(PIN_nSLEEP) && digitalRead(PIN_nRST) && digitalRead(PIN_ENU) && digitalRead(PIN_ENV) && digitalRead(PIN_ENW) && !d.isSleeping(), "enabled by enable()", "usual",
        "sleep %d, reset %d, enable %d %d %d", digitalRead(PIN_nSLEEP), digitalRead(PIN_nRST), digitalRead(PIN_ENU), digitalRead(PIN_ENV), digitalRead(PIN_ENW));
  d.sleep(); const bool asleep = d.isSleeping() && !digitalRead(PIN_nSLEEP); d.wake();
  check(asleep && !d.isSleeping(), "sleep() and wake()", "usual", "asleep %d, then %d", asleep, d.isSleeping());
  d.attachFaultInterrupt([] { faults++; });
  check(!d.isFault(), "isFault()", "usual", "%d without a fault", d.isFault());
  sim_pin(PIN_nFAULT, 0);
  check(d.isFault() && faults == 1, "isFault()", "fault", "%d with a fault, interrupt called %d times", d.isFault(), faults);
  const long at = micros(); d.clearFault();
  check(digitalRead(PIN_nRST) && digitalRead(PIN_ENU) && micros() - at >= 20, "clearFault()", "fault", "reset %d, enable %d afterwards, %ld us", digitalRead(PIN_nRST), digitalRead(PIN_ENU), micros() - at);
  sim_magnet(0.4, 0);   // the analog reading of the sensor pin, taken here for the bus: 40 % of the range
  const float full = (float)sim_cfg("cs_vref", 5); const int counts = 1 << (int)sim_cfg("cs_bits", 12);
  const float v = d.getBusVoltage(full, counts), raw = analogRead(PIN_VBUS) * full / counts * 10;
  check(raw > 1 && fabs(v - raw) < 0.02 * raw, "getBusVoltage()", "usual", "%.2f V, %.2f V on the divider by 10", v, raw);
}

void setup() {
  Serial.begin(115200);
  const int use = (int)sim_cfg("use", 0);                // order of GATE_DRIVERS in suite/targeted.py
  const bool six = sim_cfg("six", 0) > 0;
  static const char* name[] = {"DRV8316", "DRV832x", "DRV8376", "TMC6200", "SimpleFOCNano"};
  char full[40];
  snprintf(full, sizeof full, use == 4 ? "%s" : "%s, %s", name[use], six ? "6PWM" : "3PWM");
  g_name = full;
#define THREE 9, 6, 5
#define SIX 5, 7, 6, 11, 9, 12
  if (use == 0) {
    if (six) { static DRV8316Driver6PWM a(SIX, CS), b(SIX, CS, false, EN), l(SIX, CS, true); drv8316(a, b, l, 0); }
    else { static DRV8316Driver3PWM a(THREE, CS), b(THREE, CS, false, EN), l(THREE, CS, true); drv8316(a, b, l, 2); }
  } else if (use == 1) {
    if (six) { static DRV832xDriver6PWM a(SIX, CS), b(SIX, CS, EN); drv832x(a, b, 0); }
    else { static DRV832xDriver3PWM a(THREE, CS), b(THREE, CS, EN); drv832x(a, b, 1); }
  } else if (use == 2) {
    if (six) { static DRV8376Driver6PWM a(SIX, CS), b(SIX, CS, EN); drv8376(a, b, 0); }
    else { static DRV8376Driver3PWM a(THREE, CS), b(THREE, CS, EN); drv8376(a, b, 1); }
  } else if (use == 3) {
    if (six) { static TMC6200Driver6PWM a(SIX, CS), b(SIX, CS, EN); tmc6200(a, b, 0); }
    else { static TMC6200Driver3PWM a(THREE, CS), b(THREE, CS, EN); tmc6200(a, b, 1); }
  } else nano();
  Serial.println("DONE");
  sim_end();
}
void loop() {}
