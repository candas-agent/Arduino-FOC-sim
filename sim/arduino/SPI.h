// SPI bus: 16 bit transfers go to the simulated magnetic angle sensor (sim/hal.cpp, AS5047 / AS5147 protocol);
// 8 bit transfers are not modelled (return 0). A test sketch can put its own device on the bus instead (SimSpiDevice)
#pragma once
#include <Arduino.h>
uint16_t sim_spi_transfer16(uint16_t x, int bus = 0);  // sim/hal.cpp
#define SPI_MODE0 0
#define SPI_MODE1 1
#define SPI_MODE2 2
#define SPI_MODE3 3
struct SPISettings {
  uint32_t clock;
  int order, mode;
  SPISettings(uint32_t clock = 0, int order = MSBFIRST, int mode = 0) : clock(clock), order(order), mode(mode) {}
};
struct SimSpiDevice {  // what answers on the bus when a test sketch says so
  virtual uint8_t transfer(uint8_t sent, const SPISettings& settings) = 0;  // one byte each way
  virtual void pin(int pin, int level) {}                                   // digitalWrite(): the chip select is one of them
  virtual void transaction(bool begins) {}
};
extern SimSpiDevice* sim_spi_device;  // sim/hal.cpp; nullptr: the magnetic angle sensor
#define HSPI 2  // the second bus of an ESP32
// A second bus, declared by the sketch with its pins (STM32) or its number (ESP32). The sensor is on the first one, or on the
// second with spi_bus = 1 in the scenario: nothing answers on the other.
class SPIClass {
 public:
  SPIClass() {}
  explicit SPIClass(int) : bus(1) {}
  SPIClass(int, int, int) : bus(1) {}
  const int bus = 0;
  bool begun = false;  // begin() was called: without it a real bus does not work
  SPISettings settings;
  void begin(int = -1, int = -1, int = -1, int = -1) { begun = true; }
  void end() { begun = false; }
  void beginTransaction(SPISettings s) { settings = s; if (sim_spi_device) sim_spi_device->transaction(true); }
  void endTransaction() { if (sim_spi_device) sim_spi_device->transaction(false); }
  uint8_t transfer(uint8_t x) { return sim_spi_device ? sim_spi_device->transfer(x, settings) : 0; }
  uint16_t transfer16(uint16_t x) {
    if (!sim_spi_device) return sim_spi_transfer16(x, bus);
    const uint8_t high = transfer((uint8_t)(x >> 8));
    return (uint16_t)(high << 8 | transfer((uint8_t)x));
  }
  void transfer(void* data, size_t n) { for (uint8_t* x = static_cast<uint8_t*>(data); n; n--, x++) *x = transfer(*x); }
};
extern SPIClass SPI;
