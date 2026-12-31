#pragma once
#include "freertos/FreeRTOS.h"
typedef void* SemaphoreHandle_t;
#define xSemaphoreCreateBinary() ((SemaphoreHandle_t)1)
#define xSemaphoreCreateBinaryWithCaps(c) ((SemaphoreHandle_t)1)
#define xSemaphoreTake(s, t) ((void)(s), (void)(t), pdTRUE)
#define xSemaphoreGive(s) ((void)(s), pdTRUE)
#define xSemaphoreGiveFromISR(s, w) ((void)(s), (void)(w), pdTRUE)
#define xSemaphoreTakeFromISR(s, w) ((void)(s), (void)(w), pdTRUE)
#define vSemaphoreDelete(s) ((void)(s))
#define vSemaphoreDeleteWithCaps(s) ((void)(s))
