#pragma once
#include <Arduino.h>
struct TwoWire {  // the transfer is not simulated
  void begin() {}
  void end() {}
  void setClock(uint32_t) {}
  void beginTransmission(int) {}
  uint8_t endTransmission(bool = true) { return 0; }
  uint8_t requestFrom(int, int, int = 1) { return 0; }
  size_t write(uint8_t) { return 1; }
  int available() { return 0; }
  int read() { return 0; }
};
extern TwoWire Wire;
