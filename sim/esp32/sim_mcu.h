// The simulated ESP32 (mcu.cpp) for the test sketches: what its pins and its ADC really do, whatever the library believes.
#pragma once
#include <vector>
struct SimSample {      // one conversion of an ADC
  int pin;
  double t0, t1;        // the input is connected to the ADC from t0 to t1 [s]; the voltage read is that of t1
  double volts;
  bool in_isr;
};
extern std::vector<SimSample> sim_samples;              // the last ones (at most 20000); a sketch clears it
extern double (*sim_analog)(int pin, double t);         // voltage of a pin, given by the sketch
bool simPinHigh(int pin);                               // level of an output now, given by a PWM peripheral or by digitalWrite()
bool simPinDriven(int pin);                             // a PWM peripheral drives this pin
double simPinNext();                                    // the next instant [s] when an output of a PWM peripheral can change
void simPinAt(int pin, double t, bool high);            // the world outside sets this level on the pin at t [s] (an edge if it changes)
void simPin(int pin, bool high);                        // the same, now
double simMcuTime();                                    // now [s]
double simIsrTime();                                    // [s] spent in interrupts since the start
long simIsrCount();                                     // interrupts of the PWM peripheral served since the start
long simEdgesLost();                                    // edges of a pin that came while the interrupt of the one before was still waiting
bool simClockFree();                                    // sim/hal.cpp: in loop(), reading the clock takes no time
void simAdvance(double s);                              // sim/hal.cpp: the program waits
#include "../motor_pins.h"
