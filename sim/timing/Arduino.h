// The part of the Arduino API that the library needs, for a program that runs on a bare Cortex-M (suite/timing.py), to
// count its cycles. micros() and digitalRead() do the same work as those of the STM32 Arduino core 2.7.1: the library
// calls them in every loop.
#pragma once
#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t byte;
typedef uint16_t word;
typedef bool boolean;
class __FlashStringHelper;
#define F(s) (reinterpret_cast<const __FlashStringHelper*>(s))
#define PROGMEM
#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define INPUT_PULLDOWN 3
#define CHANGE 1
#define FALLING 2
#define RISING 3
#define DEC 10
#define HEX 16
#define MSBFIRST 1
#define LSBFIRST 0
#define PI 3.1415926535897932384626433832795
#define A0 40
#define SDA 14
#define SCL 15
#ifndef min
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#endif
#define constrain(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))
#define sq(x) ((x) * (x))
#define bitRead(value, bit) (((value) >> (bit)) & 0x01)

class String {
 public:
  String(const char* c = "") : s(strdup(c)) {}
  String(const String& o) : s(strdup(o.s)) {}
  explicit String(int v) { char b[12]; s = strdup(itoa(v, b, 10)); }
  explicit String(long v) : String((int)v) {}
  explicit String(unsigned long v) : String((int)v) {}
  explicit String(float v, int = 2) : String((int)v) {}
  ~String() { free(s); }
  const char* c_str() const { return s; }
  String& operator+=(const String& o) { s = (char*)realloc(s, strlen(s) + strlen(o.s) + 1); strcat(s, o.s); return *this; }
 private:
  String& operator=(const String&);
  char* s;
};
class StringSumHelper : public String {
 public:
  StringSumHelper(const String& x) : String(x) {}
  StringSumHelper(const char* x) : String(x) {}
};
template <class T> StringSumHelper operator+(const StringSumHelper& a, const T& b) { StringSumHelper r(a); r += String(b); return r; }

class Print {
 public:
  virtual size_t write(uint8_t c) = 0;
  virtual size_t write(const uint8_t* x, size_t n) { for (size_t i = 0; i < n; i++) write(x[i]); return n; }
  size_t write(const char* x) { return print(x); }
  size_t print(const char* x) { return write(reinterpret_cast<const uint8_t*>(x), strlen(x)); }
  size_t print(const __FlashStringHelper* x) { return print(reinterpret_cast<const char*>(x)); }
  size_t print(const String& x) { return print(x.c_str()); }
  size_t print(char x) { return write((uint8_t)x); }
  size_t print(int x, int base = DEC) { return print((long)x, base); }
  size_t print(unsigned x, int base = DEC) { return print((unsigned long)x, base); }
  size_t print(long x, int base = DEC) { char b[34]; return print(itoa(x, b, base)); }
  size_t print(unsigned long x, int base = DEC) { char b[34]; return print(utoa(x, b, base)); }
  size_t print(double x, int digits = 2);
  size_t println() { return print("\r\n"); }
  template <class T> size_t println(T x) { size_t n = print(x); return n + println(); }
  template <class T> size_t println(T x, int d) { size_t n = print(x, d); return n + println(); }
};
class Stream : public Print {
 public:
  virtual int available() = 0;
  virtual int read() = 0;
  virtual int peek() = 0;
};
class HardwareSerial : public Stream {  // nothing is received, what is sent is dropped
 public:
  using Print::write;
  size_t write(uint8_t) override { return 1; }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void begin(unsigned long) {}
  explicit operator bool() const { return true; }
};
extern HardwareSerial Serial;

inline bool isDigit(int c) { return isdigit(c) != 0; }

extern "C" {
uint32_t micros();
uint32_t millis();
void delay(uint32_t ms);
void delayMicroseconds(uint32_t us);
int digitalRead(uint32_t pin);
void digitalWrite(uint32_t pin, uint32_t value);
void pinMode(uint32_t pin, uint32_t mode);
}
int analogRead(uint32_t pin);
void analogWrite(uint32_t pin, int value);
unsigned long pulseIn(uint32_t pin, uint32_t state, unsigned long timeout = 1000000);
inline uint32_t digitalPinToInterrupt(uint32_t pin) { return pin; }
void attachInterrupt(uint32_t pin, void (*isr)(), int mode);
void detachInterrupt(uint32_t pin);
static inline __attribute__((always_inline)) void noInterrupts() { __asm volatile("cpsid i" ::: "memory"); }
static inline __attribute__((always_inline)) void interrupts() { __asm volatile("cpsie i" ::: "memory"); }

// for the sketch: the level that digitalRead() finds, and the cycle counter of the processor
void sim_pin(uint32_t pin, bool level);
uint32_t sim_cycles();
