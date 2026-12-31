// The bare Cortex-M under the library (Arduino.h beside): reset, clock, pins in memory. The hardware functions of the
// library that touch registers are in the sketch (sketches/timing).
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>

HardwareSerial Serial;
SPIClass SPI;
TwoWire Wire;

extern void setup();
extern "C" {
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
void __libc_init_array();
void _init() {}
void Reset_Handler() {
  uint32_t* from = &_sidata;
  for (uint32_t* p = &_sdata; p < &_edata;) *p++ = *from++;
  for (uint32_t* p = &_sbss; p < &_ebss;) *p++ = 0;
  __libc_init_array();
  setup();
  __asm volatile("bkpt 0");
  for (;;) {}
}
__attribute__((section(".isr_vector"), used)) const void* const g_vectors[2] = {&_estack, reinterpret_cast<const void*>(Reset_Handler)};
void* _sbrk(int n) {
  extern char end;
  static char* top = &end;
  char* p = top;
  top += n;
  return p;
}
void _exit(int) { for (;;) {} }
}

// SysTick, as set by the core: 1 ms. The emulator gives the registers, and the milliseconds in place of its interrupt.
#define SYSTICK ((volatile uint32_t*)0xE000E010)
#define MILLIS (*(volatile uint32_t*)0x40000000)
extern "C" __attribute__((noinline)) uint32_t HAL_GetTick() { return MILLIS; }
static __attribute__((noinline)) uint32_t getCurrentMicros() {  // clock.c of the core
  (void)(SYSTICK[0] >> 16 & 1);
  uint32_t m = HAL_GetTick();
  const uint32_t tms = SYSTICK[1] + 1;
  volatile uint32_t u = tms - SYSTICK[2];
  if (SYSTICK[0] >> 16 & 1) {
    m = HAL_GetTick();
    u = tms - SYSTICK[2];
  }
  return m * 1000 + (u * 1000) / tms;
}
extern "C" uint32_t micros() { return getCurrentMicros(); }
extern "C" uint32_t millis() { return HAL_GetTick(); }
extern "C" void delay(uint32_t ms) { MILLIS = ms; }  // the emulator goes forward by this time at once
extern "C" void delayMicroseconds(uint32_t us) { const uint32_t t = micros(); while (micros() - t < us) {} }

// 16 pins per port, as the core: number of the pin -> name (port and bit) -> registers of the port
struct Port { volatile uint32_t CRL, CRH, IDR, ODR; };
static Port ports[4];
Port* GPIOPort[4] = {&ports[0], &ports[1], &ports[2], &ports[3]};
#define P4(n) n, n + 1, n + 2, n + 3
extern const uint32_t digitalPin[64] = {P4(0), P4(4), P4(8), P4(12), P4(16), P4(20), P4(24), P4(28), P4(32), P4(36), P4(40), P4(44), P4(48), P4(52), P4(56), P4(60)};
extern "C" __attribute__((noinline)) Port* get_GPIO_Port(uint32_t n) { return n < 4 ? GPIOPort[n] : nullptr; }
extern "C" int digitalRead(uint32_t pin) {
  if (pin >= 64) return 0;
  const uint32_t name = digitalPin[pin];
  return (get_GPIO_Port(name >> 4 & 0xF)->IDR & 1u << (name & 0xF)) != 0;
}
extern "C" void digitalWrite(uint32_t pin, uint32_t value) {
  if (pin >= 64) return;
  const uint32_t name = digitalPin[pin];
  get_GPIO_Port(name >> 4 & 0xF)->ODR = 1u << ((name & 0xF) + (value ? 0 : 16));  // one write, as to the register BSRR
}
extern "C" void pinMode(uint32_t, uint32_t) {}
void sim_pin(uint32_t pin, bool level) {
  volatile uint32_t& r = GPIOPort[pin >> 4]->IDR;
  r = level ? r | 1u << (pin & 0xF) : r & ~(1u << (pin & 0xF));
}
__attribute__((noinline)) uint32_t sim_cycles() { return *(volatile uint32_t*)0xE0001004; }  // DWT->CYCCNT

int analogRead(uint32_t) { return 512; }
void analogWrite(uint32_t, int) {}
unsigned long pulseIn(uint32_t, uint32_t, unsigned long) { return 0; }
void attachInterrupt(uint32_t, void (*)(), int) {}
void detachInterrupt(uint32_t) {}
size_t Print::print(double x, int digits) {
  char b[12];
  size_t n = print((long)x) + print('.');
  for (x = fabs(x - (long)x); digits > 0; digits--) x *= 10;
  return n + print(itoa((long)x, b, 10));
}
