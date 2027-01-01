// Targeted test of the position sensors on STM32 (suite/targeted.py, docs/targeted.md): interrupts of the pins, pulseIn(), and the timers
// that count or measure the signals. The library, the drivers library, the STM32 Arduino core and the drivers of ST run as they are on
// the simulated registers of sim/stm32/board. The signals are given at exact instants (no motor).
//   use: 0 Encoder, 1 Encoder with an index, 2 Encoder and low-side current sense, 3 HallSensor, 4 MagneticSensorPWM with pulseIn(),
//        5 MagneticSensorPWM with interrupts, 6 STM32HWEncoder, 7 STM32HWEncoder of more than 65536 counts per turn,
//        8 STM32HWEncoder, setCurrentAngle()
// Every check runs:  CHECK <ok|FAIL> <name> [<board>] | <detail>
#include <SimpleFOC.h>
#if !defined(GD32F1x0) && __has_include("encoders/stm32hwencoder/STM32HWEncoder.h")
#define HW_ENCODER
#include "encoders/stm32hwencoder/STM32HWEncoder.h"
#endif
#include "signals.h"

// ---------------------------------------------------------------- the sensors
static Encoder* enc;
static void doA() { enc->handleA(); }
static void doB() { enc->handleB(); }
static void doI() { enc->handleIndex(); }
static HallSensor* hs;
static void hA() { hs->handleA(); }
static void hB() { hs->handleB(); }
static void hC() { hs->handleC(); }
static MagneticSensorPWM* mp;
#ifdef GD32F1x0
// The GD32 Arduino core declares pulseIn() for C and defines another function of this name, with other types: a program with
// MagneticSensorPWM cannot be linked. This is what a user can add (and the check says so)
static bool g_no_pulse_in = false;
uint32_t pulseIn(uint32_t pin, uint32_t state, uint32_t timeout);
extern "C" __attribute__((weak)) unsigned long pulseIn(pin_size_t pin, uint8_t state, unsigned long timeout) {
  g_no_pulse_in = true;
  return pulseIn((uint32_t)pin, (uint32_t)state, (uint32_t)timeout);
}
#endif
static void doPwm() { mp->handlePWM(); }

// speed and position while the signals of steps [1/s] go on for 30 ms; the program asks each millisecond
static void speeds(Sensor& s, double cpr, void (*move)(long, double), std::initializer_list<double> rates, double tol) {
  for (double rate : rates) {
    const int dir = rate < 0 ? -1 : 1;
    move(dir * std::max(20L, lround(fabs(rate) * 0.03)), fabs(rate));
    double v = 0;
    int n = 0;
    const double t0 = simMcuTime(), end = g_end;
    while (simMcuTime() < end - 1e-3) {
      waitUntil(simMcuTime() + 1e-3);
      s.update();
      const float x = s.getVelocity();
      if (simMcuTime() > t0 + 0.6 * (end - t0)) { v += x; n++; }
    }
    waitUntil(end + 50e-6);
    v /= n;
    const double truth = rate / cpr * _2PI;
    check(fabs(v - truth) <= tol * fabs(truth), rate > 0 ? "speed, forward" : "speed, backward", "%.1f rad/s for %.1f rad/s (%.0f signals per second)", v, truth, fabs(rate));
  }
  s.update();
  const double x = s.getAngle(), truth = g_n / cpr * _2PI;
  check(fabs(x - truth) < 0.01 * _2PI / cpr + 1e-4 * fabs(truth), "position", "%.4f rad for %.4f rad after %ld signals", x, truth, g_n);
}
static void encoderTurn(long n, double rate) { turn(n, rate); }
static void hallTurn(long n, double rate) { halls(n, rate); }
static void startEncoder(int index) {
  simPin(digitalPinToPinName(A), a4(0)); simPin(digitalPinToPinName(B), b4(0));
  if (index) simPin(digitalPinToPinName(index), false);
  enc = index ? new Encoder(A, B, 1024, index) : new Encoder(A, B, 1024);
  enc->init();
  enc->enableInterrupts(doA, doB, index ? doI : nullptr);
}
static double analogMid(int, int, double) { return 1.65; }
void setup() {
  SimpleFOCDebug::enable(&Serial);
  sim_on_error = onError;
  sim_analog = analogMid;
  const int use = (int)sim_cfg("use", 0);
  if (use == 0) {
    startEncoder(0);
    speeds(*enc, 4096, encoderTurn, {2000, 20000, -20000, 100000}, 0.02);
  } else if (use == 1) {
    startEncoder(C);
    check(enc->needsSearch() == 1, "index", "needsSearch() %d before the index", enc->needsSearch());
    g_n = 100;  // the encoder does not know where it is: it was switched on 100 counts after the index
    simPin(digitalPinToPinName(A), a4(100)); simPin(digitalPinToPinName(B), b4(100));
    turn(4096 + 300, 20000, C, 4096);
    waitUntil(g_end + 50e-6);
    enc->update();
    const double x = fmod(enc->getAngle(), _2PI), truth = 400 / 4096.0 * _2PI;
    check(enc->needsSearch() == 0, "index", "needsSearch() %d after the index", enc->needsSearch());
    check(fabs(x - truth) < 1e-3, "position after the index", "%.4f rad for %.4f rad", x, truth);
  } else if (use == 2) {
    static BLDCDriver3PWM driver(PA8, PA9, PA10);
#ifdef GD32F1x0
    static LowsideCurrentSense cs(0.05f, 1, PA0, PA1, PA2);
#elif defined(STM32G4xx) || defined(STM32G0xx) || defined(STM32F0xx)
    static LowsideCurrentSense cs(0.05f, 1, PA0, PA1, PA2);
#elif defined(STM32F103xB)
    static LowsideCurrentSense cs(0.05f, 1, PA1, PA2, PA3);
#elif defined(STM32H7xx)
    static LowsideCurrentSense cs(0.05f, 1, PC0, PC1, PA3);
#else
    static LowsideCurrentSense cs(0.05f, 1, PC0, PC1, PC2);
#endif
    driver.voltage_power_supply = 12;
    driver.pwm_frequency = 25000;
    const bool ok = driver.init();
    cs.linkDriver(&driver);
    driver.enable();
    const bool ok2 = cs.init();
    driver.setPwm(4, 6, 5);
    check(ok && ok2, "starts", "driver.init() %s, current_sense.init() %s", ok ? "right" : "failed", ok2 ? "right" : "failed");
    startEncoder(0);
    speeds(*enc, 4096, encoderTurn, {20000, -20000, 100000}, 0.02);
  } else if (use == 3) {
    simPin(digitalPinToPinName(A), hall(0, 0)); simPin(digitalPinToPinName(B), hall(0, 1)); simPin(digitalPinToPinName(C), hall(0, 2));
    hs = new HallSensor(A, B, C, 15);
    hs->init();
    hs->enableInterrupts(hA, hB, hC);
    const double n0 = hs->getSensorAngle() / _2PI * 90;  // where the sensor says it is, a whole number of steps
    g_n = lround(n0);
    if (hall(g_n, 0) != hall(0, 0) || hall(g_n, 1) != hall(0, 1) || hall(g_n, 2) != hall(0, 2)) check(false, "position", "start: step %ld", g_n);
    speeds(*hs, 90, hallTurn, {300, 3000, -3000, 10000}, 0.02);
  } else if (use == 4 || use == 5) {
    simPin(digitalPinToPinName(A), false);
    pulses(0.02, 1000, 0.25);
    mp = new MagneticSensorPWM((uint8_t)A, 0, 1000);  // microseconds, for 1 kHz
    if (use == 5) mp->enableInterrupt(doPwm);
    mp->timeout_us = 2500;
    mp->init();
#ifdef GD32F1x0
    (void)pulseIn((pin_size_t)A, (uint8_t)HIGH, 1UL);  // it is in every program with this class, called or not
    check(!g_no_pulse_in, "starts", g_no_pulse_in ? "the core has no pulseIn(): the program cannot be linked, going on with one made for it" : "the core has pulseIn()");
#endif
    double worst = 0, at_duty = 0;
    for (double duty : {0.05, 0.3, 0.5, 0.77, 0.95}) {
      pulses(0.015, 1000, duty);
      const double end = g_end;
      waitUntil(end - 0.008);
      for (int i = 0; i < 4; i++) {
        waitUntil(simMcuTime() + 0.37e-3);
        mp->update();
        const double e = mp->getMechanicalAngle() - duty * _2PI;
        if (fabs(e) > fabs(worst)) { worst = e; at_duty = duty; }
      }
      waitUntil(end - 0.0005);
    }
    check(fabs(worst) < 0.005 * _2PI, "position", "largest error %.4f rad (%.1f us), pulse of %.0f us", worst, worst / _2PI * 1000, at_duty * 1000);
#ifdef HW_ENCODER  // GD32: the drivers library has no such code for it
  } else if (use == 6) {
    simPin(digitalPinToPinName(A), a4(0)); simPin(digitalPinToPinName(B), b4(0));
    static STM32HWEncoder hw(1024, A, B);
    hw.init();
    check(hw.initialized, "starts", "initialized = %d", hw.initialized);
    speeds(hw, 4096, encoderTurn, {20000, -20000, 100000, 500000}, 0.02);
  } else if (use == 7) {
    simPin(digitalPinToPinName(A), a4(0)); simPin(digitalPinToPinName(B), b4(0));
    static STM32HWEncoder hw(20000, A, B);  // 80000 counts per turn
    hw.init();
    if (hw.initialized) speeds(hw, 80000, encoderTurn, {1000000, 1000000, 1000000}, 0.02);
    else check(true, "position", "refused by init(): the timer counts up to 65535 only");
  } else if (use == 8) {
    simPin(digitalPinToPinName(A), a4(0)); simPin(digitalPinToPinName(B), b4(0));
    static STM32HWEncoder hw(1024, A, B);
    hw.init();
    check(hw.initialized, "starts", "initialized = %d", hw.initialized);
    turn(500, 20000);
    waitUntil(g_end + 0.01);
    hw.update(); hw.getVelocity();
    waitUntil(simMcuTime() + 0.005);
    hw.update(); hw.getVelocity();  // the motor stands still
    double fastest = 0;
    // -1e-8: rounded to a whole turn by _normalizeAngle(), the count is then one more than the timer can hold
    for (float set : {20.0f, -3.0f, 0.0f, -1e-8f}) {
      hw.setCurrentAngle(set);
      waitUntil(simMcuTime() + 0.001);
      hw.update();
      const double v = hw.getVelocity();
      if (fabs(v) > fabs(fastest)) fastest = v;
      const double x = hw.getAngle();
      check(fabs(x - set) < 1.01 * _2PI / 4096, "position", "%.4f rad after setCurrentAngle(%.3g)", x, set);
      turn(100, 20000);
      waitUntil(g_end + 0.002);
      hw.update();
      const double y = hw.getAngle(), truth = set + 100 / 4096.0 * _2PI;
      check(fabs(y - truth) < 1.01 * _2PI / 4096, "position", "%.4f rad for %.4f rad, 100 signals after setCurrentAngle(%.3g)", y, truth, set);
      hw.getVelocity();
      waitUntil(simMcuTime() + 0.005);
      hw.update(); hw.getVelocity();
    }
    check(fabs(fastest) < 0.1, "speed after setCurrentAngle()", "at most %.1f rad/s, the motor stands still", fastest);
#endif
  }
}
void loop() {
  Serial.println("DONE");
  sim_end();
}
