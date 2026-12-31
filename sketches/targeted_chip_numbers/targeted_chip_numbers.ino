// The calculations of the library on a chip that is not an ARM one: Arduino Mega (int has 16 bits, double is a float) or ESP32
// (suite/targeted.py, docs/chips.md).
// The chip sends its inputs and results, the computer that emulates it has the expected values (sim/chips/reference.h).
#define private public  // the counter of Encoder
#include <SimpleFOC.h>
#undef private
#include <SPI.h>
#include "chip_link.h"

static const float angles[] = {0, 0.01f, 0.5f, 1.0471976f, 1.5707963f, 1.6f, 2.5f, 3.1415926f, 3.2f, 4.0f, 4.7123890f, 4.8f, 6.0f, 6.28f,
                               -0.01f, -0.5f, -2.0f, -3.5f, -6.2f, 6.3f, 7.0f, 20.0f, 100.0f};

static void functions() {
  for (float a : angles) {
    sim_function("sin", a, _sin(a));
    if (a <= _2PI) sim_function("cos", a, _cos(a));  // more: outside of what the library promises
    sim_function("normalize", a, _normalizeAngle(a));
  }
  for (float a = 200; a < 3e5f; a *= 2.7f) { sim_function("normalize", a, _normalizeAngle(a)); sim_function("normalize", -a, _normalizeAngle(-a)); }
  for (float y = -2; y <= 2; y += 0.7f) for (float x = -2; x <= 2; x += 0.7f) sim_function("atan2", y, x, _atan2(y, x));
  for (float a = 1e-3f; a < 1e4f; a *= 3) sim_function("sqrt", a, _sqrtApprox(a));
}

struct FakeSense : CurrentSense {
  PhaseCurrent_s now = {0, 0, 0};
  FakeSense() { driver_type = DriverType::BLDC; pinA = pinB = pinC = 1; }
  int init() override { return 1; }
  PhaseCurrent_s getPhaseCurrents() override { return now; }
};
static void currents() {
  static FakeSense cs;
  for (float th : angles) for (float a = 0.1f; a < 6; a += 1.3f) {
    cs.now = {3 * _cos(a), 3 * _cos(_normalizeAngle(a - _2PI / 3)), 3 * _cos(_normalizeAngle(a + _2PI / 3))};
    const DQCurrent_s r = cs.getFOCCurrents(th);
    sim_function("park", cs.now.a, cs.now.b, cs.now.c, th, r.d, r.q);
  }
}

static void modulation() {
  static BLDCMotor motor(7);
#ifdef __AVR__
  static BLDCDriver3PWM driver(9, 10, 11, 8);
#else  // the emulated ESP32 has no PWM
  static struct : BLDCDriver {
    float dc_a, dc_b, dc_c;
    int init() override { return initialized = true; }
    void enable() override {}
    void disable() override {}
    void setPwm(float a, float b, float c) override { dc_a = a / voltage_power_supply; dc_b = b / voltage_power_supply; dc_c = c / voltage_power_supply; }
    void setPhaseState(PhaseState, PhaseState, PhaseState) override {}
  } driver;
  driver.voltage_limit = 12;
#endif
  driver.voltage_power_supply = 12;
  driver.init();
  motor.linkDriver(&driver);
  for (uint8_t space = 0; space < 2; space++) {
    motor.foc_modulation = space ? FOCModulationType::SpaceVectorPWM : FOCModulationType::SinePWM;
    for (float th : angles) for (int8_t uq = -4; uq <= 4; uq += 4) for (int8_t ud = 0; ud <= 2; ud += 2) {
      motor.setPhaseVoltage(uq, ud, th);
      sim_function("voltage", space, uq, ud, th, driver.dc_a, driver.dc_b, driver.dc_c);
    }
  }
}

struct MyEncoder : Encoder {
  MyEncoder(float ppr) : Encoder(2, 3, ppr) {}
  void at(long n) {
    pulse_counter = n;
    update();
    sim_function("encoder", cpr, n, getMechanicalAngle(), getFullRotations(), getSensorAngle());
  }
};
static void encoder(float ppr) {
  MyEncoder e(ppr);
  e.init();  // 4 counts per pulse
  const long turn = 4 * ppr;
  const long counts[] = {0L, 1L, turn / 4, turn / 2, turn - 1, turn, 3 * turn + 7, -1L, -turn / 4, -turn, -2 * turn - 5};
  for (long n : counts) e.at(n);
}
#ifdef __AVR__
static void magnetic(int bits) {  // a quarter of a turn; this chip sends the high bits first
  static MagneticSensorSPIConfig_s c = MA730_SPI;
  c.bit_resolution = bits;
  static MagneticSensorSPI s(c, 10);
  GPIOR1 = 0x40;
  s.init();
  s.update();
  sim_function("bits", bits, s.getMechanicalAngle());
}
#endif

static void play() {
  switch (SIM_USE) {
    case 0: functions(); break;
    case 1: currents(); break;
    case 2: modulation(); break;
    case 3: encoder(2048); break;
    case 4: encoder(8192); break;
    case 5: encoder(10000); break;
#ifdef __AVR__
    case 6: magnetic(14); break;
    case 7: magnetic(15); break;
    case 8: magnetic(16); break;
#endif
  }
}
void setup() {
#ifndef __AVR__
  Serial.begin(115200);
  for (; sim_use < 5; sim_use++) play();  // then the magnetic sensors, which need something on the SPI bus
#endif
  play();
  sim_end();
}
void loop() {}
