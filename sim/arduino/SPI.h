// SPI bus: 16 bit transfers go to the simulated magnetic angle sensor (sim/hal.cpp, AS5047 / AS5147 protocol);
// 8 bit transfers are not modelled (return 0)
#pragma once
#include <Arduino.h>
uint16_t sim_spi_transfer16(uint16_t x);  // sim/hal.cpp
#define SPI_MODE0 0
#define SPI_MODE1 1
#define SPI_MODE2 2
#define SPI_MODE3 3
struct SPISettings { SPISettings(uint32_t = 0, int = 0, int = 0) {} };
class SPIClass {
 public:
  void begin() {}
  void end() {}
  void beginTransaction(SPISettings) {}
  void endTransaction() {}
  uint8_t transfer(uint8_t) { return 0; }
  uint16_t transfer16(uint16_t x) { return sim_spi_transfer16(x); }
};
extern SPIClass SPI;
