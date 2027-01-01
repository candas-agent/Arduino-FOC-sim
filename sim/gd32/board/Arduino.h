// Arduino.h of a GD32 board: the simulated Arduino classes (sim/arduino/Arduino.h) and the real headers of the GD32 Arduino core
// and of GigaDevice, on simulated registers.
#pragma once
// the functions of the real core take the place of these
#define PinStatus sim_PinStatus
#define word sim_word
#define analogRead sim_analogRead
#define analogWrite sim_analogWrite
#define analogReadResolution sim_analogReadResolution
#define analogWriteResolution sim_analogWriteResolution
#define pinMode sim_pinMode
#define digitalWrite sim_digitalWrite
#define digitalRead sim_digitalRead
#define digitalPinToInterrupt sim_digitalPinToInterrupt
#define interrupts sim_interrupts
#define noInterrupts sim_noInterrupts
#define attachInterrupt sim_attachInterrupt
#define detachInterrupt sim_detachInterrupt
#define pulseIn sim_pulseIn
#include_next <Arduino.h>
#undef PinStatus
#undef word
#undef analogRead
#undef analogWrite
#undef analogReadResolution
#undef analogWriteResolution
#undef pinMode
#undef digitalWrite
#undef digitalRead
#undef digitalPinToInterrupt
#undef interrupts
#undef noInterrupts
#undef attachInterrupt
#undef detachInterrupt
#undef pulseIn
#undef A0
#undef A1
#undef A2
#undef A3
#undef A4
#undef A5
#undef SDA
#undef SCL
#undef INPUT
#undef OUTPUT
#undef INPUT_PULLUP
#undef INPUT_PULLDOWN
#undef CHANGE
#undef RISING
#undef FALLING
#undef MSBFIRST
#undef LSBFIRST
#undef HIGH
#undef LOW
// api/Common.h of the core (ArduinoCore-API): the same types and declarations
typedef enum { LOW = 0, HIGH = 1, CHANGE = 2, FALLING = 3, RISING = 4 } PinStatus;
typedef enum { INPUT = 0, OUTPUT = 1, INPUT_PULLUP = 2, INPUT_PULLDOWN = 3 } PinMode;
typedef enum { LSBFIRST = 0, MSBFIRST = 1 } BitOrder;
typedef uint8_t pin_size_t;
typedef uint16_t word;
typedef void (*voidFuncPtr)(void);
extern "C" {
void pinMode(pin_size_t pinNumber, PinMode pinMode);
void digitalWrite(pin_size_t pinNumber, PinStatus status);
PinStatus digitalRead(pin_size_t pinNumber);
int analogRead(pin_size_t pinNumber);
void analogWrite(pin_size_t pinNumber, int value);
unsigned long pulseIn(pin_size_t pin, uint8_t state, unsigned long timeout);
unsigned long pulseInLong(pin_size_t pin, uint8_t state, unsigned long timeout);
void attachInterrupt(pin_size_t interruptNumber, voidFuncPtr callback, PinStatus mode);
void detachInterrupt(pin_size_t interruptNumber);
}
unsigned long pulseIn(uint8_t pin, uint8_t state, unsigned long timeout = 1000000L);
unsigned long pulseInLong(uint8_t pin, uint8_t state, unsigned long timeout = 1000000L);
inline void pinMode(pin_size_t pin, int mode) { pinMode(pin, (PinMode)mode); }  // api/Compat.h
inline void digitalWrite(pin_size_t pin, int status) { digitalWrite(pin, (PinStatus)status); }
// Arduino.h of the core
#include "gd32_def.h"
#include "gd32xxyy.h"
#include "gd32/pins_arduino.h"
#include "gd32/PeripheralPins.h"
#define interrupts() __enable_irq()
#define noInterrupts() __disable_irq()
#define digitalPinToInterrupt(pin) (pin)
#include "pwm.h"
extern "C" {
#include "gd32/systick.h"
#include "analog.h"
#include "wiring_analog_extra.h"
#include "wiring_digital_extra.h"
#include "gd32/gpio_interrupt.h"
#include "gd32/timer.h"
}
#include "variant.h"
#include "HardwareSerial.h"
struct TIM_TypeDef;  // a timer, for the functions of sim_mcu.h
#include "sim_mcu.h"
