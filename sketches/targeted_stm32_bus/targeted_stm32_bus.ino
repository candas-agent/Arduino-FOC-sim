// Targeted test of the magnetic sensors on the SPI and I2C of an STM32 (suite/targeted.py, docs/targeted.md). The library, the SPI and
// Wire libraries of the STM32 Arduino core and the drivers of ST run as they are on the simulated registers of sim/stm32/board. The chips
// are simulated here from their datasheets: AS5047 and MA730 (SPI), AS5600 (I2C).
//   use: 0 AS5047, 1 MA730, 2 AS5047 while an encoder gives interrupts, 3 AS5600, 4 AS5600 with Wire.setClock() before init(), as in the
//        example of the library, 5 the same after init(), 6 AS5600 unplugged for a while, 7 SDA held low for a while
// Every check runs:  CHECK <ok|FAIL> <name> [<board>] | <detail>
#include <SimpleFOC.h>
#include <SPI.h>
#include <Wire.h>
#include "../targeted_stm32_sensors/signals.h"

static double magnet = 1.0;  // of the magnet [rad]
static const int CS = PB0;
static uint16_t raw(int bits) { return (uint16_t)(fmod(magnet, _2PI) / _2PI * (1 << bits)) & ((1 << bits) - 1); }

// ---------------------------------------------------------------- the chips on the SPI: a frame is what comes between the edges of CS
static bool g_ma = false;
static double g_cs_t = 0, g_first = 1, g_high = 1, g_hz = 0;  // instants of CS; shortest times CS to clock and between two frames
static uint16_t g_in = 0, g_out = 0, g_answer = 0;
static int g_bytes = 0, g_bad_mode = 0, g_bad_cs = 0, g_frames = 0;
static bool g_cs = true;
static void csWritten(PinName pin, bool high, double t) {
  if (pin != digitalPinToPinName(CS) || high == g_cs) return;
  g_cs = high;
  if (!high) {
    if (g_frames) g_high = std::min(g_high, t - g_cs_t);
    g_bytes = 0; g_in = 0;
    g_out = g_ma ? raw(14) << 2 : g_answer;
  } else if (g_bytes == 2) {
    g_frames++;
    // AS5047: the answer comes in the next frame. Read (bit 14) of ANGLECOM (0x3fff), even parity in bit 15
    if (!g_ma) {
      const bool right = !(__builtin_popcount(g_in) & 1) && g_in == 0xffff;
      g_answer = right ? raw(14) : 0;
      if (__builtin_popcount(g_answer) & 1) g_answer |= 0x8000;
    }
  }
  g_cs_t = t;
}
static uint8_t spiByte(const SimSpiByte& b) {
  g_hz = b.hz;
  if (g_cs) { g_bad_cs++; return 0xff; }
  if (g_ma ? b.mode != 0 && b.mode != 3 : b.mode != 1) g_bad_mode++;
  if (b.lsb_first) g_bad_mode++;
  if (!g_bytes) g_first = std::min(g_first, b.t0 - g_cs_t);
  const uint8_t v = g_out >> 8;
  g_out <<= 8;
  g_in = g_in << 8 | b.out;
  g_bytes++;
  return v;
}

// ---------------------------------------------------------------- the chip on the I2C
static bool g_plugged = true;
static int g_i2c_bytes = 0;
struct As5600 : SimI2c {
  uint8_t reg = 0;
  bool first = false;
  uint16_t held = 0;
  bool address(uint8_t a, bool read, double) override { first = !read; return g_plugged && a == 0x36; }
  bool write(uint8_t x, double) override { if (first) reg = x; first = false; return g_plugged; }
  uint8_t read(double) override {
    g_i2c_bytes++;
    if (!g_plugged) return 0xff;
    if (reg == 0x0c) { held = raw(12); reg = 0x0d; return held >> 8; }  // the high byte holds the low one (datasheet of the AS5600)
    if (reg == 0x0d) { reg = 0x0e; return held; }
    return 0;
  }
} chip;

// largest error of the angle over a turn, and the time of an update()
static double g_worst = 0, g_took = 0;
static void turnMagnet(Sensor& s, int steps, double gap) {
  g_worst = g_took = 0;
  for (int i = 0; i < steps; i++) {
    magnet = fmod(magnet + _2PI / steps, _2PI);
    const double t = simMcuTime();
    s.update();
    g_took = std::max(g_took, simMcuTime() - t);
    double e = s.getMechanicalAngle() - magnet;
    e -= _2PI * std::round(e / _2PI);
    if (fabs(e) > fabs(g_worst)) g_worst = e;
    if (g_took > 0.05) break;  // the bus does not answer: no need to wait for each reading
    if (gap > 0) delayMicroseconds((unsigned)(gap * 1e6));
  }
}
static Encoder* enc;
static void doA() { enc->handleA(); }
static void doB() { enc->handleB(); }

void setup() {
  SimpleFOCDebug::enable(&Serial);
  sim_on_error = onError;
  const int use = (int)sim_cfg("use", 0);
#ifdef STM32F411xE  // the generic board of its core has SPI4 by default, not simulated
  SPI.setMOSI(PA7);
  SPI.setMISO(PA6);
  SPI.setSCLK(PA5);
#endif
  if (use <= 2) {
    g_ma = use == 1;
    sim_spi = spiByte;
    sim_pin_written = csWritten;
    MagneticSensorSPI s = use == 1 ? MagneticSensorSPI(MA730_SPI, CS) : MagneticSensorSPI(AS5047_SPI, CS);
    s.init();
    if (use == 2) {
      enc = new Encoder(A, B, 1024);
      enc->init();
      enc->enableInterrupts(doA, doB);
      turn(4000, 100000);
    }
    turnMagnet(s, 100, 0);
    check(fabs(g_worst) <= _2PI / 16384 * 1.01, "position", "largest error %.5f rad over a turn", g_worst);
    check(!g_bad_mode && !g_bad_cs && g_frames >= 200, "signals", "%d frames of 16 bits, %d bytes in a wrong mode, %d without chip select", g_frames, g_bad_mode, g_bad_cs);
    check(g_hz <= 1e6 && g_hz > 0.4e6, "clock", "%.0f kHz for 1000 kHz asked", g_hz / 1e3);
    // AS5047 and AS5048: 350 ns before the first clock and between two frames; the time taken by the code is an estimate
    check(true, "duration", "noted: update() takes %.0f us; %.0f ns from chip select to clock, %.0f ns between two frames", g_took * 1e6, g_first * 1e9, g_high * 1e9);
    if (use == 2) {
      waitUntil(g_end + 50e-6);
      check(lround(enc->getSensorAngle() / _2PI * 4096) == 4000, "encoder", "%ld counts for 4000", lround(enc->getSensorAngle() / _2PI * 4096));
    }
  } else {
    sim_i2c = &chip;
    MagneticSensorI2C s(AS5600_I2C);
    if (use == 4) Wire.setClock(400000);
    s.init();
    if (use != 3 && use != 4) Wire.setClock(400000);
    const double asked = use == 3 ? 100e3 : 400e3;
    turnMagnet(s, 60, 0);
    const double hz = 5 * 9 / g_took;  // five bytes: address, register, address, two bytes of angle
    check(fabs(g_worst) <= _2PI / 4096 * 1.01, "position", "largest error %.5f rad over a turn", g_worst);
    check(hz > 0.55 * asked && hz < 1.2 * asked, "clock", "five bytes in %.0f us: %.0f kHz with the starts, the stop and the interrupts, for %.0f kHz asked", g_took * 1e6, hz / 1e3, asked / 1e3);
    if (use >= 6) {
      magnet = 1.0;
      s.update();
      const double before = s.getAngle();
      const PinName sda = digitalPinToPinName(SDA);
      if (use == 6) g_plugged = false; else simPin(sda, false);
      const double t = simMcuTime();
      s.update();
      const double took = simMcuTime() - t, jump = s.getAngle() - before;
      if (use == 6) g_plugged = true; else simPin(sda, true);
      check(fabs(jump) < 0.01, "sensor silent, angle", "the angle goes from %.3f to %.3f rad for one reading without an answer", before, before + jump);
      // a line held low: the Arduino core waits for 100 ms, twice per reading; the library has no part in it
      check(use == 7 || took < 1e-3, "sensor silent, duration", "%sthis update() stops the program for %.1f ms", use == 7 ? "noted: " : "", took * 1e3);
      s.update();
      turnMagnet(s, 60, 0);
      check(fabs(g_worst) <= _2PI / 4096 * 1.01, "sensor back", "largest error %.5f rad over a turn once it answers again", g_worst);
    }
  }
}
void loop() {
  Serial.println("DONE");
  sim_end();
}
