// A 32-bit register of the simulated microcontroller (mcu.cpp), at its real address: every read and write goes through
// the simulated peripheral. Takes the place of `volatile uint32_t` in the headers of ST (suite/stm32core.py). Outside the
// addresses of the peripherals (a field of a HAL structure, a local variable) it is an ordinary memory word.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
#ifdef STM32H7xx  // the only one with peripherals that high (RCC, PWR, ADC3); its programs are linked below 0x40000000 (suite/build.py)
#define SIM_REG_END 0x5c002000u
#else
#define SIM_REG_END 0x50060000u
#endif
uint32_t simRegRead(uintptr_t address);
void simRegWrite(uintptr_t address, uint32_t value);
void simWaitTurn();  // time of one turn of a waiting loop
uint8_t simRegRead8(uintptr_t address);
void simRegWrite8(uintptr_t address, uint8_t value);
struct SimReg8 {  // a register read or written by its first byte only (data of the SPI)
  uint8_t v;
  operator uint8_t() const { return simRegRead8((uintptr_t)this); }
  uint8_t operator=(uint8_t x) { simRegWrite8((uintptr_t)this, x); return x; }
};
struct SimReg {
  uint32_t v;
  bool peripheral() const { const uintptr_t a = (uintptr_t)this; return a >= 0x40000000u && a < SIM_REG_END; }
  // a register of a peripheral that is not set yet (null pointer): on an STM32 the write is lost (the flash memory is there, locked)
  bool nowhere() const { const SimReg* volatile a = this; return (uintptr_t)a < 0x1000; }
  uint32_t get() const { return peripheral() ? simRegRead((uintptr_t)this) : nowhere() ? 0 : v; }
  void set(uint32_t x) { if (peripheral()) simRegWrite((uintptr_t)this, x); else if (!nowhere()) v = x; }
  SimReg() = default;
  SimReg(uint32_t x) : v(x) {}
  SimReg(const SimReg& o) : v(o.get()) {}
  operator uint32_t() const { return get(); }
  uint32_t operator=(uint32_t x) { set(x); return x; }
  uint32_t operator=(const SimReg& o) { const uint32_t x = o.get(); set(x); return x; }
  uint32_t operator|=(uint32_t x) { x |= get(); set(x); return x; }
  uint32_t operator&=(uint32_t x) { x &= get(); set(x); return x; }
  uint32_t operator^=(uint32_t x) { x ^= get(); set(x); return x; }
  uint32_t operator+=(uint32_t x) { x += get(); set(x); return x; }
  uint32_t operator-=(uint32_t x) { x = get() - x; set(x); return x; }
  uint32_t operator>>=(uint32_t n) { const uint32_t x = get() >> n; set(x); return x; }
  uint32_t operator<<=(uint32_t n) { const uint32_t x = get() << n; set(x); return x; }
  uint32_t operator++() { return *this += 1; }
  uint32_t operator--() { if (!peripheral()) simWaitTurn(); return *this -= 1; }
  uint32_t operator++(int) { const uint32_t x = get(); set(x + 1); return x; }
  uint32_t operator--(int) { if (!peripheral()) simWaitTurn(); const uint32_t x = get(); set(x - 1); return x; }
};
// The pointer to the registers in the handle of an ADC or of a timer. Address 0 can be read on an STM32: it holds the start of the program
// memory (the initial stack pointer), so a field read through a null pointer gives that value there and stops a PC. The
// library does it on the B-G431B-ESC1 (_driverSyncLowSide, adc_handle not set), without any harm; on F7 and H7 it does
// it with the handle of a timer (_adc_init, when no timer of the motor can start the ADC). In the same case with a 6PWM driver, F1, F4,
// G4 and L4 read on after the list of the six timers and take the numbers that follow (channels, PWM frequency) for pointers: low
// addresses too, as long as the frequency is below 65 kHz.
extern "C++" {  // the headers of ST include this file inside extern "C"
template <class T> struct SimPtr {
  T* p;
  SimPtr() = default;
  SimPtr(int) : p(nullptr) {}  // {0} in C
  SimPtr& operator=(T* x) { p = x; return *this; }
  T* get() const {
    const SimPtr* volatile self = this;  // volatile: the compiler may not suppose that it is not null
    return (uintptr_t)self < 0x10000 ? (T*)0x20008000u : p;
  }
  operator T*() const { return get(); }
  T* operator->() const { return get(); }
  explicit operator uint32_t() const { return (uint32_t)(uintptr_t)get(); }
};
}
#endif
