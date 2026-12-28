// How the magnetic sensor classes read their chip (suite/targeted.py, docs/targeted.md): MagneticSensorSPI, MagneticSensorI2C,
// MagneticSensorAnalog and MagneticSensorPWM against the simulated bus, ADC input and pulses of sim/magnetic.h. No
// motor turns: the magnet is moved by sim_magnet(). The position and speed calculation of the base class Sensor has its
// own cases (sketches/targeted_sensors). One group (sim_cfg "group") per run; output as in sketches/targeted_math:
// CHECK <ok|FAIL> <function>[: what] [<situation>] | <detail>
#include <SimpleFOC.h>
#include <functional>
#include <stdarg.h>
#include "sim_truth.h"

static void check(bool ok, const char* name, const char* fmt, ...) {
  char detail[300], line[400];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(detail, sizeof detail, fmt, ap);
  va_end(ap);
  snprintf(line, sizeof line, "CHECK %s %s | %s", ok ? "ok" : "FAIL", name, detail);
  Serial.println(line);
}
static double now() { return sim_truth().t; }
static const char* title(const char* sensor, const char* what, const char* situation) {
  static char s[160];
  snprintf(s, sizeof s, "%s: %s [%s]", sensor, what, situation);
  return s;
}

// one sensor and what can be expected of it
struct Reading {
  const char* name;
  Sensor* sensor;
  std::function<void()> init;
  double step;         // of the angle [turn]
  double age;          // oldest angle a reading may give [s]
  double loop = 100e-6;  // time between two readings [s]
  bool pulses = false;   // PWM
};
static void every(const Reading& r, double seconds, std::function<void()> f) {
  for (double end = now() + seconds; now() < end;) {
    const double t = now();
    r.sensor->update();
    f();
    const double left = r.loop - (now() - t);
    if (left > 1e-6) delayMicroseconds((unsigned)(left * 1e6));
  }
}
static double shortest(double turns) { return turns - floor(turns + 0.5); }

// the magnet at rest, all around the turn and on both sides of zero: the angle read is the one of the magnet
static void allAround(const Reading& r, const char* situation, double noise = 0) {
  double worst = 0, at = 0;
  int bad = 0, n = 0;
  const double tol = 1.5 * r.step + noise;
  for (int k = 0; k < 128; k++) {
    const double turn = k < 100 ? (k + 0.37) / 100 : k < 114 ? (k - 99.5) * r.step : 1 - (k - 113.5) * r.step;
    sim_magnet(turn, 0);
    delayMicroseconds((unsigned)(2 * r.age * 1e6) + 10);
    for (int j = 0; j < 3; j++) r.sensor->update();  // the library leaves out a reading below its smallest count
    const double e = shortest(r.sensor->getMechanicalAngle() / _2PI - turn);
    if (fabs(e) > tol) bad++;
    if (fabs(e) > fabs(worst)) worst = e, at = turn;
    n++;
  }
  check(!bad, title(r.name, "angle", situation), "%d of %d angles wrong, worst error %.5f turn at %.4f turn (tolerance %.5f)",
        bad, n, worst, at, tol);
}

// the magnet turns at an exact speed: angle, number of turns, speed. Start and end in the middle of the turn.
static void turning(const Reading& r, const char* situation, double turns_per_s, double noise = 0) {
  sim_magnet(0.5, 0);
  delayMicroseconds((unsigned)(2 * r.age * 1e6) + 10);
  r.init();
  const double zero = r.sensor->getPreciseAngle() / _2PI - 0.5;
  sim_magnet(0.5, turns_per_s);
  double worst = 0, v = 0, peak = 0;
  long n = 0, bad = 0, nv = 0;
  const double tol = 1.5 * r.step + noise, seconds = max(0.2, 5 / fabs(turns_per_s)), t0 = now();
  every(r, seconds, [&]() {
    // the angle read is one the magnet had since `age`
    const double truth = sim_magnet_turns(), read = r.sensor->getPreciseAngle() / _2PI - zero;
    const double late = (truth - read) / turns_per_s;  // [s]
    const double out = max(late - r.age, -late) * fabs(turns_per_s);
    if (now() - t0 < 2 * r.age) return;
    n++;
    if (out > tol) bad++;
    if (out > worst) worst = out;
    const double read_v = r.sensor->getVelocity() / _2PI;
    v += read_v, nv++;
    if (now() - t0 > 0.05) peak = max(peak, fabs(read_v));
  });
  char what[60];
  snprintf(what, sizeof what, "angle turning %s", turns_per_s > 0 ? "forward" : "backward");
  check(!bad, title(r.name, what, situation), "%ld of %ld readings wrong, worst %.5f turn out (tolerance %.5f)", bad, n, worst, tol);
  snprintf(what, sizeof what, "speed turning %s", turns_per_s > 0 ? "forward" : "backward");
  // PWM: a pulse in whole us gives up to 1.4 times the true speed. Others: one step between two readings is much more
  check(fabs(v / nv / turns_per_s - 1) < 0.01 && (!r.pulses || peak < 1.6 * fabs(turns_per_s)), title(r.name, what, situation), "mean %.4f turn/s, largest %.2f, true %.4f", v / nv, peak, turns_per_s);
}
static void bothWays(const Reading& r, const char* situation, double turns_per_s, double noise = 0) {
  turning(r, situation, turns_per_s, noise);
  turning(r, situation, -turns_per_s, noise);
}

// the magnet turns slowly and something happens to one reading or pulse, at 40 places of the turn, and at more places
// around 0.2 and 0.8 turn, where the library starts to count a turn (a step of more than 0.8 turn): how far the angle
// goes from the one of the magnet, during it and for good
static void disturbed(const Reading& r, const char* situation, const char* fault, double value) {
  const double speed = 1;  // [turn/s]
  double during = 0, after = 0, at_during = 0, at_after = 0;
  for (int k = 0; k < 140; k++) {
    const double start = k < 40 ? (k + 0.5) / 40 : (k < 90 ? 0.2 : 0.8) - 0.004 * r.age / 200e-6 * (1 - (k - 40) % 50 / 40.0);
    sim_magnet(start, 0);
    delayMicroseconds((unsigned)(2 * r.age * 1e6) + 10);
    r.init();
    const double zero = r.sensor->getPreciseAngle() / _2PI - start;
    sim_magnet(start, speed);
    every(r, 3 * r.age + r.loop, [] {});
    sim_magnetic_fault(fault, value);
    double worst = 0;
    every(r, 4 * r.age + 3 * r.loop, [&]() {
      worst = max(worst, fabs(sim_magnet_turns() - (r.sensor->getPreciseAngle() / _2PI - zero)));
    });
    const double e = fabs(sim_magnet_turns() - (r.sensor->getPreciseAngle() / _2PI - zero));
    if (worst > during) during = worst, at_during = start;
    if (e > after) after = e, at_after = start;
  }
  const double tol = 0.02;  // more than the magnet turns meanwhile
  check(during < tol, title(r.name, "angle", situation), "up to %.3f turn away (magnet at %.2f turn)", during, at_during);
  check(after < tol, title(r.name, "angle afterwards", situation), "%.3f turn away (magnet at %.2f turn)", after, at_after);
}

// ------------------------------------------------------------------------------------------ I2C
static void i2cSensor(const char* name, MagneticSensorI2C* s, int bits, bool all) {
  Wire.setClock(400000);
  s->init();
  Reading r{name, s, [s] { s->init(); }, 1.0 / (1 << bits), 200e-6};
  allAround(r, "usual");
  check(s->currWireError == 0, title(name, "error code", "usual"), "%d", s->currWireError);
  bothWays(r, "usual", 10);
  if (!all) return;
  const double t = now();
  s->update();
  const double d = (now() - t) * 1e6;
  Wire.setClock(100000);
  const double t1 = now();
  s->update();
  check(true, title(name, "time of a reading", "usual"), "noted: %.0f us at 400 kHz, %.0f us at 100 kHz", d, (now() - t1) * 1e6);
  r.age = 600e-6;
  bothWays(r, "slow bus", 10);
  Wire.setClock(400000);
}
static void i2c() {
  const int chip = (int)sim_cfg("i2c_chip", 1);
  if (chip == 1) {
    i2cSensor("I2C AS5600", new MagneticSensorI2C(AS5600_I2C), 12, true);
    i2cSensor("I2C AS5600, own values", new MagneticSensorI2C(0x36, 12, 0x0C, 4), 12, false);
  } else if (chip == 2) {
    i2cSensor("I2C AS5048B", new MagneticSensorI2C(AS5048_I2C), 14, true);
    i2cSensor("I2C AS5048B, own values", new MagneticSensorI2C(0x40, 14, 0xFE, 8), 14, false);
  } else {
    i2cSensor("I2C MT6701", new MagneticSensorI2C(MT6701_I2C), 14, true);
    i2cSensor("I2C MT6701, own values", new MagneticSensorI2C(0x06, 14, 0x03, 8, false), 14, false);
  }
}
static void i2cFaults() {
  MagneticSensorI2C* s = new MagneticSensorI2C(AS5600_I2C);
  Wire.setClock(400000);
  s->init();
  Reading r{"I2C", s, [s] { s->init(); }, 1.0 / 4096, 200e-6};
  disturbed(r, "one reading not answered", "i2c_lost", 1);
  // the error code says it
  sim_magnetic_fault("i2c_lost", 1);
  s->update();
  const int error = s->currWireError;
  s->update();
  check(error == 2 && s->currWireError == 0, title("I2C", "error code", "one reading not answered"), "%d, then %d at the next reading", error, s->currWireError);
  // bus held low, then free again
  sim_magnet(0.3, 0);
  s->init();
  sim_magnetic_fault("i2c_stuck", 1);
  s->update();
  const int stuck = s->currWireError;
  sim_magnetic_fault("i2c_stuck", 0);
  s->update();
  check(stuck != 0 && s->currWireError == 0, title("I2C", "error code", "bus held low"), "%d, then %d when it is free", stuck, s->currWireError);
  const double back = shortest(s->getPreciseAngle() / _2PI - 0.3);
  check(fabs(back) < 0.001, title("I2C", "angle afterwards", "bus held low"), "%.4f turn away", back);
}
// checkBus(): SDA held low by a chip that waits for clock pulses (i2c_sda_low of them), or SCL held by another master
static void i2cBus() {
  const int want = (int)sim_cfg("bus_result", 0);
  MagneticSensorI2C* s = new MagneticSensorI2C(AS5600_I2C);
  const int got = s->checkBus(18, 19);
  const char* kind = want == 1 ? "clock line held" : want == 2 ? "blocked for good" : sim_cfg("i2c_sda_low", 0) > 0 ? "blocked chip" : "usual";
  check(got == want, title("I2C", "checkBus", kind), "returned %d, right %d", got, want);
  if (want) return;
  sim_magnet(0.3, 0);
  s->init();
  s->update();
  const double e = shortest(s->getPreciseAngle() / _2PI - 0.3);
  check(fabs(e) < 0.001, title("I2C", "angle after checkBus", kind), "%.4f turn away", e);
}

// ------------------------------------------------------------------------------------------ analog
static void analog() {
  const int lo = (int)sim_cfg("an_lo", 14), hi = (int)sim_cfg("an_hi", 1020);
  const double noise = sim_cfg("an_noise", 0), full = hi - lo + 1;
  const char* kind = noise > 0 ? "noise" : lo > 50 ? "part of the range" : "usual";
  MagneticSensorAnalog* s = new MagneticSensorAnalog(A1, lo, hi);
  s->init();
  Reading r{"Analog", s, [s] { s->init(); }, 1 / full, 50e-6};
  const double extra = 5 * noise / full;
  allAround(r, kind, extra);
  bothWays(r, kind, 10, extra);
  // on the limit between the end and the start of the turn for a while: no turn is counted
  sim_magnet(0.4 / full, 0);
  s->init();
  const double zero = s->getPreciseAngle() / _2PI;
  every(r, 0.2, [&]() { sim_magnet((s->raw_count & 1 ? 0.4 : -0.4) / full, 0); });
  sim_magnet(0.4 / full, 0);
  s->update();
  const double drift = s->getPreciseAngle() / _2PI - zero;
  check(fabs(drift - round(drift)) < extra + 3 / full && fabs(drift) < 1.5, title("Analog", "number of turns at the limit", kind), "%.4f turn away after 2000 readings", drift);
}

// ------------------------------------------------------------------------------------------ PWM
static MagneticSensorPWM* pwm;
static void doPWM() { pwm->handlePWM(); }
static Reading pwmSensor(bool interrupts, bool clocks) {
  const double freq = sim_cfg("mp_freq", 920), total = sim_cfg("mp_total", 4351), lo = sim_cfg("mp_min", 128), hi = sim_cfg("mp_max", 4223);
  const double us = 1e6 / freq / total;
  pwm = clocks ? new MagneticSensorPWM(2, (int)freq, (int)total, (int)lo, (int)hi)
               : new MagneticSensorPWM(2, (int)lround(lo * us), (int)lround(hi * us));
  // pulseIn() may have to wait for the end of a pulse, then for a whole period: the sketch sets the timeout, unless it
  // gives the frequency to the library
  if (!clocks) pwm->timeout_us = (unsigned)(2.2e6 / freq);
  pwm->init();
  if (interrupts) pwm->enableInterrupt(doPWM);
  delayMicroseconds((unsigned)(3e6 / freq));
  // the pulse and its limits are in whole us, 2.5 us in all; with interrupts, the last angle is up to two periods old
  return {interrupts ? "PWM" : "PWM, no interrupt", pwm, [] { pwm->init(); }, max(1.7, us) / ((hi - lo) * us), (interrupts ? 2 : 1) / freq + 2e-6};
}
static void pwmReading() {
  const bool interrupts = sim_cfg("interrupts", 1) != 0;
  const double freq = sim_cfg("mp_freq", 920);
  char kind[40];
  snprintf(kind, sizeof kind, "%.0f Hz", freq);
  for (int clocks = 0; clocks < 2; clocks++) {
    Reading r = pwmSensor(interrupts, clocks);
    r.loop = interrupts ? 100e-6 : 0, r.pulses = true;
    static char name[2][60];
    if (clocks) snprintf(name[1], 60, "%s, constructor with the frequency", r.name), r.name = name[1];
    allAround(r, kind);
    bothWays(r, kind, freq / 200);
    // at rest: the pulse changes by 1 us from one period to the next, the mean speed is 0
    double worst = 0;
    for (double turn : {0.123, 0.456, 0.789}) {
      sim_magnet(turn, 0);
      every(r, 5 / freq, [] { pwm->getVelocity(); });
      double sum = 0;
      long n = 0;
      every(r, 400 / freq, [&]() { sum += pwm->getVelocity() / _2PI, n++; });
      if (fabs(sum / n) > fabs(worst)) worst = sum / n;
    }
    check(fabs(worst) < 0.01, title(r.name, "mean speed at rest", kind), "%.4f turn/s", worst);
  }
  if (!interrupts) {
    // a loop that does something else between two readings: the reading starts anywhere in the period
    for (int busy : {100, 700}) {
      Reading r = pwmSensor(false, true);
      r.name = "PWM, no interrupt, constructor with the frequency";
      snprintf(kind, sizeof kind, "%.0f Hz, %d us between two readings", freq, busy);
      double worst = 0, at = 0;
      int bad = 0, n = 0;
      for (int k = 0; k < 200; k++) {
        const double turn = (k + 0.5) / 200;
        sim_magnet(turn, 0);
        pwm->update();
        delayMicroseconds(busy);
        pwm->update();
        const double e = shortest(pwm->getMechanicalAngle() / _2PI - turn);
        n++, bad += fabs(e) > 1.5 * r.step;
        if (fabs(e) > fabs(worst)) worst = e, at = turn;
      }
      check(!bad, title(r.name, "angle", kind), "%d of %d angles wrong, worst error %.4f turn at %.3f turn", bad, n, worst, at);
    }
    const double t = now();
    pwm->update();
    check(true, title("PWM, no interrupt", "time of a reading", kind), "noted: %.0f us", (now() - t) * 1e6);
  }
}
static void pwmFaults() {
  const bool interrupts = sim_cfg("interrupts", 1) != 0;
  Reading r = pwmSensor(interrupts, true);
  disturbed(r, "one pulse missing", "pwm_lost", 1);
  if (interrupts) disturbed(r, "interrupt 5 us late", "pwm_late", 5);
}
// the clock of the board overflows while the magnet turns
static void pwmClock() {
  Reading r = pwmSensor(true, true);
  const double before = 4294.967296 - fmod(now() + sim_cfg("micros_start", 0) * 1e-6, 4294.967296);
  sim_clock_skip(before - 0.1);
  bothWays(r, "clock overflow", 5);
}

// ------------------------------------------------------------------------------------------ SPI
// a chip of 14 bits (AS5147 and similar), described by the library, then with values given by hand; then a sensor of 12 bits and
// one of 14 on the same board
static void spi() {
  const bool two = sim_cfg("two", 0) != 0;
  auto play = [&](const char* name, MagneticSensorSPI* s, int bits) {
    s->init();
    Reading r{name, s, [s] { s->init(); }, 1.0 / (1 << bits), 20e-6};
    allAround(r, two ? "two resolutions" : "usual");
    bothWays(r, two ? "two resolutions" : "usual", 10);
  };
  if (two) {
    play("SPI, first sensor (12 bits)", new MagneticSensorSPI(10, 12, 0x3FFF), 12);
    play("SPI, second sensor (14 bits)", new MagneticSensorSPI(AS5147_SPI, 10), 14);
  } else {
    play("SPI, settings of the library", new MagneticSensorSPI(AS5147_SPI, 10), 14);
    play("SPI, settings given by hand", new MagneticSensorSPI(10, 14, 0x3FFF), 14);
  }
}

void setup() {
  switch ((int)sim_cfg("group", 60)) {
    case 60: i2c(); break;
    case 61: i2cFaults(); break;
    case 62: i2cBus(); break;
    case 63: analog(); break;
    case 64: pwmReading(); break;
    case 65: pwmFaults(); break;
    case 66: pwmClock(); break;
    case 67: spi(); break;
  }
  Serial.println("DONE");
  sim_end();
}
void loop() {}
