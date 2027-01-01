// Arduino.h of an ESP32 board: the simulated Arduino functions (sim/arduino/Arduino.h), with the ones of the Arduino core of
// Espressif (3.3) in place of those that touch the pins and the ADC, and the real headers of Espressif. Same names, same types
// and same values as in that core.
#pragma once
#define analogRead sim_analogRead
#define analogWrite sim_analogWrite
#define analogReadResolution sim_analogReadResolution
#define analogWriteResolution sim_analogWriteResolution
#define pinMode sim_pinMode
#define digitalWrite sim_digitalWrite
#define digitalRead sim_digitalRead
#define attachInterrupt sim_attachInterrupt
#define detachInterrupt sim_detachInterrupt
#define pulseIn sim_pulseIn
#define interrupts sim_interrupts
#define noInterrupts sim_noInterrupts
#define delay sim_delay
#define delayMicroseconds sim_delayMicroseconds
#include_next <Arduino.h>
#undef analogRead
#undef analogWrite
#undef analogReadResolution
#undef analogWriteResolution
#undef pinMode
#undef digitalWrite
#undef digitalRead
#undef attachInterrupt
#undef detachInterrupt
#undef digitalPinToInterrupt
#undef pulseIn
#undef interrupts
#undef noInterrupts
#undef delay
#undef delayMicroseconds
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
#include "sdkconfig.h"
#include "soc/soc_caps.h"
#include "esp_err.h"
#include "esp_attr.h"
#include "esp_idf_version.h"
#include "esp_intr_alloc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#define ESP32
#define ESP_H  // the guard of Esp.h
#define ESP_ARDUINO_VERSION_MAJOR 3
#define ESP_ARDUINO_VERSION_MINOR 3
#define ESP_ARDUINO_VERSION_PATCH 4
#define ESP_ARDUINO_VERSION_VAL(major, minor, patch) ((major << 16) | (minor << 8) | (patch))
#define ESP_ARDUINO_VERSION ESP_ARDUINO_VERSION_VAL(ESP_ARDUINO_VERSION_MAJOR, ESP_ARDUINO_VERSION_MINOR, ESP_ARDUINO_VERSION_PATCH)
#define INPUT 0x01
#define OUTPUT 0x03
#define PULLUP 0x04
#define INPUT_PULLUP 0x05
#define PULLDOWN 0x08
#define INPUT_PULLDOWN 0x09
#define OPEN_DRAIN 0x10
#define OUTPUT_OPEN_DRAIN 0x13
#define ANALOG 0xC0
#define RISING 0x01
#define FALLING 0x02
#define CHANGE 0x03
#define LSBFIRST 0
#define MSBFIRST 1
#define NUM_DIGITAL_PINS SOC_GPIO_PIN_COUNT
#define NOT_AN_INTERRUPT -1
#define digitalPinToGPIONumber(p) (p)
#define digitalPinToInterrupt(p) ((((uint8_t)digitalPinToGPIONumber(p)) < NUM_DIGITAL_PINS) ? (p) : NOT_AN_INTERRUPT)
#define interrupts() portENABLE_INTERRUPTS()
#define noInterrupts() portDISABLE_INTERRUPTS()
#if defined(SIM_ESP32S3)
static const uint8_t SDA = 8, SCL = 9, SS = 10, MOSI = 11, MISO = 13, SCK = 12, A0 = 1, A1 = 2, A2 = 3, A3 = 4, A4 = 5, A5 = 6;
#elif defined(SIM_ESP32C3)
static const uint8_t SDA = 8, SCL = 9, SS = 7, MOSI = 6, MISO = 5, SCK = 4, A0 = 0, A1 = 1, A2 = 2, A3 = 3, A4 = 4, A5 = 5;
#elif defined(SIM_ESP32C6)
static const uint8_t SDA = 23, SCL = 22, SS = 18, MOSI = 19, MISO = 20, SCK = 21, A0 = 0, A1 = 1, A2 = 2, A3 = 3, A4 = 4, A5 = 5, A6 = 6;
#else
static const uint8_t SDA = 21, SCL = 22, SS = 5, MOSI = 23, MISO = 19, SCK = 18, A0 = 36, A3 = 39, A4 = 32, A5 = 33;
#endif
typedef enum { ADC_0db, ADC_2_5db, ADC_6db, ADC_11db, ADC_ATTENDB_MAX } adc_attenuation_t;
extern "C" {
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t val);
int digitalRead(uint8_t pin);
void attachInterrupt(uint8_t pin, void (*f)(void), int mode);
void detachInterrupt(uint8_t pin);
int8_t digitalPinToAnalogChannel(uint8_t pin);
uint16_t analogRead(uint8_t pin);
uint32_t analogReadMilliVolts(uint8_t pin);
void analogReadResolution(uint8_t bits);
void analogSetAttenuation(adc_attenuation_t attenuation);
void analogSetPinAttenuation(uint8_t pin, adc_attenuation_t attenuation);
void analogWrite(uint8_t pin, int value);
void delay(uint32_t ms);
void delayMicroseconds(uint32_t us);
unsigned long pulseIn(uint8_t pin, uint8_t state, unsigned long timeout);
}
#include "sim_mcu.h"
