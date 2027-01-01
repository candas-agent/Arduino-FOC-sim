// The options with which the Arduino core builds the code of Espressif, for the files used here.
#pragma once
#if defined(SIM_ESP32S3)
#define CONFIG_IDF_TARGET "esp32s3"
#define CONFIG_IDF_TARGET_ESP32S3 1
#elif defined(SIM_ESP32C3)
#define CONFIG_IDF_TARGET "esp32c3"
#define CONFIG_IDF_TARGET_ESP32C3 1
#elif defined(SIM_ESP32C6)
#define CONFIG_IDF_TARGET "esp32c6"
#define CONFIG_IDF_TARGET_ESP32C6 1
#else
#define CONFIG_IDF_TARGET "esp32"
#define CONFIG_IDF_TARGET_ESP32 1
#endif
#if defined(SIM_ESP32C3) || defined(SIM_ESP32C6)
#define CONFIG_IDF_TARGET_ARCH_RISCV 1
#define CONFIG_MMU_PAGE_SIZE 0x10000  // 64 KB
#define SOC_MMU_PAGE_SIZE CONFIG_MMU_PAGE_SIZE
#define CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ 160
#else
#define CONFIG_IDF_TARGET_ARCH_XTENSA 1
#define CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ 240
#endif
#define CONFIG_HAL_DEFAULT_ASSERTION_LEVEL 2
#define CONFIG_FREERTOS_HZ 1000
#define CONFIG_LOG_DEFAULT_LEVEL 1
