// SPI bus of the simulated ESP32: 16-bit transfers with the simulated magnetic sensor, which take their time (mcu.cpp).
#pragma once
#include <Arduino.h>
#define SPI_MODE0 0
#define SPI_MODE1 1
#define SPI_MODE2 2
#define SPI_MODE3 3
#define FSPI 1
#define HSPI 2
#define VSPI 3
struct SPISettings {
  uint32_t clock;
  uint8_t order, mode;
  SPISettings(uint32_t c = 1000000, uint8_t o = MSBFIRST, uint8_t m = SPI_MODE0) : clock(c), order(o), mode(m) {}
};
class SPIClass {
 public:
  SPIClass(uint8_t = HSPI) {}
  bool begin(int8_t = -1, int8_t = -1, int8_t = -1, int8_t = -1) { return true; }
  void end() {}
  void beginTransaction(SPISettings s) { now = s; }
  void endTransaction() {}
  uint8_t transfer(uint8_t x);
  uint16_t transfer16(uint16_t x);
 private:
  SPISettings now;
};
extern SPIClass SPI;
