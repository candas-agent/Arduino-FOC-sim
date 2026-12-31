// The simulated ESP32 (mcu.cpp) wired to the simulated motor and power stage (sim/hal.cpp): part of mcu.cpp, which includes it once.
// Only when the sketch asks for it (simConnectMotor). The same as sim/stm32/board/motor_link.h on the pins of this processor.
double simSenseVolts(int leg, double t);  // sim/hal.cpp
void simMotorCalculate(float a, float b, float c);
bool simMotorPinLevel(int which);         // 0..2 hall, 3..5 encoder A, B, index, 6 PWM output of a magnetic sensor
double simMagnetAnalog();                 // sim/magnetic.h: part of the range of the ADC
static SimMotorPins g_link{};
static bool g_linked = false, g_leg_en[3] = {false, false, false};

long simMotorChanges() { return g_changes; }
bool simMotorLinked() { return g_linked; }
bool simMotorLowSide() { return g_link.low_side; }
bool simMotorSix() { return g_link.pwm_low[0] >= 0; }
static bool commanded(int pin) { const auto it = g_route.find(pin); return it != g_route.end() && !pwmForcedLow(it->second.signal); }
bool simMotorLegEnabled(int k) { return simMotorSix() ? commanded(g_link.pwm[k]) || commanded(g_link.pwm_low[k]) : g_leg_en[k]; }
bool simMotorHigh(int k, double) { return simPinDriven(g_link.pwm[k]) && simPinHigh(g_link.pwm[k]); }
bool simMotorLow(int k, double t) { return simMotorSix() ? simPinDriven(g_link.pwm_low[k]) && simPinHigh(g_link.pwm_low[k]) : g_leg_en[k] && !simMotorHigh(k, t); }
static double pinDuty(int pin) { const auto it = g_route.find(pin); return it == g_route.end() ? 0 : pwmDuty(it->second.signal); }
double simMotorDuty(int k) { return pinDuty(g_link.pwm[k]); }
bool simMotorCoils() { return g_link.coil[0] >= 0; }
static bool twoPwm() { return g_link.dir[0] >= 0; }
static int coilDirection(int x) { return readLevel(g_link.dir[2 * x + 1]) - readLevel(g_link.dir[2 * x]); }
static bool coilHigh(int k) { return simPinDriven(g_link.coil[k]) && simPinHigh(g_link.coil[k]); }
int simMotorCoil(int x, double) { return twoPwm() ? coilHigh(x) ? coilDirection(x) : 0 : coilHigh(2 * x + 1) - coilHigh(2 * x); }
double simMotorCoilDuty(int x) { return twoPwm() ? coilDirection(x) * pinDuty(g_link.coil[x]) : pinDuty(g_link.coil[2 * x + 1]) - pinDuty(g_link.coil[2 * x]); }
double simMotorEdge(double) { return simPinNext(); }
static double linkAnalog(int pin, double t) {
  for (int k = 0; k < 3; k++) if (g_link.cs[k] == pin) return simSenseVolts(k, t);
  if (g_link.analog == pin) return 3.3 * simMagnetAnalog();
  return 0;
}
static void linkWritten(int pin, bool high) { for (int k = 0; k < 3; k++) if (g_linked && pin == g_link.en[k]) g_leg_en[k] = high; }
void simMotorPinEdge(int which) {  // from the model, in the middle of its step
  if (g_linked && g_link.in[which] >= 0) simPinAt(g_link.in[which], simTime(), simMotorPinLevel(which));
}
void simConnectMotor(const SimMotorPins& x) {
  g_link = x;
  for (int k = 0; k < 7; k++) if (x.in[k] >= 0) g_level[x.in[k]] = simMotorPinLevel(k);
  if (x.opamp > 0) unsupported("op-amp");
  sim_analog = linkAnalog;
  g_linked = true;
}
// the interrupts that come during the calculation make it longer
static void calculated(float a, float b, float c) {
  settle();
  const double isr = g_isr_time;
  simMotorCalculate(a, b, c);
  if (!g_in_isr) work(g_isr_time - isr);
}
#include "../duty_time.h"
