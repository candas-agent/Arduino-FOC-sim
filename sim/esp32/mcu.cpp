// A simulated ESP32, ESP32-S3, ESP32-C3 or ESP32-C6: the library is compiled as for the board, its ESP32 files included, with the drivers of
// Espressif for the PWM peripherals (suite/esp32core.py), on the registers simulated here. docs/esp32.md says what is
// simulated and what is not.
//
//   time     the program runs at no cost, but for: the accesses to the registers, the readings of the clock, the entry and the
//            exit of an interrupt, the conversions of the ADC, the SPI. sim/hal.cpp moves the motor meanwhile
//   MCPWM    mcpwm.h, LEDC: ledc.h: what the registers written by the driver of Espressif make the pins do, instant by instant
//   ADC      the registers that the library drives itself (SENS_*), and analogRead(), the only way on the ESP32-C3 and C6
//   pins     levels, interrupts on edges
//   interrupts  one core, one priority: an interrupt waits for the end of the one before, and of a critical section
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <algorithm>
#include <cstdarg>
#include <cmath>
#include <map>
#include <set>
#if SOC_ADC_RTC_CTRL_SUPPORTED
#include "soc/sens_reg.h"
#endif
#include "soc/gpio_struct.h"
#include "soc/soc.h"
#include "esp_clk_tree.h"
#include "sim_registers.h"
#include "sim_truth.h"
#if defined(SIM_ESP32S3) || defined(SIM_ESP32C3)
#include "soc/system_struct.h"
system_dev_t SYSTEM;
#endif
extern "C" { gpio_dev_t GPIO; }  // written by the drivers, not looked at: the outputs are given by esp_rom_gpio_connect_out_signal()

double simTime();  // sim/hal.cpp
void simEvent(const char* kind, double value, const char* detail);
void sim_end();
static void unsupported(const char* what) { simEvent("mcu_unsupported", 0, what); }

// ---------------------------------------------------------------- time
// Not measured on a board: orders of size for a processor at 240 MHz. An interrupt goes through the common entry of FreeRTOS, the
// list of the handlers that share it, then the handler of the driver, before the function of the library
static const double ACCESS = 0.05e-6, ISR_ENTRY = 1.5e-6, ISR_EXIT = 0.7e-6, CLOCK_READ = 0.7e-6;
static const double HZ = 160e6;  // clock of the PWM peripherals: every edge falls on one of its ticks
static int64_t toH(double t) { return llround(t * HZ); }
static double toS(int64_t h) { return h / HZ; }
static double g_debt = 0;     // [s] time of the program that the simulation has not played yet
static double g_isr_time = 0;
static long g_isr_count = 0;
static bool g_in_isr = false;
static bool g_started = false;  // the constructors of the objects of the program run before: no time passes
static int g_critical = 0;
static long g_changes = 0;    // counts what can change the outputs
double simMcuTime() { return simTime(); }
double simIsrTime() { return g_isr_time; }
long simIsrCount() { return g_isr_count; }
extern "C" bool simInIsr(void) { return g_in_isr; }
static void serve();
// the program works for s seconds: the interrupts that come meanwhile make it longer
static void work(double s) {
  if (!g_started) return;
  g_debt += s;
  if (g_debt < 0.5e-6 && s > 0) return;
  while (g_debt > 1e-9) {  // less than that: the simulation can answer that it is already there
    const double t = simTime(), isr = g_isr_time, d = g_debt;
    g_debt = 0;
    simAdvance(d);
    if (!g_in_isr) g_debt = std::max(0.0, d - (simTime() - t - (g_isr_time - isr)));
  }
  g_debt = 0;
  serve();
}
static void settle() { work(0); }  // the simulation catches up with the program
static void waitUntil(double t) { settle(); if (g_started && t > simTime()) simAdvance(t - simTime()); }  // waits: the interrupts take nothing from it
extern "C" void simCritical(bool enter) {
  g_critical = std::max(0, g_critical + (enter ? 1 : -1));
  if (!g_critical) serve();
}
unsigned long micros() {
  if (g_in_isr || !simClockFree()) work(CLOCK_READ);  // in loop(), it takes no time
  settle();
  return (unsigned long)(uint64_t)(simTime() * 1e6 + 1e-6);
}
unsigned long millis() { return micros() / 1000; }
extern "C" void delay(uint32_t ms) {  // FreeRTOS: until the ms-th tick from now, one tick each millisecond
  settle();
  if (ms) waitUntil((std::floor(simTime() * 1e3 + 1e-6) + ms) * 1e-3);
}
extern "C" void delayMicroseconds(uint32_t us) { waitUntil(simTime() + us * 1e-6); }
extern "C" uint32_t esp_log_timestamp(void) { return (uint32_t)(simTime() * 1e3); }
extern "C" void simLog(const char* tag, const char* format, ...) {
  char b[300];
  va_list v;
  va_start(v, format);
  vsnprintf(b, sizeof b, format, v);
  va_end(v);
  Serial.print("E ("); Serial.print((long)(simTime() * 1e3)); Serial.print(") "); Serial.print(tag); Serial.print(": "); Serial.println(b);
}

extern "C" void periph_rcc_enter(void) { simCritical(true); }
extern "C" void periph_rcc_exit(void) { simCritical(false); }
extern "C" void __assert_func(const char* file, int line, const char* function, const char* what) {
  simLog("assert", "%s:%d %s: %s", file, line, function, what);
  simEvent("mcu_abort", line, what);  // the real one restarts
  sim_end();
  abort();
}
extern "C" void _esp_error_check_failed(esp_err_t, const char* file, int line, const char* function, const char* what) { __assert_func(file, line, function, what); }

// ---------------------------------------------------------------- pins
struct Route { int signal; bool invert; };
static std::map<int, Route> g_route;                    // pins given to an output of a peripheral
static std::map<int, bool> g_level;                     // the others: written by the program, or set by the world outside
extern "C" void esp_rom_gpio_connect_out_signal(uint32_t gpio, uint32_t signal, bool invert, bool) { settle(); g_route[gpio] = {(int)signal, invert}; g_changes++; }
extern "C" esp_err_t gpio_func_sel(gpio_num_t, uint32_t) { return ESP_OK; }
extern "C" esp_err_t gpio_output_disable(gpio_num_t gpio) { g_route.erase(gpio); g_changes++; return ESP_OK; }
extern "C" esp_err_t gpio_set_level(gpio_num_t gpio, uint32_t x) { digitalWrite(gpio, x); return ESP_OK; }
static uint64_t g_reserved = 0;
extern "C" uint64_t esp_gpio_reserve(uint64_t mask) { const uint64_t old = g_reserved; g_reserved |= mask; return old; }
extern "C" uint64_t esp_gpio_revoke(uint64_t mask) { const uint64_t old = g_reserved; g_reserved &= ~mask; return old; }
extern "C" bool esp_gpio_is_reserved(uint64_t mask) { return g_reserved & mask; }

// ---------------------------------------------------------------- interrupts
struct intr_handle_data_t { int source; volatile uint32_t* status; uint32_t mask; intr_handler_t f; void* arg; bool on; };
static std::vector<intr_handle_data_t*> g_irqs;
extern "C" esp_err_t esp_intr_alloc_intrstatus(int source, int flags, uint32_t status, uint32_t mask, intr_handler_t f, void* arg, intr_handle_t* out) {
  auto* x = new intr_handle_data_t{source, (volatile uint32_t*)(uintptr_t)status, mask, f, arg, !(flags & ESP_INTR_FLAG_INTRDISABLED)};
  g_irqs.push_back(x);
  if (out) *out = x;
  work(20e-6);
  return ESP_OK;
}
extern "C" esp_err_t esp_intr_alloc(int source, int flags, intr_handler_t f, void* arg, intr_handle_t* out) {
  static uint32_t none = 0;
  unsupported("interrupt without a status register");
  return esp_intr_alloc_intrstatus(source, flags, (uint32_t)(uintptr_t)&none, 1, f, arg, out);
}
extern "C" esp_err_t esp_intr_enable(intr_handle_t x) { if (!x) return ESP_ERR_INVALID_ARG; x->on = true; serve(); return ESP_OK; }
extern "C" esp_err_t esp_intr_disable(intr_handle_t x) { if (!x) return ESP_ERR_INVALID_ARG; x->on = false; return ESP_OK; }
extern "C" esp_err_t esp_intr_free(intr_handle_t x) { g_irqs.erase(std::find(g_irqs.begin(), g_irqs.end(), x)); delete x; return ESP_OK; }
struct PinIsr { void (*f)(); int mode; };
static std::map<int, PinIsr> g_pin_isr;
static std::set<int> g_pin_pending;
static long g_edges_lost = 0;
long simEdgesLost() { return g_edges_lost; }
static void serve() {
  int turns = 0;
  while (!g_in_isr && !g_critical) {
    intr_handle_data_t* irq = nullptr;
    if (g_pin_pending.empty()) {
      for (auto* x : g_irqs) if (x->on && *x->status & x->mask) { irq = x; break; }
      if (!irq) return;
    }
    if (++turns > 1000) { simEvent("mcu_irq_storm", 0, "the interrupts leave no time to the program"); sim_end(); }
    const double t = simTime(), debt = g_debt;
    g_debt = 0;
    g_in_isr = true;
    work(ISR_ENTRY);
    if (irq) { g_isr_count++; irq->f(irq->arg); }
    else {
      std::set<int> now;
      now.swap(g_pin_pending);
      for (int pin : now) if (g_pin_isr.count(pin)) g_pin_isr[pin].f();
    }
    work(ISR_EXIT);
    settle();
    g_in_isr = false;
    g_isr_time += simTime() - t;
    g_debt = debt;
  }
}

// ---------------------------------------------------------------- PWM peripherals
#ifdef SIM_LEDC
#include "ledc.h"
#else
#include "mcpwm.h"
#endif
static int g_touch = 0;
extern "C" void simRegistersBefore(volatile void*) { if (!g_touch++) { work(ACCESS); pwmBefore(); } }
extern "C" void simRegistersAfter(volatile void*) { if (!--g_touch) { pwmAfter(); g_changes++; } }
bool simPinDriven(int pin) { return g_route.count(pin); }
bool simPinHigh(int pin) {
  const auto it = g_route.find(pin);
  if (it != g_route.end()) return pwmLevel(it->second.signal, toH(simTime())) != it->second.invert;
  const auto l = g_level.find(pin);
  return l != g_level.end() && l->second;
}
double simPinNext() { const int64_t n = pwmNextEdge(toH(simTime())); return n == INT64_MAX ? 1e30 : toS(n); }
extern "C" esp_err_t esp_clk_tree_enable_src(soc_module_clk_t, bool) { return ESP_OK; }
extern "C" esp_err_t esp_clk_tree_src_get_freq_hz(soc_module_clk_t clock, esp_clk_tree_src_freq_precision_t, uint32_t* hz) {
  switch ((int)clock) {
#ifndef SIM_ESP32C6
    case SOC_MOD_CLK_APB: *hz = 80000000; break;
#endif
    case SOC_MOD_CLK_PLL_F160M: *hz = 160000000; break;
    case SOC_MOD_CLK_XTAL: *hz = 40000000; break;
#if SOC_LEDC_SUPPORT_REF_TICK
    case SOC_MOD_CLK_REF_TICK: *hz = 1000000; break;
#endif
    default: unsupported("clock that is not simulated"); return ESP_ERR_INVALID_ARG;
  }
  return ESP_OK;
}

// ---------------------------------------------------------------- pins, as the program sees them
struct SimEdge { int pin; bool high; };
static std::multimap<double, SimEdge> g_edges;
static bool readLevel(int pin) { const auto it = g_level.find(pin); return it != g_level.end() && it->second; }
static void setLevel(int pin, bool high) {
  const bool before = readLevel(pin);
  g_level[pin] = high;
  const auto it = g_pin_isr.find(pin);
  if (before == high || it == g_pin_isr.end() || !(it->second.mode & (high ? RISING : FALLING))) return;
  if (!g_pin_pending.insert(pin).second) g_edges_lost++;
}
void simPinAt(int pin, double t, bool high) { g_edges.insert({t, {pin, high}}); }
void simPin(int pin, bool high) { settle(); setLevel(pin, high); serve(); }
static void linkWritten(int pin, bool high);
extern "C" {
void pinMode(uint8_t pin, uint8_t) { work(0.5e-6); (void)pin; }
void digitalWrite(uint8_t pin, uint8_t v) {
  work(0.1e-6);
  settle();
  if (g_route.count(pin)) return;  // the pin belongs to a peripheral
  g_level[pin] = v != 0;
  g_changes++;
  linkWritten(pin, v != 0);
}
int digitalRead(uint8_t pin) { work(0.1e-6); settle(); return g_route.count(pin) ? simPinHigh(pin) : readLevel(pin); }
void attachInterrupt(uint8_t pin, void (*f)(void), int mode) {
  if (pin >= SOC_GPIO_PIN_COUNT) return;
  work(20e-6);
  g_pin_isr[pin] = {f, mode & 3};
}
void detachInterrupt(uint8_t pin) { g_pin_isr.erase(pin); g_pin_pending.erase(pin); }
}

// ---------------------------------------------------------------- ADC
// One conversion started by the program in the registers of the "RTC controller": 9 us as the library says it measured (12 us with
// analogRead()). The input is sampled first (SENS_SAR1_SAMPLE_CYCLE), then the 12 bits are found one after the other: here the
// voltage is that of 5.5 us after the start. Straight line from 0 to 3.3 V: the real one is bent, and stops near 3.1 V
#if SOC_ADC_RTC_CTRL_SUPPORTED
static const double ADC_TIME = 9e-6, ADC_SAMPLE = 5.5e-6, ANALOG_READ = 12e-6;
#ifdef SIM_ESP32S3
#define ADC1_START SENS_SAR_MEAS1_CTRL2_REG
#define ADC2_START SENS_SAR_MEAS2_CTRL2_REG
#define ADC1_READ SENS_SAR_READER1_CTRL_REG
#define ADC2_READ SENS_SAR_READER2_CTRL_REG
static const bool ADC_INVERTED = false;
static const int8_t ADC_PINS[20] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20};
#else
#define ADC1_START SENS_SAR_MEAS_START1_REG
#define ADC2_START SENS_SAR_MEAS_START2_REG
#define ADC1_READ SENS_SAR_READ_CTRL_REG
#define ADC2_READ SENS_SAR_READ_CTRL2_REG
static const bool ADC_INVERTED = true;  // the bits come out inverted, unless SENS_SAR1_DATA_INV
static const int8_t ADC_PINS[20] = {36, 37, 38, 39, 32, 33, 34, 35, -1, -1, 4, 0, 2, 15, 13, 12, 14, 27, 25, 26};
#endif
#else
// ESP32-C3, C6: the library calls analogRead(), which goes through the "digital controller". About 30 us for a call, measured on an ESP32-C3 by
// users of the library (community.simplefoc.com/t/7577); nobody gives it for the C6, whose driver does the same steps: taken equal. The
// calibration is written again first, the conversion comes last: 5 us for the 12 bits with its clock of 5 MHz
static const double ADC_LAST = 5e-6;
static double analogReadTime() { static const double s = sim_cfg("analog_read_us", 30) * 1e-6; return s; }  // not before main(): the scenario is not read yet
#ifdef SIM_ESP32C3
static const int8_t ADC_PINS[] = {0, 1, 2, 3, 4, 5};  // the last one on the ADC2
#else
static const int8_t ADC_PINS[] = {0, 1, 2, 3, 4, 5, 6};
#endif
#endif
std::vector<SimSample> sim_samples;
double (*sim_analog)(int, double) = nullptr;
static uint32_t sample(int pin, double t0, double t1) {
  waitUntil(t1);
  const double v = sim_analog && pin >= 0 ? sim_analog(pin, simTime()) : 0;
  if (sim_samples.size() >= 20000) sim_samples.erase(sim_samples.begin(), sim_samples.begin() + 10000);
  sim_samples.push_back({pin, t0, simTime(), v, g_in_isr});
  return (uint32_t)std::max(0.0, std::min(4095.0, std::floor(v / 3.3 * 4095 + 0.5)));
}
static std::map<uint32_t, uint32_t> g_regs;
#if SOC_ADC_RTC_CTRL_SUPPORTED
static struct { bool on = false; double start = 0; } g_adc[2];
extern "C" uint32_t simRegRead(uint32_t a) {
  work(ACCESS);
  const int n = a == ADC1_START ? 0 : a == ADC2_START ? 1 : -1;
  if (n >= 0 && g_adc[n].on) {  // the program waits for the end
    const double t0 = g_adc[n].start;
    g_adc[n].on = false;
    const uint32_t pads = g_regs[a] >> SENS_SAR1_EN_PAD_S & 0xfff;
    if (!pads || pads & (pads - 1)) unsupported("ADC conversion with no input, or several");
    uint32_t x = sample(pads ? ADC_PINS[10 * n + __builtin_ctz(pads)] : -1, t0, t0 + ADC_SAMPLE);
    waitUntil(t0 + ADC_TIME);
    const bool inverted = g_regs[n ? ADC2_READ : ADC1_READ] & (n ? SENS_SAR2_DATA_INV : SENS_SAR1_DATA_INV);
    if (inverted != ADC_INVERTED) x = 4095 - x;
    g_regs[a] = (g_regs[a] & ~0xffffu) | x | SENS_MEAS1_DONE_SAR;
  }
  return g_regs[a];
}
extern "C" void simRegWrite(uint32_t a, uint32_t v) {
  work(ACCESS);
  const int n = a == ADC1_START ? 0 : a == ADC2_START ? 1 : -1;
  if (n < 0) { g_regs[a] = v; return; }
  const uint32_t before = g_regs[a], ro = 0xffff | SENS_MEAS1_DONE_SAR;
  g_regs[a] = (v & ~ro) | (before & ro);
  if (v & ~before & SENS_MEAS1_START_SAR) {
    if (!(v & SENS_MEAS1_START_FORCE) || !(v & SENS_SAR1_EN_PAD_FORCE)) { unsupported("ADC started by the program while its controller is not in that mode: it never ends"); return; }
    settle();
    g_regs[a] &= ~ro;
    g_adc[n].on = true;
    g_adc[n].start = simTime();
  }
}
#else
extern "C" uint32_t simRegRead(uint32_t a) { work(ACCESS); return g_regs[a]; }
extern "C" void simRegWrite(uint32_t a, uint32_t v) { work(ACCESS); g_regs[a] = v; }
#endif
static int g_adc_bits = 12;
static uint16_t toBits(uint32_t x) { return g_adc_bits >= 12 ? x << (g_adc_bits - 12) : x >> (12 - g_adc_bits); }
extern "C" {
int8_t digitalPinToAnalogChannel(uint8_t pin) {
  for (int k = 0; k < (int)sizeof ADC_PINS; k++) if (ADC_PINS[k] == (int)pin) return k;
  return -1;
}
#if !SOC_ADC_RTC_CTRL_SUPPORTED
// As __analogRead() of the Arduino core and adc_oneshot_read() of Espressif: when the ADC is taken, or is not one that the driver accepts,
// it gives up and the program gets 0
uint16_t analogRead(uint8_t pin) {
  static bool taken = false;  // adc_lock_try_acquire()
  settle();
  const int channel = digitalPinToAnalogChannel(pin);
  if (channel < 0) return 0;
  if (channel >= SOC_ADC_CHANNEL_NUM(0)) {
    static bool said = false;
    if (!said) simLog("adc_oneshot", "adc_oneshot_new_unit(90): adc unit not supported");
    said = true;
    return 0;
  }
  if (taken) return 0;
  taken = true;
  const double t0 = simTime();
  simCritical(true);
  const uint32_t x = sample(pin, t0, t0 + analogReadTime() - ADC_LAST);
  waitUntil(t0 + analogReadTime());
  simCritical(false);  // the interrupts that waited are served here, before the ADC is given back
  taken = false;
  return toBits(x);
}
#else
uint16_t analogRead(uint8_t pin) {
  settle();
  const int channel = digitalPinToAnalogChannel(pin);
  if (channel < 0) return 0;
  // the driver of Espressif sets the registers for a conversion started by the program
  for (uint32_t a : {ADC1_START, ADC2_START}) g_regs[a] |= SENS_MEAS1_START_FORCE | SENS_SAR1_EN_PAD_FORCE;
  if (ADC_INVERTED) { g_regs[ADC1_READ] |= SENS_SAR1_DATA_INV; g_regs[ADC2_READ] |= SENS_SAR2_DATA_INV; }
  const double t0 = simTime();
  simCritical(true);  // as the driver of Espressif: the interrupts wait
  const uint32_t x = sample(pin, t0, t0 + ADC_SAMPLE + 2e-6);
  waitUntil(t0 + ANALOG_READ);
  simCritical(false);
  return toBits(x);
}
#endif
uint32_t analogReadMilliVolts(uint8_t pin) { return (uint32_t)(analogRead(pin) * 3300.0 / ((1 << g_adc_bits) - 1) + 0.5); }
void analogReadResolution(uint8_t bits) { g_adc_bits = bits; }
void analogSetAttenuation(adc_attenuation_t x) { if (x != ADC_11db) unsupported("ADC attenuation other than 11 dB"); }
void analogSetPinAttenuation(uint8_t, adc_attenuation_t x) { analogSetAttenuation(x); }
void analogWrite(uint8_t, int) { unsupported("analogWrite()"); }
unsigned long pulseIn(uint8_t pin, uint8_t state, unsigned long timeout) {
  settle();
  const double end = simTime() + timeout * 1e-6;
  auto wait = [&](bool level) { while (readLevel(pin) != level) { if (simTime() >= end) return false; waitUntil(simTime() + 0.5e-6); } return true; };
  if (!wait(!state) || !wait(state)) return 0;
  const double t = simTime();
  return wait(!state) ? (unsigned long)((simTime() - t) * 1e6 + 0.5) : 0;
}
}

// ---------------------------------------------------------------- SPI
uint16_t sim_spi_transfer16(uint16_t x, int bus = 0);
SPIClass SPI;
TwoWire Wire;  // its functions: sim/magnetic.h
SimI2cDevice* sim_i2c_device = nullptr;  // sim/arduino/Wire.h
uint16_t SPIClass::transfer16(uint16_t x) {
  settle();
  waitUntil(simTime() + 2e-6 + 16.0 / now.clock);  // the driver of the Arduino core around the 16 bits
  return sim_spi_transfer16(x);
}
uint8_t SPIClass::transfer(uint8_t) { unsupported("SPI transfer of 8 bits"); return 0; }

// ---------------------------------------------------------------- called by sim/hal.cpp, which moves the time
double simMcuNext() {
  const int64_t n = pwmNext();
  const double t = n == INT64_MAX ? 1e30 : toS(n);
  return g_edges.empty() ? t : std::min(t, g_edges.begin()->first);
}
void simMcuRun() {
  const double now = simTime() + 1e-12;
  pwmRun(toH(now));
  while (!g_edges.empty() && g_edges.begin()->first <= now) {
    const SimEdge e = g_edges.begin()->second;
    g_edges.erase(g_edges.begin());
    setLevel(e.pin, e.high);
  }
  serve();
}
void simMcuStart() { pwmStart(); g_started = true; }
#include "motor_link.h"
