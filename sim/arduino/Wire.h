// I2C bus with one magnetic angle sensor on it (sim/magnetic.h: AS5600, AS5048B or MT6701, i2c_chip in the scenario)
#pragma once
#include <Arduino.h>
void sim_i2c_clock(uint32_t hz);  // sim/magnetic.h
void sim_i2c_begin(uint8_t address);
void sim_i2c_write(uint8_t x);
uint8_t sim_i2c_end(bool stop);
uint8_t sim_i2c_request(uint8_t address, uint8_t n, bool stop);
int sim_i2c_available();
int sim_i2c_read();
struct SimI2cDevice {  // what answers on the bus when a test sketch says so, in place of the sensor
  virtual bool write(uint8_t address, const uint8_t* data, int n, bool stop) = 0;  // false: not acknowledged
  virtual int read(uint8_t address, uint8_t* data, int n) = 0;                     // the number of bytes given
};
extern SimI2cDevice* sim_i2c_device;  // sim/hal.cpp
class TwoWire : public Stream {
 public:
  using Print::write;
  void begin() {}
  void end() {}
  void setClock(uint32_t hz) { sim_i2c_clock(hz); }
  void beginTransmission(uint8_t address) { sim_i2c_begin(address); }
  size_t write(uint8_t x) override { sim_i2c_write(x); return 1; }
  uint8_t endTransmission(bool stop = true) { return sim_i2c_end(stop); }
  uint8_t requestFrom(uint8_t address, uint8_t n, bool stop = true) { return sim_i2c_request(address, n, stop); }
  int available() override { return sim_i2c_available(); }
  int read() override { return sim_i2c_read(); }
};
extern TwoWire Wire;
