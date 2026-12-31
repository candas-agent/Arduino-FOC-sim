// Power management: off in the Arduino core.
#pragma once
#include "esp_err.h"
typedef struct esp_pm_lock* esp_pm_lock_handle_t;
#define esp_pm_lock_acquire(l) ((void)(l), ESP_OK)
#define esp_pm_lock_release(l) ((void)(l), ESP_OK)
#define esp_pm_lock_delete(l) ((void)(l), ESP_OK)
