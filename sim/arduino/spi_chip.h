// A chip on the simulated SPI bus (sim/arduino/SPI.h): frames between the two edges of its chip select, in the SPI mode of its datasheet.
#pragma once
#include <SPI.h>
#include <vector>
#include "sim_truth.h"

static inline int ones(uint32_t x) { int n = 0; for (; x; x >>= 1) n += x & 1; return n; }

// A chip on the SPI bus. With a chip select, a frame is what comes while it is low; without, what comes in one transaction.
struct SpiChip : SimSpiDevice {
  int cs, mode;
  bool any_mode = false;                                   // takes the bits whatever the edge, to try the rest of a driver that has it wrong
  bool selected = false, damaged = false;  // damaged: the next answer has one wrong bit
  long frames = 0, wrong_mode = 0;
  std::vector<uint8_t> in, out;
  SpiChip(int cs, int mode) : cs(cs), mode(mode) {}
  virtual void start() {}                                  // prepares `out`, what is known before the first bit
  virtual void got(size_t k) {}                            // byte k is complete: what follows can depend on it
  virtual void done() {}                                   // end of the frame: the chip executes it
  void select(bool on) {
    if (on == selected) return;
    selected = on;
    if (on) { in.clear(); out.clear(); start(); }
    else if (!in.empty()) { frames++; done(); }
  }
  void pin(int p, int level) override { if (cs >= 0 && p == cs) select(level == 0); }
  void transaction(bool begins) override { if (cs < 0) select(begins); }
  uint8_t transfer(uint8_t sent, const SPISettings& s) override {
    if (!selected) return 0xFF;
    // modes 0 and 3: bits taken at the rising edge of the clock, 1 and 2 at the falling edge
    if (!any_mode && (s.mode == 0 || s.mode == 3) != (mode == 0 || mode == 3)) { wrong_mode++; return 0xFF; }
    const size_t k = in.size();
    const uint8_t answer = k < out.size() ? out[k] : 0;
    in.push_back(sent);
    got(k);
    return answer;
  }
  void put16(uint16_t x) { out = {(uint8_t)(x >> 8), (uint8_t)x}; }
  uint16_t in16() const { return in.size() == 2 ? in[0] << 8 | in[1] : 0; }
};
