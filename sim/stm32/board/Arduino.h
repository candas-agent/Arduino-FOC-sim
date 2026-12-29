// Arduino.h of an STM32 board: the simulated Arduino functions (sim/arduino/Arduino.h) and the real headers of the STM32
// Arduino core and of ST, on simulated registers.
#pragma once
#include_next <Arduino.h>
#undef A0
#undef A1
#undef A2
#undef A3
#undef A4
#undef A5
#undef SDA
#undef SCL
#undef F
#define F(s) (reinterpret_cast<const __FlashStringHelper*>(s))
#include "stm32_def.h"
#include "pins_arduino.h"
#include "PeripheralPins.h"
#include "timer.h"
#include "stm32yyxx_ll_tim.h"  // through HardwareTimer.h in the core
#include "sim_mcu.h"
