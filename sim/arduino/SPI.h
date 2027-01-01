// SPI bus: 16 bit transfers go to the simulated magnetic angle sensor (sim/hal.cpp, AS5047 / AS5147 protocol);
// 8 bit transfers are not modelled (return 0)
#pragma once
#include <Arduino.h>
uint16_t sim_spi_transfer16(uint16_t x, int bus = 0);  // sim/hal.cpp
#define SPI_MODE0 0
#define SPI_MODE1 1
#define SPI_MODE2 2
#define SPI_MODE3 3
#define HSPI 2  // the second bus of an ESP32
struct SPISettings { SPISettings(uint32_t = 0, int = 0, int = 0) {} };
// A second bus, declared by the sketch with its pins (STM32) or its number (ESP32). The sensor is on the first one, or on the
// second with spi_bus = 1 in the scenario: nothing answers on the other.
class SPIClass {
 public:
  SPIClass() {}
  explicit SPIClass(int) : bus(1) {}
  SPIClass(int, int, int) : bus(1) {}
  const int bus = 0;
  void begin(int = -1, int = -1, int = -1, int = -1) {}
  void end() {}
  void beginTransaction(SPISettings) {}
  void endTransaction() {}
  uint8_t transfer(uint8_t) { return 0; }
  uint16_t transfer16(uint16_t x) { return sim_spi_transfer16(x, bus); }
};
extern SPIClass SPI;
