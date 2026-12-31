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
// (they also reach the comparators)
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
void simPinAt(PinName pin, double t, bool high);   // the world outside sets this level on the pin at t [s] (an edge if it changes)
void simPin(PinName pin, bool high);                // the same, now
bool simPinLevel(PinName pin);                      // what the program reads on the pin now
long simEdgesLost();                                // edges that came while the interrupt of the one before was still waiting
extern void (*sim_pin_written)(PinName pin, bool high, double t);  // the program changes an output (not one driven by a timer)
struct SimSpiByte {     // one byte on SPI1
  double t0, t1, hz;    // [s] first and last instant, clock
  int mode;             // 0 to 3
  bool lsb_first;
  uint8_t out;          // what the program sends
};
extern uint8_t (*sim_spi)(const SimSpiByte& b);  // the device answers
struct SimI2c {         // what is on the I2C buses; each function is called at the end of its byte
  virtual bool address(uint8_t address, bool read, double t) = 0;  // true: acknowledged
  virtual bool write(uint8_t x, double t) = 0;                     // from the program; true: acknowledged
  virtual uint8_t read(double t) = 0;                              // to the program
  virtual void stop(double) {}
};
extern SimI2c* sim_i2c;       // nullptr: nothing answers
double simI2cClock(int n);    // [Hz] I2C1 or I2C2 as the program has set it
void simUartIn(uint8_t c, double t);                // USART2: a byte whose stop bit is received at t
extern void (*sim_uart_out)(uint8_t c, double t);   // USART2: a byte whose stop bit has been sent at t
double simUartBaud();                               // USART2, as the program has set it
// The simulated motor on the pins (motor_link.h); Arduino pin numbers, -1: not wired
struct SimMotorPins {
  int pwm[3], en[3];    // outputs of a timer, enable pin of each leg
  int cs[3];            // current sensors
  bool low_side;        // under the low sides, else in line with the phases
  int in[7];            // hall A, B, C, encoder A, B, index, PWM output of a magnetic sensor
  int spi_cs;           // AS5047 on SPI1
  int pwm_low[3] = {-1, -1, -1};  // 6PWM: the low sides, pwm being the high ones, without enable pins; -1: the driver chip makes them
  double opamp = 0;     // STM32G4: the sensors are on inputs of op-amps of the processor, behind resistors that divide by this; 0: on the ADC
  // stepper on two H-bridges, in place of pwm; en: one for each coil. dir[0] < 0: 4PWM, coil[]: the inputs 1A, 1B, 2A, 2B of the legs;
  // else 2PWM: coil[0], coil[1] the PWM of each bridge, dir[] its two direction inputs (coil A, then coil B)
  int coil[4] = {-1, -1, -1, -1}, dir[4] = {-1, -1, -1, -1};
  bool i2c = false;     // the magnetic sensor is on an I2C bus
  int analog = -1;      // analog output of the magnetic sensor
};
void simConnectMotor(const SimMotorPins& pins);  // to call first in setup()
extern void (*sim_on_reset)(double t);              // the watchdog resets the processor, the timers are stopped; the run ends there
#include "HardwareSerial.h"                         // the serial port of the core, under the name CoreSerial (Serial is the output of the test)
struct SimSerial : CoreSerial {
  using CoreSerial::CoreSerial;
  const char* newline() const override { return "\r\n"; }  // as the Print of the core
};
