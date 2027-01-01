// The magnetic angle sensors, seen from the pins and buses of the MCU (included by hal.cpp only). One magnet, turned by
// the shaft of the model, and what each kind of chip makes of its angle:
//   SPI     AS5047 / AS5147 frames (always there)
//   I2C     i2c_chip: 1 AS5600, 2 AS5048B, 3 MT6701, on the bus Wire: registers, addresses, time of each byte
//   analog  pin_mag_analog: a voltage read by the ADC of analogRead()
//   linear halls  pin_lin_a, pin_lin_b: two voltages read by the ADC, sine waves of the angle
//   PWM     pin_mag_pwm: pulses whose length gives the angle, with their interrupts, or read by pulseIn()
// Reading takes simulated time as on a board: the motor turns, and the loop is longer.
#pragma once

// ---------------------------------------------------------------- the magnet
// Sensor angle [turns, not wrapped]: the true mechanical angle of the model plus mag_offset [turns] (where the sensor
// zero is); sensor_rev: mounted the other way round (the angle falls when the motor turns forward); mag_ecc:
// once-per-turn angle error of an off-centre magnet [rad], phase mag_ecc_ph [rad]. A test sketch without a motor
// describes the magnet itself (sim_magnet).
static struct { bool on = false; double turns = 0, speed = 0, t = 0; } g_magnet;
static double magTurns() {
  if (g_magnet.on) return g_magnet.turns + g_magnet.speed * (g_m->time() - g_magnet.t);
  const double th = g_m->angle();
  const double sign = C("sensor_rev", 0) != 0 ? -1 : 1;
  return sign * (th + C("mag_ecc", 0) * std::sin(th + C("mag_ecc_ph", 0))) / (2 * M_PI) + C("mag_offset", 0.1);
}
static long magCount(long cpr, double at = 0) {  // position 0 .. cpr - 1, of a magnet turned by `at` more [turns]
  return ((long)std::floor((magTurns() + at) * cpr) % cpr + cpr) % cpr;
}
void sim_magnet(double turns, double turns_per_s) {
  g_magnet.on = true;
  g_magnet.turns = turns;
  g_magnet.speed = turns_per_s;
  g_magnet.t = g_m->time();
}
double sim_magnet_turns() { return magTurns(); }

// ---------------------------------------------------------------- SPI: AS5047 / AS5147 (14 bits)
// A read command for ANGLECOM (address 0x3FFF, read bit 14) latches the angle; the value comes out in the NEXT 16 bit
// frame, bits 13..0, bit 15 = even parity, bit 14 = error flag (0). Other registers read 0.
static uint16_t g_spi_out = 0;
static uint16_t evenParity(uint16_t v) { int n = 0; for (int i = 0; i < 15; i++) n += v >> i & 1; return (uint16_t)(n & 1); }
uint16_t sim_spi_transfer16(uint16_t cmd, int bus) {
  if (bus != (int)C("spi_bus", 0)) return 0;  // no chip on this bus
  const uint16_t out = g_spi_out;
  g_spi_out = 0;
  if (g_m && (cmd & 0x3FFF) == 0x3FFF && (cmd & 0x4000)) {
    const uint16_t v = (uint16_t)magCount(1L << 14);
    g_spi_out = (uint16_t)(v | evenParity(v) << 15);
  }
  return out;
}

// ---------------------------------------------------------------- I2C
// The three chips: a register pointer written by the master, then read with auto-increment; the angle is latched when
// the read starts, both bytes are of the same instant. Angle registers, high byte first (datasheets):
//   AS5600  address 0x36, 12 bits, 0x0C (raw) and 0x0E: bits 11..8 / 7..0
//   AS5048B address 0x40, 14 bits, 0xFE: bits 13..6 / 5..0
//   MT6701  address 0x06, 14 bits, 0x03: bits 13..6 / 5..0 in the upper bits of the byte
// Time: 9 clocks per byte, 1 for start and stop, at i2c_hz [Hz] (100 kHz, as after begin()) until the sketch calls
// setClock(). No chip at the address: not acknowledged (error 2), nothing to read. A bus held low by a device
// (i2c_stuck, or i2c_sda_low): each transfer fails after i2c_timeout [s] (error 4; 0.1 s, as the STM32 core).
static struct {
  double hz = 0;                 // set by setClock()
  int bus = 0;                   // 0: Wire, 1: a second one, with its own chip and clock
  double other_hz = 0;           // clock of the bus not in use
  uint8_t to = 0, pointer = 0;   // address being written, register pointer of the chip
  std::vector<uint8_t> tx;
  std::deque<uint8_t> rx;
  long lost = 0;                 // the next readings are not acknowledged
  bool losing = false;           // one of them has started: refused at the register, a driver may stop there
  bool stuck = false;
  long sda_low = -1;             // clock pulses needed to free SDA (-1: read i2c_sda_low first)
} g_i2c;
static void i2cClocks(int n) { advance(n / (g_i2c.hz > 0 ? g_i2c.hz : C("i2c_hz", 100000))); }
static long i2cSdaLow() {
  if (g_i2c.sda_low < 0) g_i2c.sda_low = (long)C("i2c_sda_low", 0);
  return g_i2c.sda_low;
}
static bool i2cBlocked() {
  if (!g_i2c.stuck && i2cSdaLow() == 0) return false;
  advance(C("i2c_timeout", 0.1));
  return true;
}
static bool i2cAnswers(uint8_t address) {
  static const int at[4] = {-1, 0x36, 0x40, 0x06};
  const int chip = (int)C("i2c_chip", 0);
  return g_i2c.lost == 0 && chip >= 1 && chip <= 3 && address == at[chip];
}
void sim_i2c_bus(int bus) {
  if (bus == g_i2c.bus) return;
  g_i2c.bus = bus;
  std::swap(g_i2c.hz, g_i2c.other_hz);
}
void sim_i2c_clock(uint32_t hz) { g_i2c.hz = hz; }
void sim_i2c_begin(uint8_t address) { g_i2c.to = address; g_i2c.tx.clear(); }
void sim_i2c_write(uint8_t x) { g_i2c.tx.push_back(x); }
uint8_t sim_i2c_end(bool stop) {
  if (sim_i2c_device) {
    i2cClocks(1 + 9 * (1 + (int)g_i2c.tx.size()) + stop);
    return sim_i2c_device->write(g_i2c.to, g_i2c.tx.data(), (int)g_i2c.tx.size(), stop) ? 0 : 2;
  }
  if (i2cBlocked()) return 4;
  if (g_i2c.losing) { g_i2c.losing = false; if (g_i2c.lost > 0) g_i2c.lost--; }  // the last one was given up
  if (!i2cAnswers(g_i2c.to)) { g_i2c.losing = g_i2c.lost > 0; i2cClocks(11); return 2; }
  i2cClocks(1 + 9 * (1 + (int)g_i2c.tx.size()) + stop);
  if (!g_i2c.tx.empty()) g_i2c.pointer = g_i2c.tx[0];
  return 0;
}
static uint8_t i2cRegister(uint8_t r, long angle12, long angle14) {
  switch ((int)C("i2c_chip", 0)) {
    case 1:
      if (r == 0x0C || r == 0x0E) return angle12 >> 8;
      if (r == 0x0D || r == 0x0F) return angle12 & 0xFF;
      return r == 0x0B ? 0x20 : 0;  // status: magnet detected
    case 2: return r == 0xFE ? angle14 >> 6 : r == 0xFF ? angle14 & 0x3F : 0;
    case 3: return r == 0x03 ? angle14 >> 6 : r == 0x04 ? (angle14 & 0x3F) << 2 : 0;
  }
  return 0;
}
uint8_t sim_i2c_request(uint8_t address, uint8_t n, bool stop) {
  g_i2c.rx.clear();
  if (sim_i2c_device) {
    uint8_t data[256];
    const int given = sim_i2c_device->read(address, data, n);
    g_i2c.rx.assign(data, data + given);
    i2cClocks(1 + 9 * (1 + given) + stop);
    return (uint8_t)given;
  }
  if (i2cBlocked()) return 0;
  if (!i2cAnswers(address)) {
    if (g_i2c.lost > 0) g_i2c.lost--;
    g_i2c.losing = false;
    i2cClocks(11);
    return 0;
  }
  i2cClocks(1 + 9);
  const double at = g_i2c.bus ? C("mag_offset_2", 0.35) - C("mag_offset", 0.1) : 0;  // the chip of the second bus
  const long angle12 = magCount(1L << 12, at), angle14 = magCount(1L << 14, at);
  for (int k = 0; k < n; k++) g_i2c.rx.push_back(i2cRegister(g_i2c.pointer++, angle12, angle14));
  i2cClocks(9 * n + stop);
  return n;
}
int sim_i2c_available() { return (int)g_i2c.rx.size(); }
int sim_i2c_read() {
  if (g_i2c.rx.empty()) return -1;
  const int x = g_i2c.rx.front();
  g_i2c.rx.pop_front();
  return x;
}
#ifdef SIM_MCU
// the same chip on the I2C of a simulated STM32 (stm32/board/motor_link.h), which gives each byte its time
static struct { bool first = false; long angle12 = 0, angle14 = 0; } g_i2c_mcu;
bool simMagnetAddress(uint8_t address, bool read) {
  g_i2c_mcu = {!read, magCount(1L << 12), magCount(1L << 14)};
  if (i2cAnswers(address)) return true;
  if (read && g_i2c.lost > 0) g_i2c.lost--;
  return false;
}
void simMagnetWrite(uint8_t x) { if (g_i2c_mcu.first) g_i2c.pointer = x; g_i2c_mcu.first = false; }
uint8_t simMagnetRead() { return i2cRegister(g_i2c.pointer++, g_i2c_mcu.angle12, g_i2c_mcu.angle14); }
#endif
// the two lines as plain pins (pin_sda, pin_scl), pulled up: MagneticSensorI2C::checkBus() clocks a blocked chip free
static bool i2cPin(int pin, int& level) {
  if (pin == P("pin_sda")) level = g_i2c.stuck || i2cSdaLow() > 0 ? 0 : 1;
  else if (pin == P("pin_scl")) level = C("i2c_scl_low", 0) != 0 ? 0 : g_out.count(pin) ? g_out[pin] : 1;
  else return false;
  return true;
}
static void i2cPinWrite(int pin, int before, int v) {
  if (pin == P("pin_scl") && !before && v && i2cSdaLow() > 0) g_i2c.sda_low--;
}

// ---------------------------------------------------------------- analog output
// an_lo, an_hi: ADC counts at 0 and at the end of the turn (default 14 and 1020, the values written in the library
// examples); an_bits: ADC of analogRead() (10); an_noise: noise of one reading [counts sd]; an_us: time of one
// analogRead() [us].
static double magNoise() {  // of one reading [counts]
  static uint32_t rng = 192837465u;
  auto u = [&]() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (rng + 0.5) / 4294967296.0; };
  if (C("an_noise", 0) <= 0) return 0;
  const double a = u(), b = u();
  return C("an_noise", 0) * std::sqrt(-2 * std::log(a)) * std::cos(2 * M_PI * b);
}
static int magCounts(double x) {
  return (int)std::max(0.0, std::min(std::pow(2.0, C("an_bits", 10)) - 1, std::floor(x + 0.5)));
}
static int magAnalog() {
  advance(C("an_us", 20) * 1e-6);
  const double turns = magTurns(), lo = C("an_lo", 14), hi = C("an_hi", 1020);
  return magCounts(lo + (turns - std::floor(turns)) * (hi - lo) + magNoise());
}

#ifdef SIM_MCU
// the same output on a pin of a simulated STM32, whose ADC makes the counts: part of the range of the ADC
double simMagnetAnalog() {
  const double turns = magTurns(), lo = C("an_lo", 14), hi = C("an_hi", 1020);
  return (lo + (turns - std::floor(turns)) * (hi - lo) + magNoise()) / std::pow(2.0, C("an_bits", 10));
}
#endif

// ---------------------------------------------------------------- two linear hall sensors (49E)
// In front of a ring of lin_pp pole pairs, lin_deg electrical degrees apart (90). lin_mid_a, lin_mid_b: counts without a
// magnet (512); lin_amp_a, lin_amp_b: size of the sine waves [counts] (200). ADC and noise as above.
static int magLinearHall(bool second) {
  advance(C("an_us", 20) * 1e-6);
  const double at = magTurns() * 2 * M_PI * C("lin_pp", 1) - (second ? C("lin_deg", 90) * M_PI / 180 : 0);
  return magCounts(C(second ? "lin_mid_b" : "lin_mid_a", 512) + C(second ? "lin_amp_b" : "lin_amp_a", 200) * std::cos(at) + magNoise());
}

// ---------------------------------------------------------------- PWM output
// Periods of mp_total clocks at mp_freq [Hz]; the pulse lasts mp_min clocks at 0 and mp_max at the end of the turn
// (default: AS5600 at 920 Hz, 4351 / 128 / 4223; AS5048A: 1000 Hz, 4119 / 12 / 4107). The angle is the one at the
// rising edge. Edges come at their exact time.
static struct {
  bool started = false, level = false;
  double rise = 0, next = 1e30;      // last rising edge, next edge [s]
  double irq = 1e30;                 // an interrupt that is served late [s]
  long lost = 0;                     // the next pulses are missing (the line stays low)
  double late = 0;                   // the next interrupt is served this much later [s]
} g_mp;
static void pinEdge(int pin);
static void magPwmEdge(int pin) {
#ifdef SIM_MCU
  if (simMotorLinked()) { simMotorPinEdge(6); return; }
#endif
  pinEdge(pin);
}
static double magNext() {  // time of the next event of the sensor (advance() stops there)
  static const int pin = P("pin_mag_pwm");
  if (pin < -999) return 1e30;
  if (!g_mp.started) { g_mp.started = true; g_mp.next = g_m->time() + 1e-4; }
  return std::min(g_mp.next, g_mp.irq);
}
static void magEvent() {
  const int pin = P("pin_mag_pwm");
  const double now = g_m->time() + 1e-12;
  if (now >= g_mp.irq) { g_mp.irq = 1e30; magPwmEdge(pin); }
  if (now < g_mp.next) return;
  const double period = 1 / C("mp_freq", 920), clock = period / C("mp_total", 4351);
  if (!g_mp.level) {
    g_mp.rise = g_mp.next;
    if (g_mp.lost > 0) { g_mp.lost--; g_mp.next = g_mp.rise + period; return; }
    const long lo = (long)C("mp_min", 128), hi = (long)C("mp_max", 4223);
    g_mp.level = true;
    g_mp.next = g_mp.rise + (lo + magCount(hi - lo + 1)) * clock;
  } else {
    g_mp.level = false;
    g_mp.next = g_mp.rise + period;
  }
  if (g_mp.late > 0) { g_mp.irq = now + g_mp.late; g_mp.late = 0; }
  else if (g_mp.irq > 1e29) magPwmEdge(pin);  // else: one interrupt is already waiting, it serves both edges
}
// as the Arduino cores: the timeout covers the end of a pulse already there, the wait for the next one and its length
static unsigned long magPulseIn(int state, unsigned long timeout) {
  const double end = g_m->time() + timeout * 1e-6;
  auto wait = [&](bool level) {  // until the line has this level; false: timeout
    while (g_mp.level != level) {
      const double left = end - g_m->time();
      if (left <= 1e-9) return false;
      advance(std::max(1e-9, std::min(left, magNext() - g_m->time())));
    }
    return true;
  };
  magNext();
  if (!wait(!state) || !wait(state)) return 0;
  const double start = g_m->time();
  return wait(!state) ? (unsigned long)((g_m->time() - start) * 1e6 + 0.5) : 0;
}

// ---------------------------------------------------------------- faults ("!key=value" lines, applyFault)
//   i2c_lost=n     the next n readings are not acknowledged by the chip
//   i2c_stuck=1|0  the bus is held low / free again
//   pwm_lost=n     the next n pulses are missing
//   pwm_late=us    the next interrupt of the PWM pin is served this much later
bool sim_magnetic_fault(const char* key, double v) {
  const std::string k = key;
  if (k == "i2c_lost") { g_i2c.lost = (long)v; g_i2c.losing = false; }
  else if (k == "i2c_stuck") g_i2c.stuck = v != 0;
  else if (k == "pwm_lost") g_mp.lost = (long)v;
  else if (k == "pwm_late") g_mp.late = v * 1e-6;
  else return false;
  return true;
}
