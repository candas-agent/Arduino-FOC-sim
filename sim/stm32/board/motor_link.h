// The simulated STM32 (mcu.cpp) wired to the simulated motor and power stage (sim/hal.cpp): part of mcu.cpp, which includes it once.
// Only when the sketch asks for it (simConnectMotor); without it the pins stay free, as in the targeted tests.
//   timer outputs -> legs of the inverter, at the instant of each edge; GPIO -> enable of each leg
//   6PWM: one timer output for each MOSFET, no enable pin; the dead time is what these outputs do
//   stepper: timer outputs and direction pins -> the two H-bridges (4PWM, 2PWM); hybrid: the three legs above
//   hall sensors, encoder, PWM output of a magnetic sensor -> levels of the pins, with their interrupts; AS5047 on SPI1, AS5600 on
//   the I2C, analog output of a magnetic sensor -> voltage of a pin of the ADC
//   currents of the legs -> voltages on the pins of the ADC (in line, or under the low sides), or on inputs of the op-amps (G4)
double simSenseVolts(int leg, double t);  // sim/hal.cpp
uint16_t sim_spi_transfer16(uint16_t command);
void simMotorCalculate(float a, float b, float c);
bool simMotorPinLevel(int which);         // 0..2 hall, 3..5 encoder A, B, index, 6 PWM output of a magnetic sensor
double simMagnetAnalog();                 // sim/magnetic.h: part of the range of the ADC
bool simMagnetAddress(uint8_t address, bool read);
void simMagnetWrite(uint8_t x);
uint8_t simMagnetRead();
static SimMotorPins g_link{};
static bool g_linked = false, g_leg_en[3] = {false, false, false};
static PinName g_pwm_pin[3], g_low_pin[3] = {NC, NC, NC}, g_en_pin[3] = {NC, NC, NC}, g_cs_pin[3], g_in_pin[7], g_spi_cs = NC;
static PinName g_coil_pin[4] = {NC, NC, NC, NC}, g_dir_pin[4] = {NC, NC, NC, NC}, g_mag_pin = NC;
static int g_spi_n = 0;
static uint16_t g_spi_in = 0, g_spi_answer = 0;

long simMotorChanges() { return g_changes; }
bool simMotorLinked() { return g_linked; }
bool simMotorLowSide() { return g_link.low_side; }
bool simMotorSix() { return g_link.pwm_low[0] >= 0; }
static bool outputOn(PinName pin) {  // the timer drives this pin
  const auto it = g_pin_tim.find(pinKey(pin));
  if (it == g_pin_tim.end()) return false;
  const TIM_TypeDef* t = (TIM_TypeDef*)it->second->peripheral;
  if (timer((uintptr_t)t)->rcr && !(raw(t->BDTR) & TIM_BDTR_MOE)) return false;
  return raw(t->CCER) >> 4 * (STM_PIN_CHANNEL(it->second->function) - 1) & (STM_PIN_INVERTED(it->second->function) ? 4 : 1);
}
// 6PWM: at least one of its two MOSFETs is commanded
bool simMotorLegEnabled(int k) { return simMotorSix() ? outputOn(g_pwm_pin[k]) || outputOn(g_low_pin[k]) : g_leg_en[k]; }
bool simMotorHigh(int k, double t) { return simPinHigh(g_pwm_pin[k], t); }
bool simMotorLow(int k, double t) { return simMotorSix() ? simPinHigh(g_low_pin[k], t) : g_leg_en[k] && !simMotorHigh(k, t); }
static double pinDuty(PinName pin) {
  const TIM_TypeDef* t = simPinTimer(pin);
  if (!t) return 0;
  const Timer& T = *timer((uintptr_t)t);
  return T.arr ? std::min(1.0, (double)T.ccr[STM_PIN_CHANNEL(g_pin_tim[pinKey(pin)]->function) - 1] / T.arr) : 0;
}
double simMotorDuty(int k) { return pinDuty(g_pwm_pin[k]); }
// stepper on two H-bridges: voltage of coil x (0, 1) as a part of the bus, positive for a positive phase voltage of the library
bool simMotorCoils() { return g_link.coil[0] >= 0; }
static bool twoPwm() { return g_link.dir[0] >= 0; }
// 2PWM: what the two direction inputs of a bridge ask for, as on a L298 or a TB6612: +1, -1, or 0 when they are equal (coil in short circuit)
static int coilDirection(int x) { return simPinLevel(g_dir_pin[2 * x + 1]) - simPinLevel(g_dir_pin[2 * x]); }
int simMotorCoil(int x, double t) {
  if (twoPwm()) return simPinHigh(g_coil_pin[x], t) ? coilDirection(x) : 0;
  return simPinHigh(g_coil_pin[2 * x + 1], t) - simPinHigh(g_coil_pin[2 * x], t);
}
double simMotorCoilDuty(int x) {
  return twoPwm() ? coilDirection(x) * pinDuty(g_coil_pin[x]) : pinDuty(g_coil_pin[2 * x + 1]) - pinDuty(g_coil_pin[2 * x]);
}
// the next instant after t when one of the outputs can change, if no register changes before
double simMotorEdge(double time) {
  int64_t n = INT64_MAX;
  const int64_t h = toH(time);
  for (int k = 0; k < (simMotorCoils() ? twoPwm() ? 2 : 4 : simMotorSix() ? 6 : 3); k++) {
    const auto it = g_pin_tim.find(pinKey(simMotorCoils() ? g_coil_pin[k] : k < 3 ? g_pwm_pin[k] : g_low_pin[k - 3]));
    if (it == g_pin_tim.end()) continue;
    const Timer& T = *timer((uintptr_t)it->second->peripheral);
    if (!T.running) continue;
    const int64_t tick = T.tick(), per = std::max<int64_t>(1, T.period()), c = T.ccr[STM_PIN_CHANNEL(it->second->function) - 1];
    const int64_t dead = simMotorSix() ? deadTime(T) : 0;
    for (int64_t late : {(int64_t)0, dead}) {  // a complementary output switches on later by the dead time
      const int64_t x = floorDiv(h - late - T.h, tick), p = floorMod(T.pos + x, per);
      for (int64_t e : {c, T.centre() ? per - c : (int64_t)0}) {
        int64_t d = e - p;
        while (d <= 0) d += per;
        n = std::min(n, T.h + (x + d) * tick + late);
      }
      if (!dead) break;
    }
  }
  return n == INT64_MAX ? 1e30 : toS(n);
}
static double linkAnalog(int adc, int channel, double t) {
  const PinName pin = simAdcPin(adc, channel);
  for (int k = 0; k < 3; k++) if (g_link.cs[k] >= 0 && pin == g_cs_pin[k]) return simSenseVolts(k, t);
  if (g_link.analog >= 0 && pin == g_mag_pin) return 3.3 * simMagnetAnalog();
  return 0;
}
// + input of an op-amp of the processor: the voltage that the shunt and its resistors give, so that a gain other than the one
// of the board gives a wrong current
static double linkOpamp(PinName pin, double t) {
  for (int k = 0; k < 3; k++) if (g_link.cs[k] >= 0 && pin == g_cs_pin[k]) return simSenseVolts(k, t) / g_link.opamp;
  return 0;
}
static void linkWritten(PinName pin, bool high, double) {
  for (int k = 0; k < 3; k++) if (pin == g_en_pin[k]) g_leg_en[k] = high;
  if (pin == g_spi_cs && !high) g_spi_n = 0;
}
static uint8_t linkSpi(const SimSpiByte& b) {  // the answer to a frame comes in the next one
  g_spi_in = g_spi_in << 8 | b.out;
  if (g_spi_n++ == 0) return g_spi_answer >> 8;
  const uint8_t x = g_spi_answer & 255;
  sim_spi_transfer16(g_spi_in);
  g_spi_answer = sim_spi_transfer16(0);
  return x;
}
static struct : SimI2c {  // the magnetic sensor of sim/magnetic.h
  bool address(uint8_t a, bool read, double) override { return simMagnetAddress(a, read); }
  bool write(uint8_t x, double) override { simMagnetWrite(x); return true; }
  uint8_t read(double) override { return simMagnetRead(); }
} g_link_i2c;
void simMotorPinEdge(int which) {  // from the model, in the middle of its step
  if (g_linked && g_link.in[which] >= 0) simPinAt(g_in_pin[which], simTime(), simMotorPinLevel(which));
}
void simConnectMotor(const SimMotorPins& x) {
  g_link = x;
  for (int k = 0; k < 3; k++) {
    if (x.pwm[k] >= 0) g_pwm_pin[k] = digitalPinToPinName(x.pwm[k]);
    if (x.en[k] >= 0) g_en_pin[k] = digitalPinToPinName(x.en[k]);
    if (x.pwm_low[k] >= 0) g_low_pin[k] = digitalPinToPinName(x.pwm_low[k]);
    if (x.cs[k] >= 0) g_cs_pin[k] = (PinName)(digitalPinToPinName(x.cs[k]) & ~ALTX_MASK);
  }
  for (int k = 0; k < 4; k++) {
    if (x.coil[k] >= 0) g_coil_pin[k] = digitalPinToPinName(x.coil[k]);
    if (x.dir[k] >= 0) g_dir_pin[k] = digitalPinToPinName(x.dir[k]);
  }
  if (x.i2c) sim_i2c = &g_link_i2c;
  if (x.analog >= 0) g_mag_pin = (PinName)(digitalPinToPinName(x.analog) & ~ALTX_MASK);
  for (int k = 0; k < 7; k++)
    if (x.in[k] >= 0) { g_in_pin[k] = digitalPinToPinName(x.in[k]); simPin(g_in_pin[k], simMotorPinLevel(k)); }
  if (x.spi_cs >= 0) { g_spi_cs = digitalPinToPinName(x.spi_cs); sim_spi = linkSpi; }
  sim_analog = linkAnalog;
  if (x.opamp > 0) sim_opamp_pin = linkOpamp;
  sim_pin_written = linkWritten;
  sim_adc_no_clock_ok = true;  // analogRead() writes to an ADC whose clock is off (F1)
  g_linked = true;
}
// time that the board needs to compute the new duty cycles (linker option --wrap, suite/build.py): the simulated STM32 only
// counts the time of the accesses to its registers
extern "C" void __real__Z19_writeDutyCycle3PWMfffPv(float a, float b, float c, void* params);
extern "C" void __wrap__Z19_writeDutyCycle3PWMfffPv(float a, float b, float c, void* params) {
  if (g_linked) simMotorCalculate(a, b, c);
  __real__Z19_writeDutyCycle3PWMfffPv(a, b, c, params);
}
extern "C" void __real__Z19_writeDutyCycle6PWMfffP10PhaseStatePv(float a, float b, float c, void* states, void* params);
extern "C" void __wrap__Z19_writeDutyCycle6PWMfffP10PhaseStatePv(float a, float b, float c, void* states, void* params) {
  if (g_linked) simMotorCalculate(a, b, c);
  __real__Z19_writeDutyCycle6PWMfffP10PhaseStatePv(a, b, c, states, params);
}
extern "C" void __real__Z19_writeDutyCycle2PWMffPv(float a, float b, void* params);
extern "C" void __wrap__Z19_writeDutyCycle2PWMffPv(float a, float b, void* params) {
  if (g_linked) simMotorCalculate(a, b, 0);
  __real__Z19_writeDutyCycle2PWMffPv(a, b, params);
}
extern "C" void __real__Z19_writeDutyCycle4PWMffffPv(float a1, float b1, float a2, float b2, void* params);
extern "C" void __wrap__Z19_writeDutyCycle4PWMffffPv(float a1, float b1, float a2, float b2, void* params) {
  if (g_linked) simMotorCalculate(a1 + b1, a2 + b2, 0);
  __real__Z19_writeDutyCycle4PWMffffPv(a1, b1, a2, b2, params);
}
