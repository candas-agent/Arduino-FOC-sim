// The simulated STM32 (mcu.cpp) for the test sketches: what its pins and its ADC really do, whatever the library believes.
#pragma once
#include <vector>
#include "PinNames.h"
struct SimSample {      // one conversion of an ADC
  int adc, channel;     // ADC1 = 1
  bool injected;
  double t0, t1;        // the input is connected to the ADC from t0 to t1 [s]; the voltage read is that of t1
  double volts;
};
extern std::vector<SimSample> sim_samples;              // the last ones (at most 20000); a sketch clears it
extern double (*sim_analog)(int adc, int channel, double t);  // voltage of an input of the ADC, given by the sketch
// STM32G4: voltage of a pin wired to an input of an op-amp of the processor, given by the sketch. When it is set, the op-amps are
// computed from their registers, and the ADC reads their outputs; else every channel comes from sim_analog
extern double (*sim_opamp_pin)(PinName pin, double t);
extern void (*sim_on_error)(const char* text, int value);     // _Error_Handler of the core; nullptr: the run ends there
PinName simAdcPin(int adc, int channel);  // the pin (without its ALT bits) behind a channel of an ADC, NC: none
bool simPinHigh(PinName pin, double t);   // output level of a timer pin at t (now, or a little before); false when it is not driven
TIM_TypeDef* simPinTimer(PinName pin);    // the timer that drives the pin, nullptr: none
double simMcuTime();                      // now [s]
double simAdcClock(int adc);              // [Hz]
double simTimerClock(TIM_TypeDef* t);     // [Hz]
long simIrqCount(int irq);                // interrupts served since the start
void simStopAdcTrigger(bool on);          // nothing starts the ADC any more (to check the checks)
extern bool sim_adc_no_clock_ok;          // a write to an ADC whose clock is off is lost all the same, but is no event: analogRead() does it on F1
