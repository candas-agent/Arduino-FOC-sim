// The angle sensor chips of Arduino-FOC-drivers as their datasheets describe them, on the simulated SPI and I2C buses (sim/arduino/spi_chip.h,
// sim/arduino/Wire.h). Each one gives the angle of the magnet of sim_magnet() and keeps its registers; what the driver sends is read bit for bit.
#pragma once
#include <Wire.h>
#include "spi_chip.h"

static constexpr int CS = 10;
static uint32_t magnetCount(int bits) { const double t = sim_magnet_turns(); return (uint32_t)((t - floor(t)) * (1L << bits)) & ((1UL << bits) - 1); }

// AS5047P, AS5048A: 16 bit frames, the answer comes in the next one; bit 15 even parity, 14 read / error flag, 13..0 address / data
struct Ams : SpiChip {
  uint16_t reg[0x4000] = {}, next = 0, errors = 0;
  int writing = -1;
  bool is_u, flag = false;                                 // AS5047U: no parity in the 16 bit frames, writes in 24 bit frames with a CRC
  int angle_a, angle_b;                                    // addresses of the angle
  long rejected = 0;
  Ams(int a, int b, bool u = false) : SpiChip(CS, 1), is_u(u), angle_a(a), angle_b(b) {}
  void start() override { put16(damaged ? next ^ 0x1000 : next); damaged = false; out.push_back(crc(next)); }
  static uint8_t crc(uint16_t x) {                         // polynomial 0x1D, start 0xC4, inverted
    uint8_t c = 0xC4;
    for (int i = 15; i >= 0; i--) { const bool top = (c >> 7 & 1) != (x >> i & 1); c = (uint8_t)(c << 1) ^ (top ? 0x1D : 0); }
    return c ^ 0xFF;
  }
  uint16_t word(uint16_t v) { v &= 0x3FFF; if (flag) v |= 0x4000; if (!is_u && ones(v) & 1) v |= 0x8000; return v; }
  uint16_t value(int a) { if (a == angle_a || a == angle_b) return (uint16_t)magnetCount(14); const uint16_t v = reg[a]; if (a == 1) { reg[1] = 0; flag = false; } return v; }
  void refuse(uint16_t why) { reg[1] |= why; flag = true; rejected++; writing = -1; next = word(0); }
  void done() override {
    if (in.size() != 2 && !(is_u && in.size() == 3)) { refuse(is_u ? 0x10 : 1); return; }
    const uint16_t x = in[0] << 8 | in[1];
    if (is_u ? in.size() == 3 && in[2] != crc(x) : ones(x) & 1) { refuse(is_u ? 0x40 : 4); return; }
    if (writing >= 0) { next = word(reg[writing]); reg[writing] = x & 0x3FFF; writing = -1; return; }
    if (x & 0x4000) { next = word(value(x & 0x3FFF)); return; }
    if (is_u && in.size() == 2) { refuse(0x20); return; }  // no write without a CRC
    writing = x & 0x3FFF;
    next = word(reg[writing]);
  }
};

// A1334: 16 bit frames, the answer comes in the next one; register 0x20: 12 bits of angle, parity in bit 12, flags above
struct A1334Chip : SpiChip {
  uint16_t next = 0;
  A1334Chip() : SpiChip(CS, 3) {}
  void start() override { put16(next); }
  void done() override { next = (in16() & 0xC000) == 0 && (in16() >> 8 & 0x3F) == 0x20 ? 0x2000 | magnetCount(12) : 0; if (!(ones(next) & 1)) next |= 0x1000; }
};
// SC60228: 16 bits: 12 of angle, error, two of field, parity
struct Sc60228Chip : SpiChip {
  Sc60228Chip() : SpiChip(CS, 1) {}
  void start() override { const uint16_t v = magnetCount(12) << 4; put16(v | (ones(v) & 1)); }
};
// MA330, MA730, MA735 and KTH78xx: each frame gives the angle, left aligned, or the answer to the register command of the frame before
struct MagAlpha : SpiChip {
  uint8_t reg[64] = {}; 
  int bits, answer = -1;
  bool kth;
  double free_at = 0;                                      // a write takes 20 ms
  long writes = 0, early = 0;
  MagAlpha(int bits, bool kth = false) : SpiChip(CS, 3), bits(bits), kth(kth) {}
  void start() override {
    if (answer >= 0) { if (sim_truth().t < free_at - 1e-9) early++; put16(reg[answer] << 8); answer = -1; }
    else put16((uint16_t)(magnetCount(bits) << (16 - bits)));
  }
  void done() override {
    // MagAlpha: 010 + 5 bits of address = read, 100 = write; KTH78xx: 01 + 6 bits = read, 10 = write
    const uint16_t x = in16();
    const int op = x >> (kth ? 14 : 13), address = x >> 8 & (kth ? 0x3F : 0x1F);
    if (op == (kth ? 1 : 2)) answer = address;
    if (op == (kth ? 2 : 4)) { reg[address] = (uint8_t)x; answer = address; writes++; free_at = sim_truth().t + 0.02; }
  }
};
// Synchronous serial outputs, no command: one bit to drop, then the angle, then the bits of state
struct SsiChip : SpiChip {
  int bits, first;                                         // first: level of the line before the first bit
  SsiChip(int cs, int mode, int bits, int first) : SpiChip(cs, mode), bits(bits), first(first) {}
  void start() override {
    const uint32_t v = (uint32_t)first << 23 | magnetCount(bits) << (23 - bits) | 0x15;
    out = {(uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
  }
};
// AEAT-8800-Q24: the angle by SSI (16 bits, then ready, field too strong, too weak, even parity), the registers by 16 bit frames with the answer in the same
// frame, as soon as the address is known
struct AeatChip : SpiChip {
  uint8_t reg[64] = {};
  AeatChip() : SpiChip(CS, 3) {}
  bool ssi = false;
  void got(size_t k) override { if (k == 0) out = {0, (uint8_t)(in[0] >> 6 == 2 ? reg[in[0] & 0x3F] : 0)}; }
  void done() override { if (in16() >> 14 == 1) reg[in[0] & 0x3F] = in[1]; }
  size_t at = 0;
  uint32_t word = 0;
  void transaction(bool) override { at = 0; }
  uint8_t transfer(uint8_t sent, const SPISettings& s) override {
    if (selected) return SpiChip::transfer(sent, s);
    if (at % 3 == 0) { word = magnetCount(16) << 8 | 8 << 4; word |= (ones(word) & 1) << 4; }
    return (uint8_t)(word >> (16 - 8 * (at++ % 3)));
  }
};
// MT6816: read command 0x80 + address, then the registers one after the other; 0x03 and 0x04: 14 bits of angle, no magnet, even parity
struct Mt6816Chip : SpiChip {
  bool no_magnet = false;
  Mt6816Chip() : SpiChip(CS, 3) {}
  void got(size_t k) override {
    if (k || in[0] != 0x83) return;
    uint16_t v = (uint16_t)(magnetCount(14) << 2 | no_magnet << 1);
    v |= ones(v) & 1;
    if (damaged) v ^= 0x0400, damaged = false;
    out = {0, (uint8_t)(v >> 8), (uint8_t)v};
  }
};
// MT6835 (21 bits) and MT6826S (15 bits): 4 bits of command, 12 of address, then data. 0x003..0x006: angle, state, CRC of the 24 bits
struct Mt68xx : SpiChip {
  uint8_t reg[0x200] = {};
  int bits;
  Mt68xx(int bits) : SpiChip(CS, 3), bits(bits) {}
  static uint8_t crc(uint32_t x) { uint8_t c = 0; for (int i = 23; i >= 0; i--) { const bool top = (c >> 7 & 1) != (x >> i & 1); c = (uint8_t)(c << 1) ^ (top ? 7 : 0); } return c; }
  void got(size_t k) override {
    if (k != 1) return;
    const int op = in[0] >> 4, a = (in[0] & 15) << 8 | in[1];
    out = {0, 0};
    if (op == 0xA || op == 3) {
      const uint32_t v = bits == 21 ? magnetCount(21) << 3 : magnetCount(15) << 9;
      reg[3] = v >> 16; reg[4] = v >> 8; reg[5] = v; reg[6] = crc(v);
      if (damaged) reg[3] ^= 0x20, damaged = false;
      for (int i = 0; i < (op == 3 ? 1 : 4); i++) out.push_back(a + i < 0x200 ? reg[a + i] : 0);
    } else if (op == 6 || op == 0xC || op == 5) out.push_back(0x55);
  }
  void done() override { if (in.size() == 3 && in[0] >> 4 == 6) reg[(in[0] & 1) << 8 | in[1]] = in[2]; }
};
// AS5600 on the I2C bus: registers of 8 bits, high byte first, the pointer goes up by itself except on the angle
struct As5600Chip : SimI2cDevice {
  uint8_t reg[256] = {}, pointer = 0;
  bool absent = false;
  bool write(uint8_t address, const uint8_t* x, int n, bool) override {
    if (absent || address != 0x36) return false;
    if (n) pointer = x[0];
    for (int i = 1; i < n; i++) reg[pointer++] = x[i];
    return true;
  }
  int read(uint8_t address, uint8_t* x, int n) override {
    if (absent || address != 0x36) return 0;
    const uint32_t v = magnetCount(12);
    reg[0x0C] = reg[0x0E] = v >> 8;
    reg[0x0D] = reg[0x0F] = v;
    const uint8_t from = pointer;
    for (int i = 0; i < n; i++) x[i] = reg[(uint8_t)(from + i)];
    if (from != 0x0C && from != 0x0E && from != 0x1B) pointer = from + n;
    return n;
  }
};
