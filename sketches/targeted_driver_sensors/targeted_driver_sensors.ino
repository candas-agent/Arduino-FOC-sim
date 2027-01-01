// The angle sensors of Arduino-FOC-drivers (suite/targeted.py, docs/targeted.md): every chip with a driver for any board, each one against
// the chip of its datasheet (chips.h), and the sensors made of another one (hysteresis, halls of any spacing). No motor turns. One sensor
// (sim_cfg "use") per run; output as in sketches/targeted_math: CHECK <ok|FAIL> <sensor>: <what> [<situation>] | <detail>
#include <SimpleFOC.h>
#include <SimpleFOCDrivers.h>
#include <stdarg.h>
#include "chips.h"
#include "encoders/a1334/MagneticSensorA1334.h"
#include "encoders/aeat8800q24/MagneticSensorAEAT8800Q24.h"
#include "encoders/as5047/MagneticSensorAS5047.h"
#include "encoders/as5047u/MagneticSensorAS5047U.h"
#include "encoders/as5048a/MagneticSensorAS5048A.h"
#include "encoders/as5048a/PreciseMagneticSensorAS5048A.h"
#include "encoders/as5145/MagneticSensorAS5145.h"
#include "encoders/as5600/MagneticSensorAS5600.h"
#include "encoders/kth78xx/MagneticSensorKTH7812.h"
// the headers of these three declare the same names: only one of them fits in a program without these lines
#define FieldStrength FieldStrength330
#define FS_NORMAL FS_NORMAL330
#define FS_LOW FS_LOW330
#define FS_HIGH FS_HIGH330
#define FS_ERR FS_ERR330
#include "encoders/ma330/MagneticSensorMA330.h"
#undef FieldStrength
#undef FS_NORMAL
#undef FS_LOW
#undef FS_HIGH
#undef FS_ERR
#define FieldStrength FieldStrength735
#define FS_NORMAL FS_NORMAL735
#define FS_LOW FS_LOW735
#define FS_HIGH FS_HIGH735
#define FS_ERR FS_ERR735
#include "encoders/ma735/MagneticSensorMA735.h"
#include "encoders/ma735/MagneticSensorMA735SSI.h"
#undef FieldStrength
#undef FS_NORMAL
#undef FS_LOW
#undef FS_HIGH
#undef FS_ERR
#include "encoders/ma730/MagneticSensorMA730.h"
#include "encoders/ma730/MagneticSensorMA730SSI.h"
#include "encoders/mt6701/MagneticSensorMT6701SSI.h"
#include "encoders/mt6816/MagneticSensorMT6816.h"
#include "encoders/mt6826s/MagneticSensorMT6826S.h"
#include "encoders/mt6835/MagneticSensorMT6835.h"
#include "encoders/sc60228/MagneticSensorSC60228.h"
#include "encoders/hysteresis/HysteresisSensor.h"
#include "encoders/hall_any/HallSensorAny.h"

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
static double near1(double turns) { return turns - floor(turns + 0.5); }  // the same angle between -0.5 and 0.5 turn

struct Tolerance { double angle, late, speed; };  // [turns], age of the angle [ms] (fast mode: one reading), part of the speed

// what any Sensor must do: angle, turns both ways, speed. A reading every ms, as a slow loop
static void motion(Sensor& s, Tolerance tol) {
  // at rest, over the turn: position and angle in the turn
  double worst = 0, where = 0;
  bool range = true;
  for (int k = 0; k < 64; k++) {
    sim_magnet((k + 0.37) / 64, 0);
    for (int i = 0; i <= tol.late; i++) { delay(1); s.update(); }
    const double e = near1(s.getMechanicalAngle() / 2 / M_PI - sim_magnet_turns());
    if (fabs(e) > fabs(worst)) { worst = e; where = sim_magnet_turns(); }
    range = range && s.getMechanicalAngle() >= 0 && s.getMechanicalAngle() < 2 * M_PI + 1e-4;
  }
  check(fabs(worst) <= tol.angle, "angle", "usual", "largest difference %.5f turn, at %.3f turn", worst, where);
  check(range, "getMechanicalAngle() within one turn", "usual", "now %.3f rad at %.3f turn", s.getMechanicalAngle(), sim_magnet_turns());
  // turning, from the same place
  const struct { double speed, turns; const char* kind; } run[] = {{3, 6, "several turns"}, {-3, 12, "negative turns"}, {50, 40, "high speed"}, {0.02, 0.1, "slow"}};
  sim_magnet(0.3, 0);
  for (int i = 0; i <= tol.late; i++) { delay(1); s.update(); }
  const double start = s.getAngle() / 2 / M_PI - 0.3;
  for (auto& r : run) {
    sim_magnet(sim_magnet_turns(), r.speed);
    for (int i = 0; i < 3; i++) { delay(1); s.update(); s.getVelocity(); }
    double e_angle = 0, sum = 0;
    long n = 0;
    for (double left = r.turns; left > 0; left -= 1e-3 * fabs(r.speed)) {
      delay(1);
      s.update();
      const double late = tol.late * 1.0e-3 * fabs(r.speed);
      const double e = fabs(s.getAngle() / 2 / M_PI - start - sim_magnet_turns()) - late;
      if (e > e_angle) e_angle = e;
      sum += s.getVelocity() / 2 / M_PI;
      n++;
    }
    check(e_angle <= tol.angle + 2e-5, "position", r.kind, "%.1f turns at %g turns/s: largest difference %.4f turns", r.turns, r.speed, e_angle);
    check(fabs(sum / n - r.speed) <= tol.speed * fabs(r.speed) + 2e-3, "speed", r.kind, "mean %.4f turns/s, true %g", sum / n, r.speed);
  }
  sim_magnet(sim_magnet_turns(), 0);
}
// one reading goes wrong while the motor stands at each place: no jump of the position, no turn lost
template <class F> static void bad_reading(Sensor& s, const char* what, int readings, F spoil) {
  double jump = 0, after = 0, where = 0;
  for (int k = 0; k < 16; k++) {
    sim_magnet((k + 0.5) / 16, 0);
    for (int i = 0; i < 3; i++) { delay(1); s.update(); }
    const double before = s.getAngle();
    spoil(true);
    for (int i = 0; i < readings; i++) { delay(1); s.update(); }
    if (fabs(s.getAngle() - before) > jump) { jump = fabs(s.getAngle() - before); where = sim_magnet_turns(); }
    spoil(false);
    for (int i = 0; i < 3; i++) { delay(1); s.update(); }
    after = fmax(after, fabs(s.getAngle() - before));
  }
  check(jump < 0.02, what, "lost reading", "the position jumps by %.3f rad for that time (magnet at %.3f turn)", jump, where);
  char name[100];
  snprintf(name, sizeof name, "%s, afterwards", what);
  check(after < 0.02, name, "lost reading", "%.3f rad away from before", after);
}
#define SETTING(ok, what, ...) check(ok, what, "settings", __VA_ARGS__)

// a driver that leaves SPI.begin() to the sketch must say so: the others call it, as the sensors of the library
template <class S> static void begin(S& s, SpiChip& chip) {
  sim_spi_device = &chip;
  sim_magnet(0.9, 0);   // a start near the end of the turn
  s.init();
  check(SPI.begun, "init() starts the SPI bus", "usual", SPI.begun ? "SPI.begin() called" : "SPI.begin() is not called, nor asked for in the README");
  SPI.begin();
  if (chip.cs >= 0) check(sim_pin_mode(CS) == OUTPUT, "init() prepares the chip select pin", "usual", "pinMode %d (OUTPUT is %d)", sim_pin_mode(CS), OUTPUT);
  s.update();
  const double a = s.getAngle() / 2 / M_PI;
  check(a > 0.89 && a < 0.91, "position after init()", "usual", "%.3f turn, magnet at 0.9", a);
}
static void same_mode(SpiChip& chip) { check(chip.wrong_mode == 0, "edge of the clock", "usual", "%ld bytes sent with the wrong SPI mode", chip.wrong_mode); }

static void a1334() {
  static A1334Chip chip; static MagneticSensorA1334 s(CS);
  begin(s, chip); motion(s, {1.01 / 4096, 0, 0.02}); same_mode(chip);
}
static void aeat() {
  static AeatChip chip; static MagneticSensorAEAT8800Q24 s(CS);
  begin(s, chip); motion(s, {1.01 / 65536, 0, 0.02}); 
  s.setZero(0x1234);
  SETTING(chip.reg[3] == 0x12 && chip.reg[2] == 0x34 && s.getZero() == 0x1234, "zero", "registers %02x%02x, read back %04x, 1234 sent", chip.reg[3], chip.reg[2], s.getZero());
  AEAT8800Q24_CONF2_t c; c.reg = 0; c.dir = 1; c.cpr2 = 5; s.setConf2(c);
  SETTING(chip.reg[6] == 0x51 && s.getConf2().reg == 0x51, "configuration 2", "register %02x, read back %02x, 51 sent", chip.reg[6], s.getConf2().reg);
  s.update(); s.readRawAngle();
  check(s.getLastStatus().ready && !s.getLastStatus().mhi, "state", "usual", "ready %d, field too strong %d", s.getLastStatus().ready, s.getLastStatus().mhi);
  same_mode(chip);
}
template <class S> static void as5047(bool fast) {
  static Ams chip(0x3FFF, 0x3FFE); static S s(CS, fast);
  begin(s, chip); motion(s, {1.01 / 16384, fast ? 1 : 0, 0.02}); same_mode(chip);
  check(chip.rejected == 0, "commands accepted by the chip", "usual", "%ld refused (parity, length)", chip.rejected);
  if (fast) return;
  const uint16_t z = s.setZero(0x2A95);
  SETTING(chip.reg[0x16] == 0x2A95 >> 6 && (chip.reg[0x17] & 0x3F) == (0x2A95 & 0x3F) && z == 0x2A95, "zero", "registers %02x and %02x, read back %04x, 2a95 sent", chip.reg[0x16], chip.reg[0x17], z);
  s.enablePWM(true);
  SETTING(chip.reg[0x18] & 0x80, "PWM output", "SETTINGS1 %02x, bit 7 expected", chip.reg[0x18]);
  s.setABIResolution(AS5047_ABI_200);
  SETTING((chip.reg[0x19] >> 5) == 6 && !(chip.reg[0x18] & 0x28), "pulses per turn, 200", "SETTINGS1 %02x, SETTINGS2 %02x", chip.reg[0x18], chip.reg[0x19]);
  s.setABIResolution(AS5047_ABI_2048);
  SETTING((chip.reg[0x19] >> 5) == 1 && (chip.reg[0x18] & 0x20), "pulses per turn, 2048", "SETTINGS1 %02x, SETTINGS2 %02x", chip.reg[0x18], chip.reg[0x19]);
  s.useCorrectedAngle(false);
  SETTING(chip.reg[0x18] & 0x40, "angle without correction", "SETTINGS1 %02x, bit 6 expected", chip.reg[0x18]);
  chip.reg[0x3FFC] = 0x0840;
  SETTING(s.readDiagnostics().agc == 0x40 && s.readDiagnostics().magl && !s.readDiagnostics().magh, "diagnostics", "AGC %02x, field too low %d", s.readDiagnostics().agc, s.readDiagnostics().magl);
  chip.refuse(4); s.clearErrorFlag(); chip.refuse(4);
  const AS5047Error e = s.clearErrorFlag();
  SETTING(e.parityError && !e.framingError && !e.commandInvalid, "error register", "parity %d, frame %d, command %d", e.parityError, e.framingError, e.commandInvalid);
}
static void as5047u() {
  static Ams chip(0x3FFF, 0x3FFE, true); static MagneticSensorAS5047U s(CS);
  begin(s, chip); motion(s, {1.01 / 16384, 0, 0.02}); same_mode(chip);
  check(chip.rejected == 0, "commands accepted by the chip", "usual", "%ld refused (length)", chip.rejected);
  const uint16_t z = s.setZero(0x2A95);
  SETTING(chip.reg[0x16] == 0x2A95 >> 6 && (chip.reg[0x17] & 0x3F) == (0x2A95 & 0x3F) && z == 0x2A95, "zero", "registers %02x and %02x, read back %04x, 2a95 sent; %ld frames refused (CRC)", chip.reg[0x16], chip.reg[0x17], z, chip.rejected);
  chip.reg[0x15] = 0; s.enableABI(false);
  SETTING(chip.reg[0x15] == 2, "ABI output off", "DISABLE %04x, bit 1 expected", chip.reg[0x15]);
  chip.reg[0x15] = 0; s.enableUVW(false);
  SETTING(chip.reg[0x15] == 1, "UVW output off", "DISABLE %04x, bit 0 expected", chip.reg[0x15]);
  AS5047UDisableSettings off; off.reg = 0; off.abi_off = 1;
  SETTING(off.reg == 2, "abi_off in AS5047UDisableSettings", "gives %04x, 0002 in the datasheet", off.reg);
  // read only: independent of the CRC
  chip.reg[0x3FF5] = 1 << 5 | 1 << 1;  // MagHalf, all loops finished
  const AS5047UDiagnostics d = s.readDiagnostics();
  SETTING(d.maghalf_flag && d.loops_finished && !d.cordic_ovf && !d.off_finished && !d.comp_h, "diagnostics", "field too low by half %d, loops finished %d, calculation overflow %d", d.maghalf_flag, d.loops_finished, d.cordic_ovf);
  chip.reg[1] = 1 << 6;                // CRC error
  const AS5047UError e = s.clearErrorFlag();
  SETTING(e.reg == 1 << 6 && e.crc_error && !e.cordic_ovf, "error register", "register %04x, CRC error %d (bit 6)", e.reg, e.crc_error);
}
static void as5048a(bool precise) {
  static Ams chip(0x3FFF, -1);
  if (precise) {
    static PreciseMagneticSensorAS5048A s(CS);
    begin(s, chip); motion(s, {1.01 / 16384, 0, 0.02});
  } else {
    static MagneticSensorAS5048A s(CS);
    begin(s, chip); motion(s, {1.01 / 16384, 0, 0.02});
    chip.reg[0x3FFE] = 0x0777; chip.reg[0x3FFD] = 0x0440;
    SETTING(s.readMagnitude() == 0x0777, "field", "%04x, 0777 in the chip", s.readMagnitude());
    SETTING(s.readDiagnostics().agc == 0x40 && s.readDiagnostics().compLow, "diagnostics", "AGC %02x, field too low %d", s.readDiagnostics().agc, s.readDiagnostics().compLow);
  }
  same_mode(chip);
  check(chip.rejected == 0, "commands accepted by the chip", "usual", "%ld refused (parity, length)", chip.rejected);
}
static void as5145() {
  static SsiChip chip(-1, 2, 12, 1); static MagneticSensorAS5145 s;
  sim_spi_device = &chip; SPI.begin(); sim_magnet(0.9, 0);   // as in its README
  s.init(); s.update();
  check(fabs(s.getAngle() / 2 / M_PI - 0.9) < 0.01, "position after init()", "usual", "%.3f turn, magnet at 0.9", s.getAngle() / 2 / M_PI);
  motion(s, {1.01 / 4096, 0, 0.02}); same_mode(chip);
}
static void as5600() {
  static As5600Chip chip; static MagneticSensorAS5600 s;
  sim_i2c_device = &chip; sim_magnet(0.9, 0); s.init(); s.update();
  check(fabs(s.getAngle() / 2 / M_PI - 0.9) < 0.01, "position after init()", "usual", "%.3f turn, magnet at 0.9", s.getAngle() / 2 / M_PI);
  motion(s, {1.01 / 4096, 0.4, 0.02});   // the bytes of the bus take 0.3 ms
  bad_reading(s, "no answer", 1, [](bool on) { chip.absent = on; });
  s.setZPos(0xABC);
  SETTING(chip.reg[1] == 0x0A && chip.reg[2] == 0xBC && s.readZPos() == 0xABC, "zero", "registers %02x%02x, read back %03x, abc sent", chip.reg[1], chip.reg[2], s.readZPos());
  AS5600Conf c; c.reg = 0; c.hyst = 2; c.sf = 3; c.wd = 1; s.setConf(c);
  SETTING(chip.reg[7] == 0x23 && chip.reg[8] == 0x08 && s.readConf().reg == 0x2308, "configuration", "registers %02x%02x, 2308 expected", chip.reg[7], chip.reg[8]);
  chip.reg[0x0B] = 0x20;
  SETTING(s.readStatus().md && !s.readStatus().ml && !s.readStatus().mh, "state", "magnet found %d, too weak %d, too strong %d", s.readStatus().md, s.readStatus().ml, s.readStatus().mh);
  s.closeTransactions = false; s.init();   // the mode without the address of the register before each reading
  sim_magnet(0.5, 0); s.update(); s.readConf(); sim_magnet(0.6, 0); s.update();
  check(fabs(near1(s.getMechanicalAngle() / 2 / M_PI - 0.6)) < 0.001, "angle, closeTransactions = false", "usual", "%.4f turn, 0.6 expected, after another register was read", s.getMechanicalAngle() / 2 / M_PI);
}
static void kth7812() {
  static MagAlpha chip(16, true); static MagneticSensorKTH7812 s(CS);
  begin(s, chip); motion(s, {1.01 / 65536, 0, 0.02}); same_mode(chip);
  chip.reg[0] = 0x34; chip.reg[1] = 0x12;
  const uint16_t z = s.getZero();
  SETTING(z == 0x1234, "zero, read", "%04x, 1234 in the chip", z);
  SETTING(chip.reg[0] == 0x34 && chip.reg[1] == 0x12, "reading a register changes nothing", "zero %02x%02x after getZero(), 1234 before", chip.reg[1], chip.reg[0]);
  chip.reg[0] = chip.reg[1] = 0; s.setZero(0x4321);
  SETTING(chip.reg[0] == 0x21 && chip.reg[1] == 0x43, "zero, written", "registers %02x%02x, 4321 sent", chip.reg[1], chip.reg[0]);
  chip.reg[9] = 0; s.setDirection(true);
  SETTING(chip.reg[9] == 0x80, "direction", "register %02x, 80 expected", chip.reg[9]);
}
template <class S> static void magalpha(MagAlpha& chip, S& s) {
  begin(s, chip); motion(s, {1.01 / (1L << chip.bits), 0, 0.02}); same_mode(chip);
  s.setZero(0x1234);
  SETTING(chip.reg[1] == 0x12 && chip.reg[0] == 0x34 && s.getZero() == 0x1234, "zero", "registers %02x%02x, read back %04x, 1234 sent", chip.reg[1], chip.reg[0], s.getZero());
  s.setPulsesPerTurn(1000);
  const int ppt = (chip.reg[5] << 2 | chip.reg[4] >> 6) + 1;
  SETTING(ppt == 1000 && s.getPulsesPerTurn() == 1000, "pulses per turn", "%d in the chip, read back %d, 1000 sent", ppt, s.getPulsesPerTurn());
  s.setIndexLength(5);
  SETTING((chip.reg[4] >> 2 & 15) == 5 && s.getIndexLength() == 5 && s.getPulsesPerTurn() == 1000, "length of the index", "%d in the chip, 5 sent", chip.reg[4] >> 2 & 15);
  s.setRotationDirection(1);
  SETTING(chip.reg[9] == 0x80 && s.getRotationDirection() == 1, "direction", "register %02x, 80 expected", chip.reg[9]);
  s.setFieldStrengthThresholds(5, 2);
  SETTING(s.getFieldStrengthHighThreshold() == 5 && s.getFieldStrengthLowThreshold() == 2 && chip.reg[6] == (2 << 5 | 5 << 2), "limits of the field", "register %02x", chip.reg[6]);
  chip.reg[0x1B] = 0x40;
  SETTING((int)s.getFieldStrength() == 1, "field", "%d, 1 (low) expected", (int)s.getFieldStrength());
  SETTING(chip.early == 0, "20 ms after each write", "%ld readings too early", chip.early);
  delay(1); s.update();
  check(fabs(near1(s.getMechanicalAngle() / 2 / M_PI - sim_magnet_turns())) < 0.001, "angle after the settings", "usual", "%.4f turn, %.4f expected", s.getMechanicalAngle() / 2 / M_PI, near1(sim_magnet_turns()));
}
static void ma330() {
  static MagAlpha chip(14); static MagneticSensorMA330 s(CS); magalpha(chip, s);
  s.setNumberPolePairs(6);
  SETTING(chip.reg[7] == 6 << 5 && s.getNumberPolePairs() == 6, "pole pairs", "register %02x, c0 expected", chip.reg[7]);
  s.setFilterWidth(136); SETTING(chip.reg[0xE] == 136 && s.getFilterWidth() == 136, "filter", "register %d, 136 sent", chip.reg[0xE]);
}
static void ma730() { static MagAlpha chip(14); static MagneticSensorMA730 s(CS); magalpha(chip, s); }
static void ma735() {
  static MagAlpha chip(13); static MagneticSensorMA735 s(CS); magalpha(chip, s);
  bool ok = true; double bad = 0;
  for (int k = 0; k <= 8; k++) { const float r = 9 + k * 0.5f; s.setResolution(r); if (chip.reg[0xE] != 51 + 17 * k || s.getResolution() != r || s.getUpdateTime() != 64 << k) ok = false, bad = r; }
  SETTING(ok, "resolution and update time", "9 to 13 bits%s%.1f", ok ? ", last " : ", wrong at ", ok ? 13 : bad);
}
template <class S> static void ssi(int cs, int mode, int bits, S& s) {
  static SsiChip chip(cs, mode, bits, 0);
  begin(s, chip); motion(s, {1.01 / (1L << bits), 0, 0.02}); same_mode(chip);
}
static void mt6816() {
  static Mt6816Chip chip; static MagneticSensorMT6816 s(CS);
  begin(s, chip); motion(s, {1.01 / 16384, 0, 0.02}); same_mode(chip);
  bad_reading(s, "wrong parity", 1, [](bool on) { chip.damaged = on; });
  bad_reading(s, "magnet too weak for an instant", 1, [](bool on) { chip.no_magnet = on; });
}
template <class S> static void mt68xx(Mt68xx& chip, S& s, int low_bits) {
  begin(s, chip); motion(s, {1.01 / (1L << chip.bits), 0, 0.02}); same_mode(chip);
  s.checkcrc = true;
  sim_magnet(0.7, 0); delay(1); s.update();
  const double before = sim_magnet_turns(), got = s.getMechanicalAngle() / 2 / M_PI;
  check(fabs(near1(got - before)) < 0.001 && !(s.getStatus() & 8), "angle, checkcrc = true", "usual", "%.4f turn, %.4f expected; CRC error %d, the CRC is right", got, before, s.getStatus() >> 3 & 1);
  bad_reading(s, "wrong CRC", 1, [&](bool on) { chip.damaged = on; });
  s.checkcrc = false;
  chip.reg[8] = 0;
  s.setABZResolution(2499);
  const int in_chip = chip.reg[7] << low_bits | chip.reg[8] >> (8 - low_bits);
  SETTING(in_chip == 2499 && s.getABZResolution() == 2499, "pulses per turn", "%d in the chip, read back %d, 2499 sent", in_chip, s.getABZResolution());
  s.setABZEnabled(false);
  SETTING((chip.reg[8] & 2) && !s.isABZEnabled(), "ABZ output off", "register %02x, bit 1 expected", chip.reg[8]);
  s.setZeroPosition(0xABC);
  SETTING(chip.reg[9] == 0xAB && chip.reg[10] >> 4 == 0xC && s.getZeroPosition() == 0xABC, "zero", "registers %02x and %02x, read back %03x, abc sent", chip.reg[9], chip.reg[10], s.getZeroPosition());
  s.setRotationDirection(1); s.setHysteresis(4);
  SETTING(chip.reg[0xD] == 12 && s.getHysteresis() == 4 && s.getRotationDirection() == 1, "direction and hysteresis", "register %02x, 0c expected", chip.reg[0xD]);
  chip.reg[0x11] = 0xA0; s.setBandwidth(5);
  SETTING(chip.reg[0x11] == 0xA5 && s.getBandwidth() == 5, "bandwidth", "register %02x, a5 expected", chip.reg[0x11]);
  SETTING(s.writeEEPROM(), "stored in the chip", "the chip said yes, the driver %d", 1);
}
static void sc60228() { static Sc60228Chip chip; static MagneticSensorSC60228 s(CS); begin(s, chip); motion(s, {1.01 / 4096, 0, 0.02}); same_mode(chip); }

// ------------------------------------------------------------------------------------------ hysteresis, around a perfect sensor
struct Magnet : Sensor { void init() override { Sensor::init(); } float getSensorAngle() override { const double t = sim_magnet_turns(); return (float)((t - floor(t)) * 2 * M_PI); } };
static void hysteresis() {
  static Magnet inside; static HysteresisSensor s(inside, 0.02f);
  sim_magnet(0.4, 0); inside.init(); s.init(); s.update();
  check(fabs(s.getAngle() - 0.4 * 2 * M_PI) < 0.03, "position after init()", "usual", "%.3f rad, %.3f expected", s.getAngle(), 0.4 * 2 * M_PI);
  sim_magnet(0.45, 0); s.update();
  motion(s, {0.041 / 2 / M_PI, 0, 0.05});
  // trembling less than the hysteresis: the angle does not move, at any place, the zero included
  double moved = 0, where = 0;
  for (int k = 0; k < 64; k++) {
    sim_magnet(k / 64.0, 0);
    for (int i = 0; i < 4; i++) { delay(1); s.update(); }
    sim_magnet(k / 64.0 + 0.001, 0); s.update();
    const float a = s.getAngle();
    for (int i = 0; i < 20; i++) { sim_magnet(k / 64.0 + (i & 1 ? 0.001 : -0.001), 0); delay(1); s.update(); if (fabs(s.getAngle() - a) > moved) moved = fabs(s.getAngle() - a), where = k / 64.0; }
  }
  check(moved <= 0.0201, "position", "vibration", "moves by %.4f rad for a vibration of 0.0126 (magnet at %.3f turn)", moved, where);
}
// ------------------------------------------------------------------------------------------ halls of any spacing, 7 pole pairs
static constexpr int H[3] = {30, 31, 32}, HALL_PP = 7;
static HallSensorAny* g_hall;
static void hallPins(double electrical, int flip) {  // three sensors 120 degrees apart; flip: one turned over = 60 degrees
  int code = 0;
  for (int x = 0; x < 3; x++) { const double a = electrical / 360 - x / 3.0; code |= (a - floor(a) < 0.5) << (2 - x); }
  code ^= flip;
  for (int x = 0; x < 3; x++) sim_pin(H[x], code >> (2 - x) & 1);
}
static void hall_any() {
  static const char* name[] = {"120 degrees", "60 degrees, C turned over", "60 degrees, B turned over", "", "60 degrees, A turned over"};
  for (int flip : {0, 1, 2, 4}) {
    long wrong_type = 0, wrong_turns = 0, unknown = 0, runs = 0;
    double where = 0;
    for (int way : {1, -1})
      for (int start = 0; start < 6; start++, runs++) {
        const double from = 30 + 60 * start;
        hallPins(from, flip);
        alignas(HallSensorAny) static unsigned char place[sizeof(HallSensorAny)];  // as a global variable: zeros before the constructor
        memset(place, 0, sizeof place);
        HallSensorAny& s = *(g_hall = new (place) HallSensorAny(H[0], H[1], H[2], HALL_PP));
        s.init();
        s.enableInterrupts([] { g_hall->handleA(); }, [] { g_hall->handleB(); }, [] { g_hall->handleC(); });
        double at = from;
        auto turn = [&](double deg) { for (double end = at + deg; at != end;) { at += way * 10; hallPins(at, flip); delayMicroseconds(200); s.update(); } };
        turn(way * 360 * 4);
        if (s.needsSearch()) unknown++;
        else if ((int)s.hall_type != flip) wrong_type++, where = from;
        const float a0 = s.getAngle();
        turn(way * 360 * HALL_PP);
        if (fabs(s.getAngle() - a0) < 5 || fabs(fabs(s.getAngle() - a0) - 2 * M_PI) > 0.02) wrong_turns++;
      }
    char what[100];
    snprintf(what, sizeof what, "%s: kind found", name[flip]);
    check(!wrong_type && !unknown, what, "usual", "%ld starts: %ld take another kind (one at %.0f electrical degrees), %ld none after 4 electrical turns", runs, wrong_type, where, unknown);
    snprintf(what, sizeof what, "%s: one turn", name[flip]);
    check(!wrong_turns, what, "usual", "%ld starts: %ld do not count one turn", runs, wrong_turns);
  }
}

void setup() {
  Serial.begin(115200);
  static const struct { const char* name; void (*play)(); } list[] = {  // order of CHIPS in suite/targeted.py
      {"A1334", a1334}, {"AEAT-8800-Q24", aeat}, {"AS5047", [] { as5047<MagneticSensorAS5047>(false); }}, {"AS5047, fast mode", [] { as5047<MagneticSensorAS5047>(true); }},
      {"AS5047U", as5047u}, {"AS5048A", [] { as5048a(false); }}, {"AS5048A, precise", [] { as5048a(true); }}, {"AS5145", as5145}, {"AS5600", as5600}, {"KTH7812", kth7812},
      {"MA330", ma330}, {"MA730", ma730}, {"MA730 SSI", [] { static MagneticSensorMA730SSI s; ssi(-1, 1, 14, s); }}, {"MA735", ma735},
      {"MA735 SSI", [] { static MagneticSensorMA735SSI s; ssi(-1, 1, 13, s); }}, {"MT6701 SSI", [] { static MagneticSensorMT6701SSI s(CS); ssi(CS, 2, 14, s); }},
      {"MT6816", mt6816}, {"MT6826S", [] { static Mt68xx chip(15); static MagneticSensorMT6826S s(CS); mt68xx(chip, s, 4); }},
      {"MT6835", [] { static Mt68xx chip(21); static MagneticSensorMT6835 s(CS); mt68xx(chip, s, 6); }}, {"SC60228", sc60228},
      {"HysteresisSensor", hysteresis}, {"HallSensorAny", hall_any}};
  const auto& x = list[(int)sim_cfg("use", 0)];
  g_name = x.name;
  x.play();
  Serial.println("DONE");
  sim_end();
}
void loop() {}
