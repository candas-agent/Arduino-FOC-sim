// Arduino.h of an STM32 board: the simulated Arduino functions (sim/arduino/Arduino.h) and the real headers of the STM32
// Arduino core and of ST, on simulated registers.
#pragma once
// the functions of the real core take the place of these
#define word sim_word
#define analogRead sim_analogRead
#define analogWrite sim_analogWrite
#define analogReadResolution sim_analogReadResolution
#define analogWriteResolution sim_analogWriteResolution
#define pinMode sim_pinMode
#define digitalWrite sim_digitalWrite
#define digitalRead sim_digitalRead
#define interrupts sim_interrupts
#define noInterrupts sim_noInterrupts
#define attachInterrupt sim_attachInterrupt
#define detachInterrupt sim_detachInterrupt
#define pulseIn sim_pulseIn
#if SIM_STM32_CORE >= 3
#define PinStatus sim_PinStatus
#endif
#include_next <Arduino.h>
#undef PinStatus
#undef pulseIn
#undef detachInterrupt
#undef attachInterrupt
#undef word
#undef analogRead
#undef analogWrite
#undef analogReadResolution
#undef analogWriteResolution
#undef pinMode
#undef digitalWrite
#undef digitalRead
#undef interrupts
#undef noInterrupts
#undef A0
#undef A1
#undef A2
#undef A3
#undef A4
#undef A5
#undef SDA
#undef SCL
#undef F
#undef INPUT
#undef OUTPUT
#undef INPUT_PULLUP
#undef INPUT_PULLDOWN
#undef CHANGE
#undef RISING
#undef FALLING
#undef PI
#undef MSBFIRST
#undef LSBFIRST
#undef HIGH
#undef LOW
#undef sq
#define F(s) (reinterpret_cast<const __FlashStringHelper*>(s))
#include "stm32_def.h"
#if SIM_STM32_CORE >= 3
#include "api/Common.h"
#include "api/Compat.h"  // digitalWrite() and pinMode() with an integer
using namespace arduino;
#include "analog.h"
#include "digital_io.h"
#include "interrupt.h"
#undef digitalPinToInterrupt
#include "wiring.h"
#else
#include "wiring_constants.h"
#include "wiring_analog.h"
#include "analog.h"
#include "wiring_digital.h"
#include "digital_io.h"
#include "stm32/interrupt.h"
#undef digitalPinToInterrupt
#include "WInterrupts.h"
#include "wiring_pulse.h"
#endif
#include "pins_arduino.h"
#include "PeripheralPins.h"
#include "timer.h"
#include "stm32yyxx_ll_tim.h"  // through HardwareTimer.h in the core
#include "sim_mcu.h"
