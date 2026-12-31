// The few things of FreeRTOS that the code of Espressif and the library use (sim/esp32/mcu.cpp).
#pragma once
#include "esp_heap_caps.h"
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "sdkconfig.h"
#include "esp_err.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { uint32_t owner, count; } portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED {0xB33FFFFF, 0}
#define SPINLOCK_INITIALIZER portMUX_INITIALIZER_UNLOCKED
void simCritical(bool enter);  // no interrupt meanwhile
#define portENTER_CRITICAL(m) ((void)(m), simCritical(true))
#define portEXIT_CRITICAL(m) ((void)(m), simCritical(false))
#define portENTER_CRITICAL_ISR(m) portENTER_CRITICAL(m)
#define portEXIT_CRITICAL_ISR(m) portEXIT_CRITICAL(m)
#define portENTER_CRITICAL_SAFE(m) portENTER_CRITICAL(m)
#define portEXIT_CRITICAL_SAFE(m) portEXIT_CRITICAL(m)
#define portDISABLE_INTERRUPTS() simCritical(true)
#define portENABLE_INTERRUPTS() simCritical(false)
#define portYIELD_FROM_ISR(...) ((void)0)
#define portMAX_DELAY 0xffffffffUL
#define portTICK_PERIOD_MS 1
#define pdTRUE 1
#define pdFALSE 0
#define pdMS_TO_TICKS(ms) (ms)
typedef int BaseType_t;
typedef unsigned UBaseType_t;
typedef uint32_t TickType_t;
typedef void* TaskHandle_t;
typedef void* QueueHandle_t;
typedef struct { int unused; } StaticSemaphore_t;
bool simInIsr(void);
#define xPortInIsrContext() simInIsr()
#ifdef __cplusplus
}
#endif
