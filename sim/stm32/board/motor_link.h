// The simulated STM32 (mcu.cpp) wired to the simulated motor and power stage (sim/hal.cpp): part of mcu.cpp, which includes it once.
// Only when the sketch asks for it (simConnectMotor); without it the pins stay free, as in the targeted tests.
//   timer outputs -> legs of the inverter, at the instant of each edge; GPIO -> enable of each leg
//   hall sensors, encoder -> levels of the pins, with their interrupts; AS5047 on SPI1
//   currents of the legs -> voltages on the pins of the ADC (in line, or under the low sides)
double simSenseVolts(int leg, double t);  // sim/hal.cpp
uint16_t sim_spi_transfer16(uint16_t command);
void simMotorCalculate(float a, float b, float c);
bool simMotorPinLevel(int which);         // 0..2 hall, 3..5 encoder A, B, index
static SimMotorPins g_link{};
static bool g_linked = false, g_leg_en[3] = {false, false, false};
static PinName g_pwm_pin[3], g_en_pin[3], g_cs_pin[3], g_in_pin[6], g_spi_cs = NC;
static int g_spi_n = 0;
static uint16_t g_spi_in = 0, g_spi_answer = 0;

long simMotorChanges() { return g_changes; }
bool simMotorLinked() { return g_linked; }
bool simMotorLowSide() { return g_link.low_side; }
bool simMotorLegEnabled(int k) { return g_leg_en[k]; }
bool simMotorHigh(int k, double t) { return simPinHigh(g_pwm_pin[k], t); }
double simMotorDuty(int k) {
  const TIM_TypeDef* t = simPinTimer(g_pwm_pin[k]);
  if (!t) return 0;
  const Timer& T = *timer((uintptr_t)t);
  return T.arr ? std::min(1.0, (double)T.ccr[STM_PIN_CHANNEL(g_pin_tim[pinKey(g_pwm_pin[k])]->function) - 1] / T.arr) : 0;
}
// the next instant after t when one of the three outputs can change, if no register changes before
double simMotorEdge(double time) {
  int64_t n = INT64_MAX;
  const int64_t h = toH(time);
  for (int k = 0; k < 3; k++) {
    const auto it = g_pin_tim.find(pinKey(g_pwm_pin[k]));
    if (it == g_pin_tim.end()) continue;
    const Timer& T = *timer((uintptr_t)it->second->peripheral);
    if (!T.running) continue;
    const int64_t tick = T.tick(), per = std::max<int64_t>(1, T.period()), c = T.ccr[STM_PIN_CHANNEL(it->second->function) - 1];
    const int64_t x = (int64_t)std::floor((double)(h - T.h) / tick), p = ((T.pos + x) % per + per) % per;
    for (int64_t e : {c, T.centre() ? per - c : (int64_t)0}) {
      int64_t d = e - p;
      while (d <= 0) d += per;
      n = std::min(n, T.h + (x + d) * tick);
    }
  }
  return n == INT64_MAX ? 1e30 : toS(n);
}
static double linkAnalog(int adc, int channel, double t) {
  const PinName pin = simAdcPin(adc, channel);
  for (int k = 0; k < 3; k++) if (g_link.cs[k] >= 0 && pin == g_cs_pin[k]) return simSenseVolts(k, t);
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
void simMotorPinEdge(int which) {  // from the model, in the middle of its step
  if (g_linked && g_link.in[which] >= 0) simPinAt(g_in_pin[which], simTime(), simMotorPinLevel(which));
}
void simConnectMotor(const SimMotorPins& x) {
  g_link = x;
  for (int k = 0; k < 3; k++) {
    g_pwm_pin[k] = digitalPinToPinName(x.pwm[k]);
    g_en_pin[k] = digitalPinToPinName(x.en[k]);
    if (x.cs[k] >= 0) g_cs_pin[k] = (PinName)(digitalPinToPinName(x.cs[k]) & ~ALTX_MASK);
  }
  for (int k = 0; k < 6; k++)
    if (x.in[k] >= 0) { g_in_pin[k] = digitalPinToPinName(x.in[k]); simPin(g_in_pin[k], simMotorPinLevel(k)); }
  if (x.spi_cs >= 0) { g_spi_cs = digitalPinToPinName(x.spi_cs); sim_spi = linkSpi; }
  sim_analog = linkAnalog;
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
