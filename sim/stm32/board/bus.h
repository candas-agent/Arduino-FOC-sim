#include "serial_port.h"
// SPI and I2C of the simulated STM32, as a master: part of mcu.cpp, which includes it once.
//
//   SPI  SPI1, 8 bits at a time: clock, mode, FIFO, flags. What the device answers comes from the sketch (sim_spi)
//   I2C  I2C1 and I2C2, in the two kinds of ST: SR1/SR2 (F1, F4), ISR/TIMINGR (F7, G4, H7, L4). Start, address, bytes, acknowledge, stop,
//        each with its time on the bus, and the interrupts. The devices come from the sketch (sim_i2c)
// Not simulated: DMA, slave mode, CRC, 10-bit addresses, arbitration, the rise time of the I2C lines.

// ---------------------------------------------------------------- SPI
#if defined(SPI_CR2_TSIZE)
#define SPI_NEW  // H7: registers TXDR and RXDR
#endif
uint8_t (*sim_spi)(const SimSpiByte&) = nullptr;
#ifndef spi_getClkFreqInst
extern "C" uint32_t spi_getClkFreqInst(SPI_TypeDef* spi_inst);  // spi_com.c of the core: clock of the peripheral, from the RCC
#endif
static struct SpiState {
  std::vector<uint8_t> tx, rx;
  bool busy = false;
  uint8_t in = 0;
  int64_t end = 0;
  int left = 0;  // H7: bytes still to come in this transfer
} g_spi;
#ifdef STM32G0xx
static bool spiClock() { return raw(RCC->APBENR2) & RCC_APBENR2_SPI1EN; }
#else
static bool spiClock() { return raw(RCC->APB2ENR) & RCC_APB2ENR_SPI1EN; }
#endif
static size_t spiDepth() {
#if defined(STM32F1xx) || defined(STM32F4xx)
  return 1;
#elif defined(SPI_NEW)
  return 16;
#else
  return 4;
#endif
}
static void spiStart(int64_t now) {
  if (g_spi.busy || g_spi.tx.empty()) return;
  if (g_spi.rx.size() >= spiDepth() && spiDepth() > 1) return;
  SimSpiByte b;
#ifdef SPI_NEW
  if (!(raw(SPI1->CR1) & SPI_CR1_SPE) || !(raw(SPI1->CR1) & SPI_CR1_CSTART)) return;
  const int div = 2 << (raw(SPI1->CFG1) >> SPI_CFG1_MBR_Pos & 7);
  const uint32_t c = raw(SPI1->CFG2);
  if ((raw(SPI1->CFG1) & SPI_CFG1_DSIZE) != 7) unsupported("SPI with other than 8 bits");
  b.mode = (c & SPI_CFG2_CPOL ? 2 : 0) + (c & SPI_CFG2_CPHA ? 1 : 0);
  b.lsb_first = c & SPI_CFG2_LSBFRST;
#else
  if (!(raw(SPI1->CR1) & SPI_CR1_SPE)) return;
  const uint32_t c = raw(SPI1->CR1);
  const int div = 2 << (c >> SPI_CR1_BR_Pos & 7);
#ifdef SPI_CR2_DS
  if ((raw(SPI1->CR2) & SPI_CR2_DS) != SPI_DATASIZE_8BIT) unsupported("SPI with other than 8 bits");
#else
  if (c & SPI_CR1_DFF) unsupported("SPI with other than 8 bits");
#endif
  if (!(c & SPI_CR1_MSTR)) unsupported("SPI as a slave");
  b.mode = (c & SPI_CR1_CPOL ? 2 : 0) + (c & SPI_CR1_CPHA ? 1 : 0);
  b.lsb_first = c & SPI_CR1_LSBFIRST;
#endif
  { Model m; b.hz = (double)spi_getClkFreqInst(SPI1) / div; }
  const uint8_t out = g_spi.tx.front();
  g_spi.tx.erase(g_spi.tx.begin());
  g_spi.busy = true;
  g_spi.end = now + llround(8 / b.hz * 2 * g_fsys);
  b.out = out; b.t0 = toS(now); b.t1 = toS(g_spi.end);
  g_spi.in = sim_spi ? sim_spi(b) : 0xff;
}
static int64_t spiNext() { return g_spi.busy ? g_spi.end : INT64_MAX; }
static void spiEvent(int64_t now) {
  g_spi.busy = false;
  if (g_spi.rx.size() < spiDepth()) g_spi.rx.push_back(g_spi.in);
  else raw(SPI1->SR) |= SPI_SR_OVR;
  if (g_spi.left && !--g_spi.left) {
#ifdef SPI_NEW
    raw(SPI1->SR) |= SPI_SR_EOT | SPI_SR_TXTF;
    raw(SPI1->CR1) &= ~SPI_CR1_CSTART;
#endif
  }
  spiStart(now);
}
static void spiReset() {
  g_spi = SpiState();
  for (uintptr_t a = SPI1_BASE; a < SPI1_BASE + sizeof(SPI_TypeDef); a += 4) at(a) = 0;
#ifdef SPI_NEW
  raw(SPI1->CFG1) = 0x00070007;
#elif defined(SPI_CR2_DS)
  raw(SPI1->CR2) = 0x0700;
#endif
}
static bool isSpi(uintptr_t p) { return p >= SPI1_BASE && p < SPI1_BASE + sizeof(SPI_TypeDef); }
#ifdef SPI_NEW
static bool spiTx(uintptr_t p) { return p == (uintptr_t)&SPI1->TXDR; }
static bool spiRx(uintptr_t p) { return p == (uintptr_t)&SPI1->RXDR; }
#else
static bool spiTx(uintptr_t p) { return p == (uintptr_t)&SPI1->DR; }
static bool spiRx(uintptr_t p) { return p == (uintptr_t)&SPI1->DR; }
#endif
static uint32_t spiRead(uintptr_t p) {
  if (!spiClock()) return 0;
  if (spiRx(p)) {
    static uint8_t last = 0;
    if (!g_spi.rx.empty()) { last = g_spi.rx.front(); g_spi.rx.erase(g_spi.rx.begin()); spiStart(nowH()); }
    return last;
  }
  if (p == (uintptr_t)&SPI1->SR) {
    uint32_t v = at(p);
#ifdef SPI_NEW
    const bool on = raw(SPI1->CR1) & SPI_CR1_SPE;
    if (on && g_spi.tx.size() < spiDepth() && (int)g_spi.tx.size() + g_spi.busy < g_spi.left) v |= SPI_SR_TXP;
    if (!g_spi.rx.empty()) v |= SPI_SR_RXP;
#else
    if (g_spi.tx.size() < spiDepth()) v |= SPI_SR_TXE;
    if (!g_spi.rx.empty()) v |= SPI_SR_RXNE;
    if (g_spi.busy || !g_spi.tx.empty()) v |= SPI_SR_BSY;
#endif
    return v;
  }
  return at(p);
}
static void spiWrite(uintptr_t p, uint32_t v, bool byte, int64_t now) {
  if (!spiClock()) { simEvent("mcu_no_clock", 0, "write to the SPI whose clock is off: lost"); return; }
  if (spiTx(p)) {
#ifndef GD32F1x0  // no FIFO: a frame for each write, whatever its width
    if (!byte) unsupported("SPI data written by more than a byte");
#endif
    if (g_spi.tx.size() < spiDepth()) g_spi.tx.push_back(v & 255);
    spiStart(now);
    return;
  }
#ifdef SPI_NEW
  if (p == (uintptr_t)&SPI1->IFCR) { raw(SPI1->SR) &= ~v; return; }
  if (p == (uintptr_t)&SPI1->CR1) {
    const uint32_t old = at(p);
    at(p) = v;
    if (!(v & SPI_CR1_SPE)) { g_spi = SpiState(); at(p) &= ~SPI_CR1_CSTART; }
    else if ((v & SPI_CR1_CSTART) && !(old & SPI_CR1_CSTART)) { g_spi.left = raw(SPI1->CR2) & SPI_CR2_TSIZE; spiStart(now); }
    return;
  }
#else
  if (p == (uintptr_t)&SPI1->SR) return;
#endif
  at(p) = v;
}

// ---------------------------------------------------------------- I2C
#if defined(I2C_TIMINGR_PRESC)
#define I2C_NEW
#endif
SimI2c* sim_i2c = nullptr;
struct I2c {
  I2C_TypeDef* i;
  int n;
  enum Next { NONE, START, BYTE, STOP } next_op = NONE;
  int64_t at_h = INT64_MAX;
  bool address = false, reading = false, active = false;  // the byte on the bus is an address; direction; between start and stop
  uint8_t shift = 0, data = 0;
  bool full = false;        // a byte waits in the data register
  bool held = false;        // old kind: a received byte waits in the shift register
  bool sr1_read = false, pos_ack = true, stop_asked = false, start_asked = false, nacked = false;
  int count = 0;
};
static std::vector<I2c> g_i2c;
static I2c* i2c(uintptr_t p) { for (I2c& x : g_i2c) if ((uintptr_t)x.i == (p & ~1023u)) return &x; return nullptr; }
static bool i2cClock(int n) {
#ifdef STM32H7xx
  return raw(RCC->APB1LENR) >> (n == 1 ? 21 : 22) & 1;
#elif defined(STM32G0xx)
  return raw(RCC->APBENR1) >> (n == 1 ? 21 : 22) & 1;
#elif defined(ADC_OLD) || defined(STM32F0xx) || defined(STM32F3xx)
  return raw(RCC->APB1ENR) >> (n == 1 ? 21 : 22) & 1;
#else
  return raw(RCC->APB1ENR1) >> (n == 1 ? 21 : 22) & 1;
#endif
}
static bool i2cHeldLow(const I2c& x) {  // SDA or SCL held low by something on the bus
  for (const PinMap* map : {PinMap_I2C_SDA, PinMap_I2C_SCL})
    for (const PinMap* m = map; m->pin != NC; m++) {
      if (m->peripheral != x.i) continue;
      const auto e = g_ext.find(pinKey(m->pin));
      if (e != g_ext.end() && !e->second) return true;
    }
  return false;
}
double simI2cClock(int n) {
  Model m;
  const I2C_TypeDef* i = n == 1 ? I2C1 : I2C2;
#ifdef I2C_NEW
#if defined(STM32H7xx) || defined(STM32F7xx)
  // HAL_RCCEx_GetPeriphCLKFreq() knows nothing of the I2C of these families: the source that the core leaves, PCLK1
#ifdef STM32H7xx
  if (__HAL_RCC_GET_I2C123_SOURCE() != RCC_I2C123CLKSOURCE_D2PCLK1) unsupported("this clock of the I2C is not simulated");
#else
  if (__HAL_RCC_GET_I2C1_SOURCE() != RCC_I2C1CLKSOURCE_PCLK1) unsupported("this clock of the I2C is not simulated");
#endif
  const double f = HAL_RCC_GetPCLK1Freq();
#elif defined(CORTEX_M0)
  const double f = n == 1 ? HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_I2C1) : HAL_RCC_GetPCLK1Freq();  // I2C2 has no other clock
#else
  const double f = HAL_RCCEx_GetPeriphCLKFreq(n == 1 ? RCC_PERIPHCLK_I2C1 : RCC_PERIPHCLK_I2C2);
#endif
  const uint32_t t = raw(i->TIMINGR);
  // SCLL + SCLH, and on each edge the analog filter (at least 50 ns) and 2 or 3 clocks to see it (RM0440, "I2C master initialization")
  return 1 / (((t & 255) + (t >> 8 & 255) + 2) * ((t >> 28) + 1) / f + 2 * (50e-9 + 2.5 / f));
#else
  const uint32_t c = raw(i->CCR);
  const double f = HAL_RCC_GetPCLK1Freq(), k = std::max<uint32_t>(1, c & I2C_CCR_CCR);
  return f / (k * (!(c & I2C_CCR_FS) ? 2 : c & I2C_CCR_DUTY ? 25 : 3));
#endif
}
static int64_t i2cBits(const I2c& x, double n) { return llround(n / simI2cClock(x.n) * 2 * g_fsys); }
static void i2cPlan(I2c& x, I2c::Next op, double bits, int64_t now) { x.next_op = op; x.at_h = now + i2cBits(x, bits); }
static void i2cSend(I2c& x, uint8_t v, bool address, int64_t now) { x.shift = v; x.address = address; i2cPlan(x, I2c::BYTE, 9, now); }
static uint8_t i2cIn(int64_t now) { return sim_i2c ? sim_i2c->read(toS(now)) : 0xff; }
static bool i2cOut(uint8_t v, bool address, int64_t now) {
  if (!sim_i2c) return false;
  return address ? sim_i2c->address(v >> 1, v & 1, toS(now)) : sim_i2c->write(v, toS(now));
}
static void i2cStopped(int64_t now) { if (sim_i2c) sim_i2c->stop(toS(now)); }

#ifndef I2C_NEW
// ---- F1, F4
static void i2cEvent(I2c& x, int64_t now) {
  I2C_TypeDef* i = x.i;
  uint32_t& sr1 = raw(i->SR1);
  uint32_t& sr2 = raw(i->SR2);
  const I2c::Next op = x.next_op;
  x.next_op = I2c::NONE; x.at_h = INT64_MAX;
  if (op == I2c::START) {
    raw(i->CR1) &= ~I2C_CR1_START;
    sr1 = (sr1 & ~(I2C_SR1_TXE | I2C_SR1_BTF | I2C_SR1_RXNE)) | I2C_SR1_SB;
    sr2 = I2C_SR2_MSL | I2C_SR2_BUSY;
    x.full = x.held = false; x.active = true; x.start_asked = false;
    return;
  }
  if (op == I2c::STOP) {
    raw(i->CR1) &= ~I2C_CR1_STOP;
    sr1 &= ~(I2C_SR1_TXE | I2C_SR1_BTF);
    sr2 = 0;
    x.active = x.stop_asked = false;
    i2cStopped(now);
    return;
  }
  if (x.address) {
    x.address = false;
    if (!i2cOut(x.shift, true, now)) { sr1 |= I2C_SR1_AF; return; }
    x.reading = x.shift & 1;
    x.pos_ack = true; x.nacked = false;
    sr1 |= I2C_SR1_ADDR;
    if (!x.reading) sr2 |= I2C_SR2_TRA;
    return;
  }
  if (!x.reading) {
    const bool ack = i2cOut(x.shift, false, now);
    if (!ack) { sr1 |= I2C_SR1_AF; return; }
    if (x.stop_asked) { i2cPlan(x, I2c::STOP, 1, now); return; }
    if (x.start_asked) { i2cPlan(x, I2c::START, 1, now); return; }
    if (x.full) { x.full = false; i2cSend(x, x.data, false, now); sr1 |= I2C_SR1_TXE; }
    else sr1 |= I2C_SR1_TXE | I2C_SR1_BTF;
    return;
  }
  // a byte has come; the acknowledge is that of the bit ACK, or with POS that of the bit at the byte before
  const uint32_t cr1 = raw(i->CR1);
  const bool ack = cr1 & I2C_CR1_POS ? x.pos_ack : (bool)(cr1 & I2C_CR1_ACK);
  x.pos_ack = cr1 & I2C_CR1_ACK;
  x.shift = i2cIn(now);
  x.nacked = !ack;
  if (x.full) { x.held = true; sr1 |= I2C_SR1_BTF; }
  else { x.data = x.shift; x.full = true; sr1 |= I2C_SR1_RXNE; }
  if (x.stop_asked) i2cPlan(x, I2c::STOP, 1, now);
  else if (x.start_asked) i2cPlan(x, I2c::START, 1, now);
  else if (ack && !x.held) i2cPlan(x, I2c::BYTE, 9, now);
}
static uint32_t i2cRead(I2c& x, uintptr_t p, int64_t now) {
  I2C_TypeDef* i = x.i;
  if (!i2cClock(x.n)) return 0;
  if (p == (uintptr_t)&i->SR1) { x.sr1_read = true; return at(p); }
  if (p == (uintptr_t)&i->SR2) {
    const uint32_t v = at(p) | (i2cHeldLow(x) ? I2C_SR2_BUSY : 0);
    if (x.sr1_read && (raw(i->SR1) & I2C_SR1_ADDR)) {
      raw(i->SR1) &= ~I2C_SR1_ADDR;
      if (x.reading) i2cPlan(x, I2c::BYTE, 9, now);
      else raw(i->SR1) |= I2C_SR1_TXE;
    }
    x.sr1_read = false;
    return v;
  }
  if (p == (uintptr_t)&i->DR) {
    const uint8_t v = x.data;
    uint32_t& sr1 = raw(i->SR1);
    if (x.held) {
      x.held = false; x.data = x.shift; sr1 &= ~I2C_SR1_BTF;
      if (!x.nacked && x.active && x.next_op == I2c::NONE) i2cPlan(x, I2c::BYTE, 9, now);
    } else { x.full = false; sr1 &= ~I2C_SR1_RXNE; }
    return v;
  }
  return at(p);
}
static void i2cWrite(I2c& x, uintptr_t p, uint32_t v, int64_t now) {
  I2C_TypeDef* i = x.i;
  if (!i2cClock(x.n)) { simEvent("mcu_no_clock", x.n, "write to an I2C whose clock is off: lost"); return; }
  if (p == (uintptr_t)&i->CR1) {
    if (v & I2C_CR1_SWRST) { const int n = x.n; x = I2c{i, n}; for (uintptr_t a = (uintptr_t)i; a < (uintptr_t)i + 0x24; a += 4) at(a) = 0; at(p) = v; return; }
    at(p) = v;
    if (!(v & I2C_CR1_PE)) { const int n = x.n; x = I2c{i, n}; raw(i->SR1) = raw(i->SR2) = 0; at(p) &= ~(I2C_CR1_START | I2C_CR1_STOP); return; }
    if ((v & I2C_CR1_START) && !x.start_asked) {
      x.start_asked = true;
      if (x.next_op == I2c::NONE && !(!x.active && i2cHeldLow(x))) i2cPlan(x, I2c::START, 1, now);
    }
    if ((v & I2C_CR1_STOP) && !x.stop_asked && x.active) { x.stop_asked = true; if (x.next_op == I2c::NONE) i2cPlan(x, I2c::STOP, 1, now); }
    if ((v & I2C_CR1_STOP) && !x.active) at(p) &= ~I2C_CR1_STOP;
    return;
  }
  if (p == (uintptr_t)&i->SR1) { at(p) &= v | 0xff; return; }
  if (p == (uintptr_t)&i->DR) {
    uint32_t& sr1 = raw(i->SR1);
    if (sr1 & I2C_SR1_SB) { sr1 &= ~I2C_SR1_SB; i2cSend(x, v, true, now); return; }
    if (x.next_op == I2c::BYTE) { x.data = v; x.full = true; sr1 &= ~I2C_SR1_TXE; }
    else if (x.active && !x.reading) { sr1 &= ~I2C_SR1_BTF; i2cSend(x, v, false, now); }
    return;
  }
  at(p) = v;
}
static bool i2cLevel(const I2c& x, bool error) {
  const uint32_t s = raw(x.i->SR1), c = raw(x.i->CR2);
  if (error) return (c & I2C_CR2_ITERREN) && (s & (I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_OVR));
  return (c & I2C_CR2_ITEVTEN) && ((s & (I2C_SR1_SB | I2C_SR1_ADDR | I2C_SR1_BTF | I2C_SR1_STOPF)) || ((c & I2C_CR2_ITBUFEN) && (s & (I2C_SR1_TXE | I2C_SR1_RXNE))));
}
#else
// ---- F7, G4, H7, L4
static void i2cDone(I2c& x, int64_t now) {  // the bytes asked for have all gone or come
  const uint32_t c = raw(x.i->CR2);
  if (c & I2C_CR2_RELOAD) raw(x.i->ISR) |= I2C_ISR_TCR;
  else if (c & I2C_CR2_AUTOEND) i2cPlan(x, I2c::STOP, 1, now);
  else raw(x.i->ISR) |= I2C_ISR_TC;
}
static void i2cEvent(I2c& x, int64_t now) {
  uint32_t& isr = raw(x.i->ISR);
  const uint32_t c = raw(x.i->CR2);
  const I2c::Next op = x.next_op;
  x.next_op = I2c::NONE; x.at_h = INT64_MAX;
  if (op == I2c::START) {
    raw(x.i->CR2) &= ~I2C_CR2_START;
    x.active = true; x.reading = c & I2C_CR2_RD_WRN; x.start_asked = false;
    isr |= I2C_ISR_BUSY;
    x.count = c >> I2C_CR2_NBYTES_Pos & 255;
    i2cSend(x, (c & 0xfe) | (x.reading ? 1 : 0), true, now);
    return;
  }
  if (op == I2c::STOP) {
    raw(x.i->CR2) &= ~I2C_CR2_STOP;
    isr = (isr & ~(I2C_ISR_BUSY | I2C_ISR_TC | I2C_ISR_TXIS)) | I2C_ISR_STOPF;
    x.active = false;
    i2cStopped(now);
    return;
  }
  const bool address = x.address;
  x.address = false;
  if (address || !x.reading) {
    if (!i2cOut(x.shift, address, now)) { isr |= I2C_ISR_NACKF; i2cPlan(x, I2c::STOP, 1, now); return; }
    if (!address) x.count--;
    if (!x.count) i2cDone(x, now);
    else if (x.reading) i2cPlan(x, I2c::BYTE, 9, now);
    else isr |= I2C_ISR_TXIS;
    return;
  }
  x.data = i2cIn(now);
  x.full = true;
  isr |= I2C_ISR_RXNE;
  if (!--x.count) i2cDone(x, now);  // else the next one starts when this one is read (the clock is held: a little later than on a chip)
}
static uint32_t i2cRead(I2c& x, uintptr_t p, int64_t now) {
  if (!i2cClock(x.n)) return 0;
  if (p == (uintptr_t)&x.i->RXDR && x.full) {
    x.full = false;
    raw(x.i->ISR) &= ~I2C_ISR_RXNE;
    if (x.count && x.next_op == I2c::NONE) i2cPlan(x, I2c::BYTE, 9, now);
    return x.data;
  }
  if (p == (uintptr_t)&x.i->ISR) return at(p) | (i2cHeldLow(x) ? I2C_ISR_BUSY : 0);
  return at(p);
}
static void i2cWrite(I2c& x, uintptr_t p, uint32_t v, int64_t now) {
  I2C_TypeDef* i = x.i;
  if (!i2cClock(x.n)) { simEvent("mcu_no_clock", x.n, "write to an I2C whose clock is off: lost"); return; }
  if (p == (uintptr_t)&i->ICR) { raw(i->ISR) &= ~v; return; }
  if (p == (uintptr_t)&i->ISR) { at(p) |= v & I2C_ISR_TXE; return; }
  if (p == (uintptr_t)&i->CR1) {
    at(p) = v;
    if (!(v & I2C_CR1_PE)) { const int n = x.n; x = I2c{i, n}; raw(i->ISR) = I2C_ISR_TXE; raw(i->CR2) &= ~(I2C_CR2_START | I2C_CR2_STOP); }
    return;
  }
  if (p == (uintptr_t)&i->CR2) {
    const uint32_t old = at(p);
    at(p) = v;
    if ((raw(i->ISR) & I2C_ISR_TCR) && (v >> I2C_CR2_NBYTES_Pos & 255)) {
      raw(i->ISR) &= ~I2C_ISR_TCR;
      x.count = v >> I2C_CR2_NBYTES_Pos & 255;
      if (x.reading) i2cPlan(x, I2c::BYTE, 9, now); else raw(i->ISR) |= I2C_ISR_TXIS;
    }
    if ((v & I2C_CR2_START) && !(old & I2C_CR2_START)) {
      raw(i->ISR) &= ~I2C_ISR_TC;
      if (x.active || !i2cHeldLow(x)) i2cPlan(x, I2c::START, 1, now);
    }
    if ((v & I2C_CR2_STOP) && x.active && x.next_op == I2c::NONE) i2cPlan(x, I2c::STOP, 1, now);
    return;
  }
  if (p == (uintptr_t)&i->TXDR) {
    if (raw(i->ISR) & I2C_ISR_TXIS) { raw(i->ISR) &= ~I2C_ISR_TXIS; i2cSend(x, v, false, now); }
    return;
  }
  at(p) = v;
}
static bool i2cLevel(const I2c& x, bool error) {
  const uint32_t s = raw(x.i->ISR), c = raw(x.i->CR1);
  if (error) return (c & I2C_CR1_ERRIE) && (s & (I2C_ISR_BERR | I2C_ISR_ARLO | I2C_ISR_OVR));
  return ((c & I2C_CR1_TXIE) && (s & I2C_ISR_TXIS)) || ((c & I2C_CR1_RXIE) && (s & I2C_ISR_RXNE)) || ((c & I2C_CR1_NACKIE) && (s & I2C_ISR_NACKF)) ||
         ((c & I2C_CR1_STOPIE) && (s & I2C_ISR_STOPF)) || ((c & I2C_CR1_TCIE) && (s & (I2C_ISR_TC | I2C_ISR_TCR)));
}
#endif
static void busFreed(int64_t now) {  // SDA or SCL has changed: a start that waited for a free bus is made
  for (I2c& x : g_i2c)
#ifdef I2C_NEW
    if ((raw(x.i->CR2) & I2C_CR2_START) && !x.active && x.next_op == I2c::NONE && !i2cHeldLow(x)) i2cPlan(x, I2c::START, 1, now);
#else
    if (x.start_asked && !x.active && x.next_op == I2c::NONE && !i2cHeldLow(x)) i2cPlan(x, I2c::START, 1, now);
#endif
}
static bool busLevel(int irq) {
  if (irq == USART2_IRQn) return uartLevel();
  for (const I2c& x : g_i2c) {
#ifdef CORTEX_M0  // one interrupt for the events and the errors
    if (irq == (x.n == 1 ? I2C1_IRQn : I2C2_IRQn)) return i2cLevel(x, false) || i2cLevel(x, true);
#else
    if (irq == (x.n == 1 ? I2C1_EV_IRQn : I2C2_EV_IRQn)) return i2cLevel(x, false);
    if (irq == (x.n == 1 ? I2C1_ER_IRQn : I2C2_ER_IRQn)) return i2cLevel(x, true);
#endif
  }
  return false;
}
#ifdef CORTEX_M0
extern "C" { void I2C1_IRQHandler(void); void I2C2_IRQHandler(void); }
#else
extern "C" { void I2C1_EV_IRQHandler(void); void I2C1_ER_IRQHandler(void); void I2C2_EV_IRQHandler(void); void I2C2_ER_IRQHandler(void); }
#endif
static bool busHandler(int irq) {
  switch (irq) {
    case USART2_IRQn: USART2_IRQHandler(); return true;
#ifdef CORTEX_M0
    case I2C1_IRQn: I2C1_IRQHandler(); return true;
    case I2C2_IRQn: I2C2_IRQHandler(); return true;
#else
    case I2C1_EV_IRQn: I2C1_EV_IRQHandler(); return true;
    case I2C1_ER_IRQn: I2C1_ER_IRQHandler(); return true;
    case I2C2_EV_IRQn: I2C2_EV_IRQHandler(); return true;
    case I2C2_ER_IRQn: I2C2_ER_IRQHandler(); return true;
#endif
  }
  return false;
}
static int64_t busNext() {
  int64_t n = std::min(spiNext(), uartNext());
  for (const I2c& x : g_i2c) n = std::min(n, x.at_h);
  return n;
}
static void busEvent(int64_t now) {
  if (spiNext() <= now) { spiEvent(now); return; }
  if (uartNext() <= now) { uartEvent(now); return; }
  for (I2c& x : g_i2c) if (x.at_h <= now) { i2cEvent(x, now); return; }
}
static bool busWrite(uintptr_t p, uint32_t v, bool byte, int64_t now) {
  if (isSpi(p)) { spiWrite(p, v, byte, now); return true; }
  if (isUart(p)) { uartWrite(p, v, now); return true; }
  if (I2c* x = i2c(p)) { i2cWrite(*x, p, v, now); return true; }
  return false;
}
static bool busRead(uintptr_t p, uint32_t& v, int64_t now) {
  if (isSpi(p)) { v = spiRead(p); return true; }
  if (isUart(p)) { v = uartRead(p); return true; }
  if (I2c* x = i2c(p)) { v = i2cRead(*x, p, now); return true; }
  return false;
}
static void busStart() {
  spiReset();
  uartReset();
  g_i2c.push_back(I2c{I2C1, 1});
  g_i2c.push_back(I2c{I2C2, 2});
}
