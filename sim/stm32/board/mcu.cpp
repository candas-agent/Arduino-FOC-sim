// A simulated STM32 (F103, F446, F746, G431, H723, H743 or L476) at the level of its registers: the drivers of ST (HAL), the STM32 Arduino core and
// the library run on it as they are. Every access to a register comes here (sim_reg.h). Written from the reference manuals
// RM0008 (F103) and RM0440 (G4), not from the library; F4, F7, L4 and H7 from RM0390, RM0385, RM0351 and RM0433 and the headers of ST;
// F0 and G0 from the headers and drivers of ST only.
//
//   timers  up and centre-aligned counting, prescaler, preload, repetition counter, update event, trigger output (reset,
//           enable, update, channel 4), channel 4 as a trigger of the ADC, gated slave, PWM outputs with their dead time
//   ADC     regular and injected sequences, sampling and conversion times, triggers from the timers, an injected sequence
//           interrupts a regular one, flags, calibration
//   DMA     transfers of the ADC results (G4), interrupts of the ADC and of the DMA
//
//   pins    levels, interrupts, inputs of the timers: io.h
//
// Not simulated: everything else is plain memory. What the code asks and this file does not know raises
// the event mcu_unsupported: a test never passes because a function is silently missing.
// Assumption: DIR and CNT of a centre-aligned timer can be written while it is stopped. RM0008 calls DIR read-only in this
// mode; the library writes it to choose the side of the PWM period that starts the ADC, and this works on real boards.
// Assumption: with UDIS set, an update that is due is lost, and the repetition counter starts again all the same. The manuals
// do not say it. Were it to wait instead, the ADC would change side for good each time the library writes a duty cycle at
// that instant, several times a second: this is not seen on boards.
#include <Arduino.h>
#ifdef STM32F1xx
#include "stm32f1xx_ll_adc.h"
#elif defined(STM32F4xx)
#include "stm32f4xx_ll_adc.h"
#elif defined(STM32F3xx)
#include "stm32f3xx_ll_adc.h"
#elif defined(STM32F7xx)
#include "stm32f7xx_ll_adc.h"
#elif defined(STM32L4xx)
#include "stm32l4xx_ll_adc.h"
#elif defined(STM32H7xx)
#include "stm32h7xx_ll_adc.h"
#elif defined(STM32F0xx)
#include "stm32f0xx_ll_adc.h"
#elif defined(STM32G0xx)
#include "stm32g0xx_ll_adc.h"
#else
#include "stm32g4xx_ll_adc.h"
#endif
// The ADC exists in two kinds: the one of F1, F4 and F7 (registers SR, CR1, CR2) and the one of L4, G4 and H7 (ISR, CR, CFGR)
#if defined(STM32F1xx) || defined(STM32F4xx) || defined(STM32F7xx)
#define ADC_OLD
#endif
#if defined(STM32F4xx) || defined(STM32F7xx)
#define ADC_F47
#endif
#if defined(STM32F0xx) || defined(STM32G0xx)
#define CORTEX_M0  // one ADC, with regular conversions only and its own registers; one interrupt for several lines
#endif
#ifdef GD32F1x0
#include "chip.h"  // sim/gd32: a GD32F130
#endif
#if defined(STM32F1xx) && !defined(GD32F1x0)
#define GPIO_F1  // the pins of the F1: no alternate functions
#endif
#if defined(CORTEX_M0) || defined(GD32F1x0)
#define EXTI_GROUPS  // three interrupts for all the lines
#endif
#include <algorithm>
#include <map>
#include <unordered_map>
#include <array>
#include <cmath>
#include <string>
#include <sys/mman.h>

double simTime();  // sim/hal.cpp
void simAdvance(double s);
bool simInAdvance();
bool simClockFree();  // in loop(), reading the clock takes no time
void simEvent(const char* kind, double value, const char* detail);
void sim_end();

std::vector<SimSample> sim_samples;
double (*sim_analog)(int, int, double) = nullptr;
double (*sim_opamp_pin)(PinName, double) = nullptr;
void (*sim_on_error)(const char*, int) = nullptr;
bool sim_adc_no_clock_ok = false;
static bool g_no_trigger = false;
void simStopAdcTrigger(bool on) { g_no_trigger = on; }

static void unsupported(const char* what) { simEvent("mcu_unsupported", 0, what); }

// ---------------------------------------------------------------- registers and time
typedef std::array<uint32_t, 256> Page;
static std::unordered_map<uint32_t, Page> g_mem;
static Page* g_page[(SIM_REG_END - 0x40000000u) >> 10];  // those of the peripherals, found at once
static uint32_t& at(uintptr_t a) {
  const uint32_t n = (uint32_t)(a >> 10), k = n - (0x40000000u >> 10);
  if (k >= sizeof g_page / sizeof *g_page) return g_mem[n][a >> 2 & 255];
  if (!g_page[k]) g_page[k] = &g_mem[n];
  return (*g_page[k])[a >> 2 & 255];
}
static uint32_t& raw(const SimReg& r) { return at((uintptr_t)&r); }  // the value itself, without any effect

// Time in half cycles of the system clock: every clock of the timers and of the ADC is a whole number of them
static double g_fsys = 8e6, g_t0 = 0;
static int64_t g_h0 = 0;
static double g_busy = 0;  // [s] the processor has worked until then: ahead of the simulation by a few register accesses
static int64_t toH(double t) { return g_h0 + llround((t - g_t0) * 2 * g_fsys); }
static double toS(int64_t h) { return g_t0 + (h - g_h0) / (2 * g_fsys); }
double simMcuTime() { return std::max(simTime(), g_busy); }
static int64_t nowH() { return toH(simMcuTime()); }
static bool g_model = false;  // the model itself is reading the registers through the code of ST
struct Model { bool was; Model() : was(g_model) { g_model = true; } ~Model() { g_model = was; } };

double simMcuNext();
static bool g_in_irq = false;
static void runEvents(int64_t now);
// Processor cycles of one register access with the instructions around it, and of the entry in an interrupt. Counted in
// the machine code of the interrupt of the ADC (Cortex-M4, -Os: 166 cycles until the first result is read on G431 and on F103,
// 294 and 270 in all). This matters: on G4 the interrupt comes at the first conversion of three, and reads all three
static const double ACCESS = 17, ENTRY = 24;
static bool g_free = false;  // micros() in loop(), see simClockFree()
static void spend(double cycles = ACCESS) {
  if (g_model || g_free) return;
  g_busy = simMcuTime() + cycles / g_fsys;
  if (g_in_irq) { runEvents(toH(g_busy)); return; }  // timers and ADC go on during an interrupt
  if (simInAdvance()) return;
  if (g_busy > simTime() + 0.5e-6 || simMcuNext() <= g_busy) simAdvance(g_busy - simTime());
  runEvents(nowH());  // one that falls in the last half cycle
}

// One turn of a waiting loop of the HAL (`while (n != 0) n--;`, n volatile): cycles of the instructions of a Cortex-M4 (ldr, cbnz, ldr,
// subs, str, b). The start of an ADC waits this way for its regulator, each time analogRead() is called
void simWaitTurn() {
  if (g_model) return;
  g_busy = simMcuTime() + 11 / g_fsys;
  if (g_in_irq || g_busy > simTime() + 0.5e-6) spend();
}

#ifdef STM32F4xx
#ifdef ADC123_COMMON
#define ADC_F47_COMMON ADC123_COMMON
#else
#define ADC_F47_COMMON ADC1_COMMON  // F411: one ADC
#endif
#elif defined(STM32F7xx)
#define ADC_F47_COMMON ADC123_COMMON
#endif
#if defined(STM32G4xx) || defined(STM32F3xx)
#define ADC_COMMON_REGS ADC12_COMMON
#define ADC_CLOCK_SOURCE RCC_PERIPHCLK_ADC12
#elif defined(STM32L4xx)
#define ADC_COMMON_REGS ADC123_COMMON
#define ADC_CLOCK_SOURCE RCC_PERIPHCLK_ADC
#elif defined(STM32H7xx)
#define ADC_COMMON_REGS ADC12_COMMON  // and ADC3_COMMON
#define ADC_CLOCK_SOURCE RCC_PERIPHCLK_ADC
#endif
// ---------------------------------------------------------------- clocks: computed by the code of ST from the registers
static long g_changes = 0;  // counts what can change the outputs of the timers: writes to registers, events
struct Clocks { double sys = 8e6, tim1 = 8e6, tim2 = 8e6, adc = 0, adc3 = 0; bool ok = false; };
static Clocks g_clk;
static const Clocks& clocks() {
  if (g_clk.ok) return g_clk;
  Model m;
  g_clk.ok = true;
  g_clk.sys = HAL_RCC_GetSysClockFreq();
#ifdef CORTEX_M0
  const double p1 = HAL_RCC_GetPCLK1Freq(), p2 = p1, h = HAL_RCC_GetHCLKFreq();  // one bus
#else
  const double p1 = HAL_RCC_GetPCLK1Freq(), p2 = HAL_RCC_GetPCLK2Freq(), h = HAL_RCC_GetHCLKFreq();
#endif
  g_clk.tim1 = p2 == h ? p2 : 2 * p2;  // timers on APB2 (TIM1, TIM8, TIM15...) and APB1
  g_clk.tim2 = p1 == h ? p1 : 2 * p1;
#ifdef STM32F1xx
  g_clk.adc = HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_ADC);
#elif defined(CORTEX_M0)
  switch (raw(ADC1->CFGR2) >> ADC_CFGR2_CKMODE_Pos & 3) {
    case 1: g_clk.adc = p1 / 2; break;
    case 2: g_clk.adc = p1 / 4; break;
#ifdef STM32G0xx
    case 3: g_clk.adc = p1; break;
    default: {
      static const int presc[16] = {1, 2, 4, 6, 8, 10, 12, 16, 32, 64, 128, 256, 1, 1, 1, 1};
      g_clk.adc = HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_ADC) / (double)presc[raw(ADC1_COMMON->CCR) >> ADC_CCR_PRESC_Pos & 15];
    }
#else
    default: g_clk.adc = 14e6;  // its own oscillator
#endif
  }
#elif defined(ADC_F47)
  g_clk.adc = p2 / (2 * ((raw(ADC_F47_COMMON->CCR) >> ADC_CCR_ADCPRE_Pos & 3) + 1));
#else
#ifdef STM32F3xx
  auto of = [&](uint32_t ccr, uint32_t source) {  // the divider of the PLL for the ADC is in the RCC
    const uint32_t mode = ccr >> ADC_CCR_CKMODE_Pos & 3;
    return mode ? h / (mode == 1 ? 1 : mode == 2 ? 2 : 4) : (double)HAL_RCCEx_GetPeriphCLKFreq(source);
  };
  g_clk.adc = of(raw(ADC12_COMMON->CCR), RCC_PERIPHCLK_ADC12);
#else
  static const int presc[16] = {1, 2, 4, 6, 8, 10, 12, 16, 32, 64, 128, 256, 1, 1, 1, 1};
  auto of = [&](uint32_t ccr) {
    const uint32_t mode = ccr >> ADC_CCR_CKMODE_Pos & 3;
    return mode ? h / (mode == 1 ? 1 : mode == 2 ? 2 : 4) : HAL_RCCEx_GetPeriphCLKFreq(ADC_CLOCK_SOURCE) / (double)presc[ccr >> ADC_CCR_PRESC_Pos & 15];
  };
  g_clk.adc = of(raw(ADC_COMMON_REGS->CCR));
#endif
#endif
#ifdef STM32H7xx
  // from revision V of the chip on, a divider by 2 that no register shows (see ADC_ConfigureBoostMode() of ST). Assumption: also
  // on ADC3 of the STM32H72x and H73x, where the documents seen do not say it
  g_clk.adc /= 2;
  g_clk.adc3 = of(raw(ADC3_COMMON->CCR)) / 2;
#elif defined(ADC345_COMMON)
  g_clk.adc3 = of(raw(ADC345_COMMON->CCR));
#elif defined(STM32F3xx)
  g_clk.adc3 = of(raw(ADC34_COMMON->CCR), RCC_PERIPHCLK_ADC34);
#else
  g_clk.adc3 = g_clk.adc;
#endif
  return g_clk;
}
static int64_t halfCycles(double f) { return f > 0 ? llround(2 * g_clk.sys / f) : 0; }
double simAdcClock(int n) { return n >= 3 ? clocks().adc3 : clocks().adc; }
double simTimerClock(TIM_TypeDef* t) { return getTimerClkSrc(t) == 2 ? clocks().tim1 : clocks().tim2; }

// ---------------------------------------------------------------- timers
static void trigger(TIM_TypeDef* t, bool cc4 = false);  // a pulse on the trigger output, or on the line of channel 4
struct Timer {
  TIM_TypeDef* t;
  bool rcr;             // has a repetition counter
  bool wide;            // 32-bit counter, else 16
  int64_t pos = 0;      // centre-aligned: 0..ARR up, then ARR..2 ARR down; else the counter
  int64_t h = 0;        // instant of pos
  uint32_t psc = 0, arr = 0xffff, rep = 0, ccr[4] = {0, 0, 0, 0};  // values in use (behind the preload)
  uint32_t before[4] = {0, 0, 0, 0};  // those of the duty cycles until the instant `loaded`: a dead time can span it
  int64_t loaded = 0;
  bool running = false;
  bool was_down = false;  // DIR of a stopped timer: that of its last count, whatever is written in CNT
  uint32_t& r(const SimReg& x) const { return raw(x); }
  bool centre() const { return raw(t->CR1) & TIM_CR1_CMS; }
  int64_t period() const { return centre() ? 2 * (int64_t)arr : (int64_t)arr + 1; }
  mutable int64_t clock = 0;  // [half cycles] of its clock
  mutable double of_sys = 0, of1 = 0, of2 = 0;  // the clocks it was computed from
  int64_t tick() const {
    const Clocks& c = clocks();
    if (!clock || of_sys != c.sys || of1 != c.tim1 || of2 != c.tim2) { of_sys = c.sys; of1 = c.tim1; of2 = c.tim2; clock = halfCycles(simTimerClock(t)); }
    return (psc + 1) * clock;
  }
  int cc4() const {  // is channel 4 connected to the ADC: 1 through the trigger output (OC4REF), 2 by its own line
    return ((raw(t->CR2) & TIM_CR2_MMS) == LL_TIM_TRGO_OC4REF ? 1 : 0) | (raw(t->CCER) & TIM_CCER_CC4E && ocm(3) >> 4 & 7 ? 2 : 0);
  }
  int64_t rise() const {  // [ticks from pos] next rising edge of channel 4 before the end of the count, without the end itself
    if (!cc4()) return INT64_MAX;
    const int64_t c = ccr[3], to = centre() && pos < arr ? arr : period();
    for (int64_t p : {c, 2 * (int64_t)arr - c}) if (p > pos && p < to && ref(3, p) && !ref(3, p - 1)) return p - pos;
    return INT64_MAX;
  }
  void compare() {  // a rising edge of channel 4: both ways to the ADC
    if (cc4() & 1) trigger(t);
    if (cc4() & 2) trigger(t, true);
  }
  void event() {
    const int64_t r = rise();
    if (r == INT64_MAX) { boundary(); return; }
    h += r * tick(); pos += r;
    compare();
  }
  void sync(int64_t now) {  // no over/underflow between h and now: they are events
    if (!running) { h = now; return; }
    if (now >= next()) simEvent("mcu_model_fault", 0, "fault of the simulator: an update of a timer was missed");
    const int64_t n = (now - h) / tick();
    pos += n; h += n * tick();
  }
  int64_t next() const {  // the next over/underflow, or edge of channel 4 that the ADC may wait for
    if (!running || !arr) return INT64_MAX;
    const int64_t r = rise();
    if (r != INT64_MAX) return h + r * tick();
    const int64_t to = centre() && pos < arr ? arr : period();
    return h + (to - pos) * tick();
  }
  uint32_t cnt(int64_t p) const { return centre() && p > arr ? 2 * arr - p : p; }
  static uint32_t& ccrReg(TIM_TypeDef* t, int k) { return raw(k == 0 ? t->CCR1 : k == 1 ? t->CCR2 : k == 2 ? t->CCR3 : t->CCR4); }
  uint32_t ocm(int k) const { return (k < 2 ? raw(t->CCMR1) : raw(t->CCMR2)) >> (k & 1 ? 8 : 0); }
  void load(bool all) {  // all: at an update; else what has no preload
    const uint32_t cr1 = raw(t->CR1);
    if (all) psc = raw(t->PSC);
    if (all || !(cr1 & TIM_CR1_ARPE)) arr = raw(t->ARR);
    for (int k = 0; k < 4; k++) if ((all || !(ocm(k) & TIM_CCMR1_OC1PE)) && ccr[k] != ccrReg(t, k)) {
      if (loaded != h) { std::copy(ccr, ccr + 4, before); loaded = h; }
      ccr[k] = ccrReg(t, k);
    }
  }
  void update(bool by_ug) {
    const uint32_t cr1 = raw(t->CR1);
    rep = rcr ? raw(t->RCR) : 0;
    if (cr1 & TIM_CR1_UDIS) return;
    load(true);
    if (!(by_ug && (cr1 & TIM_CR1_URS))) raw(t->SR) |= TIM_SR_UIF;
    const uint32_t mms = raw(t->CR2) & TIM_CR2_MMS;
    if (mms == LL_TIM_TRGO_UPDATE || (by_ug && mms == LL_TIM_TRGO_RESET)) trigger(t);
  }
  void boundary() {  // over/underflow
    h = next();
    const bool over = centre() && pos < arr;
    const bool before = cc4() && ref(3, (over ? arr : period()) - 1);
    if (rep) { rep--; pos = over ? arr : 0; }
    else { update(false); pos = over ? arr : 0; }  // the counter takes the new auto-reload value
    if (cc4() && !before && ref(3, pos)) compare();
  }
  bool ref(int k, int64_t p) const { return ref(k, p, ccr[k]); }
  bool ref(int k, int64_t p, uint32_t x) const {  // x: compare value
    const uint32_t m = ocm(k) >> 4 & 7;
    const uint32_t c = cnt(p);
    const bool pwm = x && (centre() && p > arr ? c <= x : c < x);
    return m == 6 ? pwm : m == 7 ? !pwm : m == 5;
  }
};
static std::map<uintptr_t, Timer> g_tim;
static Timer* timer(uintptr_t a) { auto it = g_tim.find(a & ~1023u); return it == g_tim.end() ? nullptr : &it->second; }
static int timNumber(const TIM_TypeDef* t) {
  return t == TIM1 ? 1 : t == TIM2 ? 2 : t == TIM3 ? 3 :
#ifdef TIM4
         t == TIM4 ? 4 :
#endif
#ifdef TIM5
         t == TIM5 ? 5 :
#endif
#ifdef TIM8
         t == TIM8 ? 8 :
#endif
#ifdef TIM20
         t == TIM20 ? 20 :
#endif
         0;
}
// which timer is behind the internal trigger selected in a slave: table "TIMx internal trigger connection" of RM0008 (F1),
// RM0390 (F4), RM0385 (F7), RM0351 (L4), RM0433 (H7), RM0440 (G4)
static int triggerSource(int slave, uint32_t smcr) {
#ifndef STM32G4xx
#ifdef CORTEX_M0  // TIM14, TIM15 and TIM17 are not simulated
  static const std::map<int, std::array<int, 4>> tab = {{1, {15, 2, 3, 17}}, {2, {1, 15, 3, 14}}, {3, {1, 2, 15, 14}}};
#else
#ifdef ADC_OLD
  const int x = 5;
#else
  const int x = 15;
#endif
  static const std::map<int, std::array<int, 4>> tab = {{1, {x, 2, 3, 4}}, {2, {1, 8, 3, 4}}, {3, {1, 2, x, 4}}, {4, {1, 2, 3, 8}},
                                                        {5, {2, 3, 4, 8}}, {8, {1, 2, 4, 5}}};
#endif
  const uint32_t ts = smcr >> 4 & 7;
  return ts < 4 && tab.count(slave) ? tab.at(slave)[ts] : 0;
#else
  static const int tab[12] = {1, 2, 3, 4, 0, 0, 0, 0, 5, 8, 15, 16};
  const uint32_t ts = (smcr >> 4 & 7) | (smcr >> 20 & 3) << 3;
  return ts < 12 ? tab[ts] : 0;
#endif
}
static void gates(int64_t now) {  // starts and stops the counters
  for (auto& x : g_tim) {
    Timer& T = x.second;
    bool run = raw(T.t->CR1) & TIM_CR1_CEN;
    const uint32_t smcr = raw(T.t->SMCR), sms = smcr & TIM_SMCR_SMS;
    if (run && sms) {
      if (sms == TIM_ENCODERMODE_TI12) run = false;  // counts the edges of its inputs, not its clock (io.h)
      else if (sms != TIM_SLAVEMODE_RESET) {
      if (sms != LL_TIM_SLAVEMODE_GATED) unsupported("slave mode of a timer other than gated, reset or encoder on both inputs");
      const int from = triggerSource(timNumber(T.t), smcr);
      bool high = false;
      for (auto& y : g_tim)
        if (timNumber(y.second.t) == from) high = (raw(y.second.t->CR2) & TIM_CR2_MMS) == LL_TIM_TRGO_ENABLE && (raw(y.second.t->CR1) & TIM_CR1_CEN);
      run = high;
      }
    }
    if (run != T.running) { T.sync(now); T.was_down = T.centre() && T.pos >= T.arr; T.running = run; T.h = now; }
  }
}
static bool timClock(const TIM_TypeDef* t);
static void breakWritten(uintptr_t a, int64_t now);  // protect.h
static void breakCheck();
static void timWrite(Timer& T, uintptr_t a, uint32_t v, int64_t now) {
  TIM_TypeDef* t = T.t;
  if (!timClock(t)) { simEvent("mcu_no_clock", timNumber(t), "write to a timer whose clock is off: lost"); return; }
  T.sync(now);
  if (!T.wide && (a == (uintptr_t)&t->CNT || a == (uintptr_t)&t->ARR || a == (uintptr_t)&t->PSC || (a >= (uintptr_t)&t->CCR1 && a <= (uintptr_t)&t->CCR4))) v &= 0xffff;
  if (a == (uintptr_t)&t->EGR) {
    if (v & TIM_EGR_UG) { T.pos = 0; T.was_down = false; T.h = now; T.update(true); }
    return;
  }
  if (a == (uintptr_t)&t->SR) { at(a) &= v; breakCheck(); return; }
  if (a == (uintptr_t)&t->CNT) {
    const bool down = T.centre() && (T.running ? T.pos >= T.arr : T.was_down);
    if (v > T.arr) unsupported("count written above the auto-reload value");  // a real one goes on up to 65535
    if (v > T.arr) v = T.arr;
    T.pos = down && v ? 2 * (int64_t)T.arr - v : v;
    T.h = now;
    return;
  }
  if (a == (uintptr_t)&t->CR1) {
    const uint32_t old = at(a);
    const int64_t c = T.cnt(T.pos);
    at(a) = v;
    if ((v & TIM_CR1_CMS) && !(old & TIM_CR1_CMS)) { T.pos = c; T.was_down = false; }  // DIR cannot be written in centre-aligned mode, even stopped
    else if (!(v & TIM_CR1_CMS)) { T.pos = c; if (v & TIM_CR1_DIR) unsupported("down-counting timer"); }
    if ((v & TIM_CR1_CEN) && (raw(t->DIER) & 0xff)) unsupported("interrupt of a timer");
    gates(now);
    return;
  }
  at(a) = v;
  if (a == (uintptr_t)&t->CR2) {
    if ((v & TIM_CR2_MMS) > LL_TIM_TRGO_UPDATE && (v & TIM_CR2_MMS) != LL_TIM_TRGO_OC4REF) unsupported("trigger output of a timer other than reset, enable, update, channel 4");
    gates(now);
  }
  if (a == (uintptr_t)&t->SMCR) gates(now);
  breakWritten(a, now);
  if (a == (uintptr_t)&t->RCR) return;  // taken at the next update
  T.load(false);
}
static uint32_t timRead(Timer& T, uintptr_t a, int64_t now) {
  T.sync(now);
  if (a == (uintptr_t)&T.t->CNT) return T.cnt(T.pos);
  if (a == (uintptr_t)&T.t->CR1 && T.centre()) return (at(a) & ~TIM_CR1_DIR) | ((T.running ? T.pos >= T.arr : T.was_down) ? TIM_CR1_DIR : 0);
  if (a == (uintptr_t)&T.t->EGR) return 0;
  return at(a);
}

// ---------------------------------------------------------------- pins
static std::map<int, const PinMap*> g_pin_tim;  // pin without its ALT bits -> the timer output connected to it
#ifdef GD32F1x0
// the alternate function in the registers of the pin says which timer drives it (the core does not always write the one it was asked for)
static void pinWired(PinName pin, bool af, int n) {
  g_pin_tim.erase(pin);
  if (!af) return;
  const int k = n == 9 ? 8 : n == 11 ? 9 : n;  // the core numbers its functions without holes
  for (const PinMap* m = gdTimMap(); m->pin != NC; m++)
    if (m->pin == pin && (int)STM_PIN_AFNUM(m->function) == k && timer((uintptr_t)m->peripheral)) { g_pin_tim[pin] = m; return; }
}
#else
// the library connects a pin to a timer with pinmap_pinout() of the core: seen on the way (linker option --wrap, suite/build.py)
extern "C" void __real_pinmap_pinout(PinName pin, const PinMap* map);
extern "C" void __wrap_pinmap_pinout(PinName pin, const PinMap* map) {
  __real_pinmap_pinout(pin, map);
  g_pin_tim.erase(pin & ~ALTX_MASK);
  if (map == PinMap_TIM)
    for (const PinMap* m = map; m->pin != NC; m++) if (m->pin == pin) { g_pin_tim[pin & ~ALTX_MASK] = m; return; }
}
#endif
TIM_TypeDef* simPinTimer(PinName pin) {
  auto it = g_pin_tim.find(pin & ~ALTX_MASK);
  return it == g_pin_tim.end() ? nullptr : (TIM_TypeDef*)it->second->peripheral;
}
PinName simAdcPin(int adc, int channel) {
#ifdef GD32F1x0
  const PinMap* m = gdAdcMap();
#else
  const PinMap* m = PinMap_ADC;
#endif
  const ADC_TypeDef* a = nullptr;
  switch (adc) {
    case 1: a = ADC1; break;
#ifdef ADC2
    case 2: a = ADC2; break;
#endif
#ifdef ADC3
    case 3: a = ADC3; break;
#endif
#ifdef ADC4
    case 4: a = ADC4; break;
#endif
#ifdef ADC5
    case 5: a = ADC5; break;
#endif
  }
  for (; m->pin != NC; m++)
    if (m->peripheral == a && (int)STM_PIN_CHANNEL(m->function) == channel) return (PinName)(m->pin & ~ALTX_MASK);
  return NC;
}
// a / b and its rest for b > 0, rounded down; most values fit in 32 bits, where the division is much shorter
static int64_t floorDiv(int64_t a, int64_t b) {
  if (a == (int32_t)a && b == (int32_t)b) { const int32_t q = (int32_t)a / (int32_t)b; return q - ((int32_t)a % (int32_t)b < 0); }
  return a / b - (a % b < 0);
}
static int64_t floorMod(int64_t a, int64_t b) { return a - floorDiv(a, b) * b; }
static int64_t deadTime(const Timer& T) {  // [half cycles]
  const uint32_t g = raw(T.t->BDTR) & TIM_BDTR_DTG, ckd = raw(T.t->CR1) >> 8 & 3;
  const int64_t n = g < 128 ? g : g < 192 ? (64 + (g & 63)) * 2 : g < 224 ? (32 + (g & 31)) * 8 : (32 + (g & 31)) * 16;
  T.tick();  // brings its clock up to date
  return n * (1 << ckd) * T.clock;
}
bool simPinHigh(PinName pin, double time) {
  auto it = g_pin_tim.find(pin & ~ALTX_MASK);
  if (it == g_pin_tim.end()) return false;
  const TIM_TypeDef* t = (TIM_TypeDef*)it->second->peripheral;
  const Timer& T = *timer((uintptr_t)t);
  const int k = STM_PIN_CHANNEL(it->second->function) - 1;
  const bool n = STM_PIN_INVERTED(it->second->function);
  const uint32_t e = raw(t->CCER) >> 4 * k;
  if (T.rcr && !(raw(t->BDTR) & TIM_BDTR_MOE)) return false;  // off, held low by the board
  if (!(e & (n ? 4 : 1))) return false;
  const int64_t h = toH(time);
  auto ref = [&](int64_t x) {
    const int64_t p = T.pos + (T.running ? floorDiv(x - T.h, T.tick()) : 0);
    return T.ref(k, floorMod(p, std::max<int64_t>(1, T.period())), x < T.loaded ? T.before[k] : T.ccr[k]);
  };
  bool on = ref(h);
  if ((e & 5) == 5) {  // complementary outputs: each switches on later by the dead time
    const int64_t d = deadTime(T);
    on = n ? !on && !ref(h - d) : on && ref(h - d);
  }
  return on != (bool)(e & (n ? 8 : 2));
}

#include "io.h"
#include "bus.h"
#include "protect.h"

// ---------------------------------------------------------------- interrupts
static std::map<int, uint32_t> g_prio;   // priority given by the program: a lower number interrupts a higher one
static uint32_t g_running = 256;         // that of the running code; 256: no interrupt
static std::map<int, long> g_irqs;       // enabled -> number served
static bool g_primask = false;
long simIrqCount(int irq) { return g_irqs.count(irq) ? g_irqs[irq] : 0; }
extern "C" {
void __disable_irq(void) { g_primask = true; }
void __enable_irq(void) { g_primask = false; serve(); }
uint32_t __get_PRIMASK(void) { return g_primask; }
void __set_PRIMASK(uint32_t x) { g_primask = x; serve(); }
void HAL_NVIC_SetPriority(IRQn_Type n, uint32_t preempt, uint32_t) { g_prio[n] = preempt; }
void HAL_NVIC_EnableIRQ(IRQn_Type n) { g_irqs.emplace(n, 0); }
void HAL_NVIC_DisableIRQ(IRQn_Type n) { g_irqs.erase(n); }
#ifdef GD32F1x0
}
void simNvic(int what, int irq, uint32_t v) {  // sim/gd32/board/core_cm3.h
  if (what == 0) g_prio[irq] = v; else if (what == 1) { g_irqs.emplace(irq, 0); if (!g_model) serve(); } else g_irqs.erase(irq);
}
// GD_PIN_AF_GET() of the core also takes the channel of the timer or of the ADC: any other than channel 0 gives a number past the
// end of its table. What the processor reads there depends on the program; here: not the right one
extern const int GD_GPIO_AF[];
uint32_t simAlternate(int pin, uint32_t af, uint32_t mode) {
  if (af < 8) return GD_GPIO_AF[af];
  if (mode == 2) simEvent("mcu_wrong_alternate", pin, "the core reads the alternate function of this PWM pin after the end of its table: unknown value");
  return 0;
}
// Code after the first 32 KB of flash runs several times slower. get_adc_value() of the core takes 0.6 ms on a GD32F130 board: its
// result is right only since the conversion ends before it is read. Here this wait stands for that time
void simSlowFlash() { spend(5e-6 * g_fsys); }
extern "C" {
#endif
void HAL_NVIC_ClearPendingIRQ(IRQn_Type) {}  // an interrupt waits here as long as its flag is set
#if defined(ADC_F47) || defined(STM32H7xx)
__attribute__((weak)) void ADC_IRQHandler(void) { unsupported("interrupt of the ADC without a handler"); g_irqs.erase(ADC_IRQn); }
#elif defined(CORTEX_M0)
__attribute__((weak)) void ADC1_COMP_IRQHandler(void) { unsupported("interrupt of the ADC without a handler"); g_irqs.erase(ADC1_COMP_IRQn); }
#else
__attribute__((weak)) void ADC1_2_IRQHandler(void) { unsupported("interrupt of the ADC without a handler"); g_irqs.erase(ADC1_2_IRQn); }
#endif
#if defined(ADC3) && !defined(ADC_F47)
__attribute__((weak)) void ADC3_IRQHandler(void) { unsupported("interrupt of the ADC without a handler"); g_irqs.erase(ADC3_IRQn); }
#endif
#ifdef ADC4
__attribute__((weak)) void ADC4_IRQHandler(void) { unsupported("interrupt of the ADC without a handler"); g_irqs.erase(ADC4_IRQn); }
#endif
#ifdef ADC5
__attribute__((weak)) void ADC5_IRQHandler(void) { unsupported("interrupt of the ADC without a handler"); g_irqs.erase(ADC5_IRQn); }
#endif
#ifdef STM32G4xx
__attribute__((weak)) void DMA1_Channel1_IRQHandler(void) { unsupported("interrupt of the DMA without a handler"); g_irqs.erase(DMA1_Channel1_IRQn); }
__attribute__((weak)) void DMA1_Channel2_IRQHandler(void) { unsupported("interrupt of the DMA without a handler"); g_irqs.erase(DMA1_Channel2_IRQn); }
#endif
}

static int adcIrq(int n) {  // the interrupt of each ADC
#ifdef ADC_F47
  return ADC_IRQn;
#else
#ifdef ADC3
  if (n == 3) return ADC3_IRQn;
#endif
#ifdef ADC4
  if (n == 4) return ADC4_IRQn;
#endif
#ifdef ADC5
  if (n == 5) return ADC5_IRQn;
#endif
#ifdef STM32H7xx
  return ADC_IRQn;
#elif defined(CORTEX_M0)
  return ADC1_COMP_IRQn;
#else
  return ADC1_2_IRQn;
#endif
#endif
}

// ---------------------------------------------------------------- op-amps (G4): what they give to the ADC
#ifdef STM32G4xx
// RM0440: inputs VINP0..3 and VINM0, output pin, channel of the ADC behind the output pin and internal channel. NC with VINP3: DAC
struct Opamp { OPAMP_TypeDef* o; PinName p[4], m0; int adc_pin, ch_pin, adc_in, ch_in; };
static const Opamp OPAMPS[3] = {{OPAMP1, {PA_1, PA_3, PA_7, NC}, PA_3, 1, 3, 1, 13},
                                {OPAMP2, {PA_7, PB_14, PB_0, PD_14}, PA_5, 2, 3, 2, 16},
                                {OPAMP3, {PB_0, PB_13, PA_1, NC}, PB_2, 1, 12, 2, 18}};
static double opampOut(const Opamp& x, double t) {
  const uint32_t c = raw(x.o->CSR);
  if (c & (OPAMP_CSR_FORCEVP | OPAMP_CSR_CALON)) unsupported("calibration of an op-amp");
  if (raw(x.o->TCMR) & (OPAMP_TCMR_T1CMEN | OPAMP_TCMR_T8CMEN)) unsupported("inputs of an op-amp switched by a timer");
  const PinName pin = x.p[(c & OPAMP_CSR_VPSEL) >> OPAMP_CSR_VPSEL_Pos];
  if (pin == NC) unsupported("op-amp behind the DAC");
  const double plus = pin == NC ? 0 : sim_opamp_pin(pin, t);
  const uint32_t mode = (c & OPAMP_CSR_VMSEL) >> OPAMP_CSR_VMSEL_Pos, g = (c & OPAMP_CSR_PGGAIN) >> OPAMP_CSR_PGGAIN_Pos;
  double out = plus;  // 3: follower
  if (mode < 2) unsupported("op-amp with its feedback outside the processor");
  if (mode == 2) {
    if ((g & 7) > 5) unsupported("gain of an op-amp");
    const double gain = 2 << (g & 7);
    // the resistors of the gain end at the ground, or at the pin VINM0 (bit 3)
    out = gain * plus - (g & 8 ? (gain - 1) * sim_opamp_pin(x.m0, t) : 0);
  }
  return std::max(0.0, std::min(3.3, out));
}
#endif
static double adcInput(int adc, int channel, double t) {
#ifdef STM32G4xx
  if (sim_opamp_pin)
    for (const Opamp& x : OPAMPS) {
      const uint32_t c = raw(x.o->CSR);
      const bool on = c & OPAMP_CSR_OPAMPxEN, inside = c & OPAMP_CSR_OPAMPINTEN;  // inside: the output leaves its pin for the ADC
      if (adc == x.adc_in && channel == x.ch_in) return on && inside ? opampOut(x, t) : 0;
      if (adc == x.adc_pin && channel == x.ch_pin && on && !inside) return opampOut(x, t);
    }
#endif
  return sim_analog ? sim_analog(adc, channel, t) : 0;
}

// ---------------------------------------------------------------- ADC
#ifdef STM32G4xx
static bool dmaTake(int adc);
#endif
static bool adcClock(int n);
struct Adc {
  ADC_TypeDef* a;
  int n;  // ADC1 = 1
  enum { NONE, REGULAR, INJECTED };
  int cur = NONE;
  bool reg = false, inj = false;  // a sequence is running
  int ireg = 0, iinj = 0;
  bool sampled = false;
  int64_t start = 0, t1 = 0, t2 = 0, cal = INT64_MAX;
  double v = 0;

#ifdef CORTEX_M0
  // the channels of CHSELR in the order of their numbers, or (G0, CHSELRMOD) up to eight of them, 4 bits each, 15: end
  std::vector<int> list() const {
    const uint32_t s = raw(a->CHSELR), c = raw(a->CFGR1);
    std::vector<int> l;
#ifdef ADC_CFGR1_CHSELRMOD
    if (c & ADC_CFGR1_CHSELRMOD) { for (int k = 0; k < 8 && (s >> 4 * k & 15) != 15; k++) l.push_back(s >> 4 * k & 15); return l; }
#endif
    for (int k = 0; k < 19; k++) if (s >> k & 1) l.push_back(k);
    if (c & ADC_CFGR1_SCANDIR) std::reverse(l.begin(), l.end());
    return l;
  }
  int count(int) const { return std::max<int>(1, list().size()); }
  int channel(int, int i) const { const auto l = list(); return i < (int)l.size() ? l[i] : 31; }
#else
  int count(int g) const {
#ifdef ADC_OLD
    if (!(raw(a->CR1) & ADC_CR1_SCAN)) return 1;
    return 1 + (g == REGULAR ? raw(a->SQR1) >> 20 & 15 : raw(a->JSQR) >> 20 & 3);
#else
    return 1 + (g == REGULAR ? raw(a->SQR1) & 15 : raw(a->JSQR) & 3);
#endif
  }
  int channel(int g, int i) const {
#ifdef ADC_OLD
    if (g == INJECTED) return raw(a->JSQR) >> 5 * (3 - (int)(raw(a->JSQR) >> 20 & 3) + i) & 31;  // the last ones of JSQ1..4
    return i < 6 ? raw(a->SQR3) >> 5 * i & 31 : i < 12 ? raw(a->SQR2) >> 5 * (i - 6) & 31 : raw(a->SQR1) >> 5 * (i - 12) & 31;
#else
    if (g == INJECTED) return raw(a->JSQR) >> (ADC_JSQR_JSQ1_Pos + 6 * i) & 31;
    i++;
    return (i < 5 ? raw(a->SQR1) : i < 10 ? raw(a->SQR2) : i < 15 ? raw(a->SQR3) : raw(a->SQR4)) >> 6 * (i < 5 ? i : (i - 5) % 5) & 31;
#endif
  }
#endif
  int64_t sampling(int ch) const {  // [half cycles of the ADC clock]
#ifdef STM32G0xx
    static const int s[8] = {3, 7, 15, 25, 39, 79, 159, 321};
#elif defined(STM32F1xx) || defined(STM32F0xx)
    static const int s[8] = {3, 15, 27, 57, 83, 111, 143, 479};
#elif defined(STM32F3xx)
    static const int s[8] = {3, 5, 9, 15, 39, 123, 363, 1203};
#elif defined(ADC_F47)
    static const int s[8] = {6, 30, 56, 112, 168, 224, 288, 960};
#elif defined(STM32H7xx)
    static const int s1[8] = {3, 5, 17, 33, 65, 129, 775, 1621}, s3[8] = {5, 13, 25, 49, 95, 185, 495, 1281};
    const int* const s = twelve() ? s3 : s1;
#else
    static const int s[8] = {5, 13, 25, 49, 95, 185, 495, 1281};
#endif
#ifdef STM32G0xx
    const uint32_t x = raw(a->SMPR) >> (raw(a->SMPR) >> (ADC_SMPR_SMPSEL_Pos + ch) & 1 ? ADC_SMPR_SMP2_Pos : ADC_SMPR_SMP1_Pos);
#elif defined(STM32F0xx)
    const uint32_t x = raw(a->SMPR);
#elif defined(ADC_OLD)
    const uint32_t x = ch < 10 ? raw(a->SMPR2) >> 3 * ch : raw(a->SMPR1) >> 3 * (ch - 10);
#else
    const uint32_t x = ch < 10 ? raw(a->SMPR1) >> 3 * ch : raw(a->SMPR2) >> 3 * (ch - 10);
#endif
    return s[x & 7];
  }
#ifdef ADC_VER_V5_V90
  bool twelve() const { return n == 3; }  // STM32H72x, H73x: ADC3 is the 12-bit ADC of the G4
#else
  bool twelve() const { return false; }
#endif
  int bits() const {
#ifdef STM32H7xx
    if (twelve()) return 12;
    static const int b[8] = {16, 14, 12, 10, 0, 14, 12, 8};  // revision V: 001 and 010 are the codes of the older chips
    const int n = b[raw(a->CFGR) >> ADC_CFGR_RES_Pos & 7];
    if (!n) unsupported("resolution of the ADC");
    return n;
#elif defined(ADC_F47)
    return 12 - 2 * (raw(a->CR1) >> ADC_CR1_RES_Pos & 3);
#elif defined(CORTEX_M0)
    return 12 - 2 * (raw(a->CFGR1) >> ADC_CFGR1_RES_Pos & 3);
#elif defined(ADC_CFGR_RES)
    return 12 - 2 * (raw(a->CFGR) >> ADC_CFGR_RES_Pos & 3);
#else
    return 12;
#endif
  }
  int conversion() const {  // [half cycles of the ADC clock], after the sampling
#ifdef STM32H7xx
    return twelve() ? 25 : bits() + 1;
#elif defined(ADC_F47)
    return 2 * bits();
#else
    return 2 * bits() + 1;
#endif
  }
  void begin(int g, int64_t now) {
    cur = g; sampled = false; start = now;
    const int64_t c = halfCycles(simAdcClock(n));
    if (!c) { unsupported("ADC without a clock"); cur = NONE; return; }
    const int64_t s = sampling(channel(g, g == REGULAR ? ireg : iinj));
    t1 = now + s * c / 2;
    t2 = now + (s + conversion()) * c / 2;
  }
  void startRegular(int64_t now) {
    if (reg) { if (cur == REGULAR) cur = NONE; }
    reg = true; ireg = 0;
#ifdef ADC_OLD
    raw(a->SR) |= ADC_SR_STRT;
#endif
    if (cur != INJECTED) begin(REGULAR, now);
  }
  void startInjected(int64_t now) {
    if (inj) return;  // a trigger during the sequence is ignored
    inj = true; iinj = 0;
#ifdef ADC_OLD
    raw(a->SR) |= ADC_SR_JSTRT;
#endif
    begin(INJECTED, now);  // a regular conversion under way is lost, and done again afterwards
  }
  void stop() { cur = NONE; reg = inj = false; }
  int64_t next() const { return std::min(cal, cur == NONE ? INT64_MAX : sampled ? t2 : t1); }
  void event(int64_t now);
  void finishConversion(int64_t now);
};
static std::vector<Adc> g_adc;
static Adc* adc(uintptr_t a) { for (Adc& x : g_adc) if ((uintptr_t)x.a == (a & ~255u)) return &x; return nullptr; }

void Adc::event(int64_t now) {
  if (cal <= now) {
    cal = INT64_MAX;
#ifdef ADC_OLD
#ifdef STM32F1xx
    raw(a->CR2) &= ~(ADC_CR2_CAL | ADC_CR2_RSTCAL);
#endif
#else
    raw(a->CR) &= ~ADC_CR_ADCAL;
#ifdef ADC_ISR_EOCAL
    raw(a->ISR) |= ADC_ISR_EOCAL;
#endif
#endif
    return;
  }
  if (!sampled) {
    const int ch = channel(cur, cur == REGULAR ? ireg : iinj);
    { Model m; v = adcInput(n, ch, toS(t1)); }
#ifdef STM32H7xx
#ifdef ADC_VER_V5_V90
    const uint32_t closed = raw(a->PCSEL_RES0);
#else
    const uint32_t closed = raw(a->PCSEL);
#endif
    if (!twelve() && !(closed >> ch & 1)) v = 0;  // the switch of this pin was not closed
#endif
    sampled = true;
    if (sim_samples.size() >= 20000) sim_samples.erase(sim_samples.begin(), sim_samples.begin() + 10000);
    sim_samples.push_back({n, ch, cur == INJECTED, toS(start), toS(t1), v});
    return;
  }
  finishConversion(now);
}
void Adc::finishConversion(int64_t now) {
  const int32_t x = (int32_t)std::max(0.0, std::min((1 << bits()) - 1.0, std::floor(v / 3.3 * (1 << bits()) + 0.5)));
  const int g = cur;
  int& i = g == REGULAR ? ireg : iinj;
  const bool last = i + 1 >= count(g);
#ifdef ADC_OLD
  if (g == INJECTED) {
    const SimReg* jdr = &a->JDR1;
    const SimReg* jofr = &a->JOFR1;
    int32_t y = x - (int32_t)(raw(jofr[i]) & 0xfff);
    if (raw(a->CR2) & ADC_CR2_ALIGN) y *= 8;
    raw(jdr[i]) = (uint32_t)y & 0xffff;
#ifdef STM32F1xx
    if (last) raw(a->SR) |= ADC_SR_JEOC | ADC_SR_EOC;  // RM0008: EOC at the end of a regular or injected group
#else
    if (last) raw(a->SR) |= ADC_SR_JEOC;
#endif
  } else {
#ifdef ADC_F47
    const bool each = raw(a->CR2) & ADC_CR2_EOCS;
    if (each && (raw(a->SR) & ADC_SR_EOC)) raw(a->SR) |= ADC_SR_OVR;  // the last result was not read
    else raw(a->DR) = raw(a->CR2) & ADC_CR2_ALIGN ? x << 4 : x;
    if (last || each) raw(a->SR) |= ADC_SR_EOC;
#else
    raw(a->DR) = raw(a->CR2) & ADC_CR2_ALIGN ? x << 4 : x;
    if (last) raw(a->SR) |= ADC_SR_EOC;
#endif
  }
#elif defined(CORTEX_M0)
  const uint32_t cfgr1 = raw(a->CFGR1);
  const bool lost = raw(a->ISR) & ADC_ISR_EOC;
  if (lost) raw(a->ISR) |= ADC_ISR_OVR;
  if (!lost || (cfgr1 & ADC_CFGR1_OVRMOD)) raw(a->DR) = x;
  raw(a->ISR) |= ADC_ISR_EOC | ADC_ISR_EOSMP | (last ? ADC_ISR_EOS : 0);
#else
  if (g == INJECTED) {
    const SimReg* jdr = &a->JDR1;
    raw(jdr[i]) = x;
    raw(a->ISR) |= ADC_ISR_JEOC | (last ? ADC_ISR_JEOS : 0);
  } else {
    const uint32_t cfgr = raw(a->CFGR);
    const bool lost = raw(a->ISR) & ADC_ISR_EOC;  // the last result was not read
    if (lost) raw(a->ISR) |= ADC_ISR_OVR;
    if (!lost || (cfgr & ADC_CFGR_OVRMOD)) raw(a->DR) = x;
    raw(a->ISR) |= ADC_ISR_EOC | ADC_ISR_EOSMP | (last ? ADC_ISR_EOS : 0);
#ifdef STM32G4xx
    if ((cfgr & ADC_CFGR_DMAEN) && !lost && dmaTake(n)) raw(a->ISR) &= ~ADC_ISR_EOC;
#endif
  }
#endif
  cur = NONE;
  if (!last) { i++; begin(g, now); return; }
  if (g == INJECTED) {
    inj = false;
#if !defined(ADC_OLD) && !defined(CORTEX_M0)
    if (!(raw(a->JSQR) & ADC_JSQR_JEXTEN)) raw(a->CR) &= ~ADC_CR_JADSTART;
#endif
    if (reg) begin(REGULAR, now);
    return;
  }
#ifdef ADC_OLD
  const bool again = raw(a->CR2) & ADC_CR2_CONT;
#elif defined(CORTEX_M0)
  const bool again = cfgr1 & ADC_CFGR1_CONT;
  if (!again && !(cfgr1 & ADC_CFGR1_EXTEN)) raw(a->CR) &= ~ADC_CR_ADSTART;
#else
  const bool again = raw(a->CFGR) & ADC_CFGR_CONT;
  if (!again && !(raw(a->CFGR) & ADC_CFGR_EXTEN)) raw(a->CR) &= ~ADC_CR_ADSTART;
#endif
  reg = again; ireg = 0;
  if (again) begin(REGULAR, now);
}

#ifdef CORTEX_M0
static void trigger(TIM_TypeDef*, bool) {}  // adcWrite() refuses a start by a timer
static void adcWrite(Adc& x, uintptr_t p, uint32_t v, int64_t now) {
  ADC_TypeDef* a = x.a;
  if (!adcClock(x.n)) { if (!sim_adc_no_clock_ok) simEvent("mcu_no_clock", x.n, "write to an ADC whose clock is off: lost"); return; }
  const uint32_t old = at(p);
  if (p == (uintptr_t)&a->ISR) { at(p) = old & ~v; return; }
  if (p == (uintptr_t)&a->CR) {
    const uint32_t rs = ADC_CR_ADCAL | ADC_CR_ADSTP | ADC_CR_ADSTART | ADC_CR_ADDIS | ADC_CR_ADEN;
    uint32_t c = (v & ~rs) | (old & rs);  // these bits are set by the code and cleared by the hardware
    if (v & ADC_CR_ADEN) { c |= ADC_CR_ADEN; raw(a->ISR) |= ADC_ISR_ADRDY; }
    if ((v & ADC_CR_ADDIS) && (old & ADC_CR_ADEN)) { c &= ~(ADC_CR_ADEN | ADC_CR_ADSTART); x.stop(); }
    if (v & ADC_CR_ADCAL) {
      if (old & ADC_CR_ADEN) unsupported("calibration of an ADC that is on");
      c |= ADC_CR_ADCAL; x.cal = now + 83 * halfCycles(simAdcClock(x.n));
    }
    if (v & ADC_CR_ADSTP) { c &= ~ADC_CR_ADSTART; x.reg = false; x.cur = Adc::NONE; }
    at(p) = c;
    if ((c & ADC_CR_ADEN) && (v & ADC_CR_ADSTART) && !(old & ADC_CR_ADSTART)) {
      at(p) |= ADC_CR_ADSTART;
      if (raw(a->CFGR1) & ADC_CFGR1_EXTEN) unsupported("trigger of the ADC");
      x.startRegular(now);
    }
    return;
  }
  if (p == (uintptr_t)&a->CFGR1 && (v & (ADC_CFGR1_DMAEN | ADC_CFGR1_ALIGN | ADC_CFGR1_WAIT | ADC_CFGR1_AUTOFF | ADC_CFGR1_DISCEN | ADC_CFGR1_AWD1EN)))
    unsupported("function of the ADC in CFGR1");
#ifdef ADC_CFGR2_OVSE
  if (p == (uintptr_t)&a->CFGR2 && (v & ADC_CFGR2_OVSE)) unsupported("oversampling of the ADC");
#endif
  at(p) = v;
#ifdef ADC_ISR_CCRDY  // the new list of channels is taken at once
  if (p == (uintptr_t)&a->CHSELR || p == (uintptr_t)&a->CFGR1) raw(a->ISR) |= ADC_ISR_CCRDY;
#endif
  if (p == (uintptr_t)&a->CFGR2) g_clk.ok = false;
}
#else
// the trigger inputs of the ADC: names of ST for the bits EXTSEL / JEXTSEL
struct Source { TIM_TypeDef* t; uint32_t injected, regular; };
static const uint32_t NO = 0xffffffff;
#ifdef STM32F1xx
static const Source SOURCES12[] = {{TIM1, LL_ADC_INJ_TRIG_EXT_TIM1_TRGO, NO}, {TIM2, LL_ADC_INJ_TRIG_EXT_TIM2_TRGO, NO},
                                   {TIM3, NO, LL_ADC_REG_TRIG_EXT_TIM3_TRGO},
#ifdef TIM4
                                   {TIM4, LL_ADC_INJ_TRIG_EXT_TIM4_TRGO, NO},
#endif
};
#ifdef ADC3
static const Source SOURCES3[] = {{TIM1, LL_ADC_INJ_TRIG_EXT_TIM1_TRGO, NO}, {TIM5, LL_ADC_INJ_TRIG_EXT_TIM5_TRGO, NO},
                                  {TIM8, NO, LL_ADC_REG_TRIG_EXT_TIM8_TRGO_ADC3}};
#endif
#elif defined(ADC_F47)
#define I(k) LL_ADC_INJ_TRIG_EXT_TIM##k##_TRGO & ADC_CR2_JEXTSEL
#define R(k) LL_ADC_REG_TRIG_EXT_TIM##k##_TRGO & ADC_CR2_EXTSEL
#ifdef STM32F4xx
static const Source SOURCES12[] = {{TIM1, I(1), NO}, {TIM2, I(2), R(2)}, {TIM3, NO, R(3)}, {TIM4, I(4), NO}, {TIM5, I(5), NO},
#ifdef TIM8
                                   {TIM8, NO, R(8)},
#endif
};
#else
static const Source SOURCES12[] = {{TIM1, I(1), R(1)}, {TIM2, I(2), R(2)}, {TIM4, I(4), R(4)}, {TIM5, I(5), R(5)}, {TIM8, I(8), R(8)}};
#endif
#undef I
#undef R
#else
#define S(k) {TIM##k, LL_ADC_INJ_TRIG_EXT_TIM##k##_TRGO & ADC_JSQR_JEXTSEL, LL_ADC_REG_TRIG_EXT_TIM##k##_TRGO & ADC_CFGR_EXTSEL}
#ifdef STM32F3xx  // the library has no current sense started by a timer there: only those with the same number on the four ADCs
static const Source SOURCES12[] = {S(1)};
#else
static const Source SOURCES12[] = {S(1), S(2), S(3), S(4), S(8),
#ifdef TIM20
                                   S(20),
#endif
};
#endif
#undef S
#endif
// channel 4 of a timer, by its own line, on the injected conversions (F1: that of TIM8 takes the place of the pin EXTI15 on ADC1
// and ADC2 when AFIO_MAPR says so)
struct Source4 { TIM_TypeDef* t; int adc; uint32_t injected; };  // adc 0: all
#ifdef STM32F1xx
static const Source4 SOURCES4[] = {{TIM1, 0, LL_ADC_INJ_TRIG_EXT_TIM1_CH4}, {TIM3, 1, LL_ADC_INJ_TRIG_EXT_TIM3_CH4}, {TIM3, 2, LL_ADC_INJ_TRIG_EXT_TIM3_CH4},
#ifdef TIM8
                                   {TIM8, 1, LL_ADC_INJ_TRIG_EXT_TIM8_CH4}, {TIM8, 2, LL_ADC_INJ_TRIG_EXT_TIM8_CH4},
                                   {TIM8, 3, LL_ADC_INJ_TRIG_EXT_TIM8_CH4_ADC3}, {TIM5, 3, LL_ADC_INJ_TRIG_EXT_TIM5_CH4},
#endif
};
#else
#ifdef ADC_F47
#define S(k) {TIM##k, 0, LL_ADC_INJ_TRIG_EXT_TIM##k##_CH4 & ADC_CR2_JEXTSEL}
#else
#define S(k) {TIM##k, 0, LL_ADC_INJ_TRIG_EXT_TIM##k##_CH4 & ADC_JSQR_JEXTSEL}
#endif
static const Source4 SOURCES4[] = {S(1),
#ifndef STM32F3xx
                                   S(3),
#ifdef TIM8
                                   S(8),
#endif
#endif
};
#undef S
#endif
static bool hasTrigger(int n, uint32_t sel, bool injected);
static void trigger4(TIM_TypeDef* t, int64_t now) {
  for (Adc& x : g_adc)
    for (const Source4& s : SOURCES4) {
      if (s.t != t || (s.adc && s.adc != x.n)) continue;
#ifdef STM32F1xx
      const uint32_t cr2 = raw(x.a->CR2);
      if (!(cr2 & ADC_CR2_ADON) || x.cal != INT64_MAX || !(cr2 & ADC_CR2_JEXTTRIG) || (cr2 & ADC_CR2_JEXTSEL) != s.injected) continue;
#ifdef TIM8
      if (t == TIM8 && x.n < 3 && !(raw(AFIO->MAPR) & (x.n == 1 ? AFIO_MAPR_ADC1_ETRGINJ_REMAP : AFIO_MAPR_ADC2_ETRGINJ_REMAP))) continue;
#endif
#elif defined(ADC_F47)
      const uint32_t cr2 = raw(x.a->CR2);
      if (!(cr2 & ADC_CR2_ADON) || !(cr2 & ADC_CR2_JEXTEN) || (cr2 & ADC_CR2_JEXTSEL) != s.injected) continue;
#else
      const uint32_t jsqr = raw(x.a->JSQR), cr = raw(x.a->CR);
      if (!(cr & ADC_CR_ADEN) || !(cr & ADC_CR_JADSTART) || !(jsqr & ADC_JSQR_JEXTEN) || (jsqr & ADC_JSQR_JEXTSEL) != s.injected) continue;
#endif
      x.startInjected(now);
    }
}
static void trigger(TIM_TypeDef* t, bool cc4) {
  if (g_no_trigger) return;
  if (cc4) { trigger4(t, timer((uintptr_t)t)->h); return; }
  const int64_t now = timer((uintptr_t)t)->h;
#ifdef ADC_F47
  for (Adc& x : g_adc) {  // looked at here, not when they are written: the HAL goes through other values
    const uint32_t cr2 = raw(x.a->CR2);
    if ((cr2 & ADC_CR2_JEXTEN) && !hasTrigger(x.n, cr2 & ADC_CR2_JEXTSEL, true)) unsupported("injected trigger of the ADC");
    if ((cr2 & ADC_CR2_EXTEN) && !hasTrigger(x.n, cr2 & ADC_CR2_EXTSEL, false)) unsupported("regular trigger of the ADC");
  }
#endif
  for (Adc& x : g_adc) {
    for (const Source& s : SOURCES12) {
#ifdef STM32F1xx
#ifdef ADC3
      const Source& q = x.n == 3 ? SOURCES3[std::min<int>(&s - SOURCES12, 2)] : s;
#else
      const Source& q = s;
#endif
      const uint32_t cr2 = raw(x.a->CR2);
      if (q.t != t || !(cr2 & ADC_CR2_ADON) || x.cal != INT64_MAX) continue;
      if (x.n == 3 && &s - SOURCES12 > 2) continue;
      if (q.injected != NO && (cr2 & ADC_CR2_JEXTTRIG) && (cr2 & ADC_CR2_JEXTSEL) == q.injected) x.startInjected(now);
      if (q.regular != NO && (cr2 & ADC_CR2_EXTTRIG) && (cr2 & ADC_CR2_EXTSEL) == q.regular) x.startRegular(now);
#elif defined(ADC_F47)
      // The output of the timer is a pulse: with both edges chosen (as the library does on F7) the second one comes during the
      // conversions that the first one started, and is ignored
      const uint32_t cr2 = raw(x.a->CR2);
      if (s.t != t || !(cr2 & ADC_CR2_ADON)) continue;
      if (s.injected != NO && (cr2 & ADC_CR2_JEXTEN) && (cr2 & ADC_CR2_JEXTSEL) == s.injected) x.startInjected(now);
      if (s.regular != NO && (cr2 & ADC_CR2_EXTEN) && (cr2 & ADC_CR2_EXTSEL) == s.regular) x.startRegular(now);
#else
      const uint32_t cr = raw(x.a->CR), jsqr = raw(x.a->JSQR), cfgr = raw(x.a->CFGR);
      if (s.t != t || !(cr & ADC_CR_ADEN)) continue;
      if ((cr & ADC_CR_JADSTART) && (jsqr & ADC_JSQR_JEXTEN) && (jsqr & ADC_JSQR_JEXTSEL) == s.injected) x.startInjected(now);
      if ((cr & ADC_CR_ADSTART) && (cfgr & ADC_CFGR_EXTEN) && (cfgr & ADC_CFGR_EXTSEL) == s.regular && !x.reg) x.startRegular(now);
#endif
    }
  }
}
static bool hasTrigger4(int n, uint32_t sel, bool injected) {
  for (const Source4& s : SOURCES4) if (injected && s.injected == sel && (!s.adc || s.adc == n)) return true;
  return false;
}
#ifdef STM32F1xx
static bool hasTrigger(int n, uint32_t sel, bool injected) {
  if (hasTrigger4(n, sel, injected)) return true;
  if (injected ? sel == ADC_CR2_JEXTSEL : sel == ADC_CR2_EXTSEL) return true;  // software
#ifdef ADC3
  if (n == 3) { for (const Source& s : SOURCES3) if ((injected ? s.injected : s.regular) == sel) return true; return false; }
#endif
  for (const Source& s : SOURCES12) if ((injected ? s.injected : s.regular) == sel) return true;
  return false;
}
#else
static bool hasTrigger(int n, uint32_t sel, bool injected) {
  if (hasTrigger4(n, sel, injected)) return true;
  for (const Source& s : SOURCES12) if ((injected ? s.injected : s.regular) == sel) return true;
  return false;
}
#endif
#ifdef STM32H7xx
static const uint32_t CAL_LONG = ADC_CR_ADCALLIN, CAL_SHORT = 1280, CFGR_NO = ADC_CFGR_DMNGT;  // RM0433, calibration with and without linearity
#elif !defined(ADC_OLD)
#ifdef STM32F3xx
static const uint32_t CAL_LONG = 0, CAL_SHORT = 112;
#else
static const uint32_t CAL_LONG = 0, CAL_SHORT = 116;
#endif
#ifdef STM32G4xx
static const uint32_t CFGR_NO = ADC_CFGR_ALIGN;
#else
static const uint32_t CFGR_NO = ADC_CFGR_ALIGN | ADC_CFGR_DMAEN;
#endif
#endif
static void adcWrite(Adc& x, uintptr_t p, uint32_t v, int64_t now) {
  ADC_TypeDef* a = x.a;
  if (!adcClock(x.n)) { if (!sim_adc_no_clock_ok) simEvent("mcu_no_clock", x.n, "write to an ADC whose clock is off: lost"); return; }
  const uint32_t old = at(p);
#ifdef ADC_OLD
  if (p == (uintptr_t)&a->SR) { at(p) = old & v; return; }
  if (p == (uintptr_t)&a->CR1) {
#ifdef ADC_F47
    if (v & (ADC_CR1_JAUTO | ADC_CR1_DISCEN | ADC_CR1_JDISCEN | ADC_CR1_AWDEN | ADC_CR1_JAWDEN)) unsupported("function of the ADC in CR1");
#else
    if (v & (ADC_CR1_JAUTO | ADC_CR1_DISCEN | ADC_CR1_JDISCEN | ADC_CR1_AWDEN | ADC_CR1_JAWDEN | ADC_CR1_DUALMOD)) unsupported("function of the ADC in CR1");
#endif
    at(p) = v;
    return;
  }
#endif
#ifdef STM32F1xx
  if (p == (uintptr_t)&a->CR2) {
    if (v & (ADC_CR2_DMA | ADC_CR2_TSVREFE)) unsupported("DMA or temperature sensor of the ADC");
    at(p) = v & ~(ADC_CR2_SWSTART | ADC_CR2_JSWSTART);
    if ((v & ADC_CR2_JEXTTRIG) && !hasTrigger(x.n, v & ADC_CR2_JEXTSEL, true)) unsupported("injected trigger of the ADC");
    if ((v & ADC_CR2_EXTTRIG) && !hasTrigger(x.n, v & ADC_CR2_EXTSEL, false)) unsupported("regular trigger of the ADC");
    if (!(v & ADC_CR2_ADON)) { x.stop(); return; }
    if (!(old & ADC_CR2_ADON)) return;  // switched on
    if ((v & ~old) & (ADC_CR2_CAL | ADC_CR2_RSTCAL)) x.cal = now + 83 * halfCycles(simAdcClock(x.n));
    // RM0008, ADON: written 1 when it is 1 already, and no other bit changed: starts a regular conversion
    if (v == old) x.startRegular(now);
    if ((v & ADC_CR2_SWSTART) && (v & ADC_CR2_EXTTRIG) && (v & ADC_CR2_EXTSEL) == ADC_CR2_EXTSEL) x.startRegular(now);
    if ((v & ADC_CR2_JSWSTART) && (v & ADC_CR2_JEXTTRIG) && (v & ADC_CR2_JEXTSEL) == ADC_CR2_JEXTSEL) x.startInjected(now);
    return;
  }
#elif defined(ADC_F47)
  if (p == (uintptr_t)&a->CR2) {
    if (v & ADC_CR2_DMA) unsupported("DMA of the ADC");
    at(p) = v & ~(ADC_CR2_SWSTART | ADC_CR2_JSWSTART);
    if (!(v & ADC_CR2_ADON)) { x.stop(); return; }
    if (v & ADC_CR2_SWSTART) x.startRegular(now);
    if (v & ADC_CR2_JSWSTART) x.startInjected(now);
    return;
  }
#else
  if (p == (uintptr_t)&a->ISR) { at(p) = old & ~v; return; }
  if (p == (uintptr_t)&a->CR) {
    const uint32_t rs = ADC_CR_ADCAL | ADC_CR_JADSTP | ADC_CR_ADSTP | ADC_CR_JADSTART | ADC_CR_ADSTART | ADC_CR_ADDIS | ADC_CR_ADEN;
    uint32_t c = (v & ~rs) | (old & rs);  // these bits are set by the code and cleared by the hardware
    if (v & ADC_CR_ADEN) { c |= ADC_CR_ADEN; raw(a->ISR) |= ADC_ISR_ADRDY; }
    if ((v & ADC_CR_ADDIS) && (old & ADC_CR_ADEN)) { c &= ~(ADC_CR_ADEN | ADC_CR_ADSTART | ADC_CR_JADSTART); x.stop(); }
    if (v & ADC_CR_ADCAL) {
      if (old & ADC_CR_ADEN) unsupported("calibration of an ADC that is on");
      c |= ADC_CR_ADCAL; x.cal = now + (v & CAL_LONG ? 165010 : CAL_SHORT) * halfCycles(simAdcClock(x.n));
    }
    if (v & ADC_CR_ADSTP) { c &= ~ADC_CR_ADSTART; x.reg = false; if (x.cur == Adc::REGULAR) x.cur = Adc::NONE; }
    if (v & ADC_CR_JADSTP) { c &= ~ADC_CR_JADSTART; x.inj = false; if (x.cur == Adc::INJECTED) { x.cur = Adc::NONE; if (x.reg) x.begin(Adc::REGULAR, now); } }
    at(p) = c;
    if (!(c & ADC_CR_ADEN)) return;
    if ((v & ADC_CR_JADSTART) && !(old & ADC_CR_JADSTART)) {
      at(p) |= ADC_CR_JADSTART;
      const uint32_t j = raw(a->JSQR);
      if (!(j & ADC_JSQR_JEXTEN)) x.startInjected(now);
      else if (!hasTrigger(x.n, j & ADC_JSQR_JEXTSEL, true)) unsupported("injected trigger of the ADC");
    }
    if ((v & ADC_CR_ADSTART) && !(old & ADC_CR_ADSTART)) {
      at(p) |= ADC_CR_ADSTART;
      const uint32_t f = raw(a->CFGR);
      if (!(f & ADC_CFGR_EXTEN)) x.startRegular(now);
      else if (!hasTrigger(x.n, f & ADC_CFGR_EXTSEL, false)) unsupported("regular trigger of the ADC");
    }
    return;
  }
#ifdef ADC_VER_V5_V90
  if (x.twelve() && p == (uintptr_t)&a->CFGR && (v & (ADC3_CFGR_DMAEN | ADC3_CFGR_RES | ADC3_CFGR_ALIGN))) unsupported("function of ADC3 in CFGR");
  if (!x.twelve())
#endif
  if (p == (uintptr_t)&a->CFGR && (v & (CFGR_NO | ADC_CFGR_AUTDLY | ADC_CFGR_DISCEN | ADC_CFGR_JDISCEN | ADC_CFGR_JAUTO |
                                        ADC_CFGR_AWD1EN | ADC_CFGR_JAWD1EN))) unsupported("function of the ADC in CFGR");
#ifndef STM32F3xx
  if (p == (uintptr_t)&a->CFGR2 && (v & (ADC_CFGR2_ROVSE | ADC_CFGR2_JOVSE
#ifdef STM32G4xx
                                         | ADC_CFGR2_GCOMP
#endif
                                         ))) unsupported("oversampling or gain of the ADC");
#endif
#ifdef STM32H7xx
  if ((p == (uintptr_t)&a->OFR1 || p == (uintptr_t)&a->OFR2) && (x.twelve() ? v >> 31 : v & ADC_OFR1_OFFSET1)) unsupported("offset of the ADC");
#else
  if ((p == (uintptr_t)&a->OFR1 || p == (uintptr_t)&a->OFR2) && (v & ADC_OFR1_OFFSET1_EN)) unsupported("offset of the ADC");
#endif
#endif
  at(p) = v;
}
#endif
static uint32_t adcRead(Adc& x, uintptr_t p) {
  if (!adcClock(x.n)) return 0;  // RM0008, RM0390: "the returned value is always 0x0" when the clock of a peripheral is off
  const uint32_t v = at(p);
#ifdef ADC_OLD
  if (p == (uintptr_t)&x.a->DR) raw(x.a->SR) &= ~ADC_SR_EOC;
#else
  if (p == (uintptr_t)&x.a->DR) raw(x.a->ISR) &= ~ADC_ISR_EOC;
#endif
  return v;
}

// ---------------------------------------------------------------- DMA (G4): from the ADC to the memory
#ifdef STM32G4xx
struct Dma { DMA_Channel_TypeDef* c; DMAMUX_Channel_TypeDef* mux; int bit; uint32_t len = 0; };
static Dma g_dma[2] = {{DMA1_Channel1, DMAMUX1_Channel0, 0}, {DMA1_Channel2, DMAMUX1_Channel1, 4}};
static bool dmaTake(int n) {
  for (Dma& d : g_dma) {
    const uint32_t ccr = raw(d.c->CCR);
    if (!(ccr & DMA_CCR_EN) || (raw(d.mux->CCR) & DMAMUX_CxCR_DMAREQ_ID) != (n == 1 ? DMA_REQUEST_ADC1 : DMA_REQUEST_ADC2)) continue;
    uint32_t& left = raw(d.c->CNDTR);
    if (!left) return false;
    if ((ccr & (DMA_CCR_PSIZE | DMA_CCR_MSIZE | DMA_CCR_MINC | DMA_CCR_DIR | DMA_CCR_PINC)) != (DMA_CCR_PSIZE_0 | DMA_CCR_MSIZE_0 | DMA_CCR_MINC))
      unsupported("DMA transfer other than 16 bits from the ADC to a table");
    const uint32_t i = d.len - left;
    ((volatile uint16_t*)(uintptr_t)raw(d.c->CMAR))[i] = (uint16_t)at(raw(d.c->CPAR));
    left--;
    if (i + 1 == d.len / 2) raw(DMA1->ISR) |= (DMA_ISR_HTIF1 | DMA_ISR_GIF1) << d.bit;
    if (!left) {
      raw(DMA1->ISR) |= (DMA_ISR_TCIF1 | DMA_ISR_GIF1) << d.bit;
      if (ccr & DMA_CCR_CIRC) left = d.len;
    }
    return true;
  }
  return false;
}
static bool dmaWrite(uintptr_t p, uint32_t v) {
  if (p == (uintptr_t)&DMA1->IFCR) {
    for (int k = 0; k < 8; k++) if (v >> 4 * k & 1) v |= 15u << 4 * k;
    raw(DMA1->ISR) &= ~v;
    for (int k = 0; k < 8; k++) if (!(raw(DMA1->ISR) >> 4 * k & 14)) raw(DMA1->ISR) &= ~(1u << 4 * k);
    return true;
  }
  for (Dma& d : g_dma) if (p == (uintptr_t)&d.c->CNDTR) d.len = v;
  return false;
}
#endif

// ---------------------------------------------------------------- clock and reset control
static bool timClock(const TIM_TypeDef* t) {
  switch (timNumber(t)) {
#ifdef STM32G0xx
    case 1: return raw(RCC->APBENR2) & RCC_APBENR2_TIM1EN;
    case 2: case 3: return raw(RCC->APBENR1) >> (timNumber(t) - 2) & 1;
#else
    case 1: return raw(RCC->APB2ENR) & RCC_APB2ENR_TIM1EN;
#ifdef TIM8
    case 8: return raw(RCC->APB2ENR) & RCC_APB2ENR_TIM8EN;
#endif
#ifdef TIM20
    case 20: return raw(RCC->APB2ENR) & RCC_APB2ENR_TIM20EN;
#endif
#if defined(ADC_OLD) || defined(STM32F0xx) || defined(STM32F3xx)
    case 2: case 3: case 4: case 5: return raw(RCC->APB1ENR) >> (timNumber(t) - 2) & 1;
#elif defined(STM32H7xx)
    case 2: case 3: case 4: case 5: return raw(RCC->APB1LENR) >> (timNumber(t) - 2) & 1;
#else
    case 2: case 3: case 4: case 5: return raw(RCC->APB1ENR1) >> (timNumber(t) - 2) & 1;
#endif
#endif
  }
  return true;
}
static bool adcClock(int n) {
#ifdef STM32G0xx
  return raw(RCC->APBENR2) & RCC_APBENR2_ADCEN;
#elif defined(STM32F0xx)
  return raw(RCC->APB2ENR) & RCC_APB2ENR_ADCEN;
#elif defined(ADC_OLD)
#ifdef ADC2
  if (n == 2) return raw(RCC->APB2ENR) & RCC_APB2ENR_ADC2EN;
#endif
#ifdef ADC3
  if (n == 3) return raw(RCC->APB2ENR) & RCC_APB2ENR_ADC3EN;
#endif
  return raw(RCC->APB2ENR) & RCC_APB2ENR_ADC1EN;
#elif defined(STM32H7xx)
  return n == 3 ? raw(RCC->AHB4ENR) & RCC_AHB4ENR_ADC3EN : raw(RCC->AHB1ENR) & RCC_AHB1ENR_ADC12EN;
#elif defined(STM32L4xx)
  return raw(RCC->AHB2ENR) & RCC_AHB2ENR_ADCEN;
#elif defined(STM32F3xx)
  return raw(RCC->AHBENR) & (n >= 3 ? RCC_AHBENR_ADC34EN : RCC_AHBENR_ADC12EN);
#elif defined(ADC345_COMMON)
  return raw(RCC->AHB2ENR) & (n >= 3 ? RCC_AHB2ENR_ADC345EN : RCC_AHB2ENR_ADC12EN);
#else
  return raw(RCC->AHB2ENR) & RCC_AHB2ENR_ADC12EN;
#endif
}
static void adcReset(int n) {  // reset of ADC n by the RCC: registers at their reset values, nothing runs any more
  for (Adc& x : g_adc) {
    if (x.n != n) continue;
    x.stop(); x.cal = INT64_MAX;
    for (uintptr_t a = (uintptr_t)x.a; a < (uintptr_t)x.a + sizeof(ADC_TypeDef); a += 4) at(a) = 0;
#ifdef STM32F3xx
    raw(x.a->CR) = ADC_CR_ADVREGEN_1;
#elif !defined(ADC_OLD) && !defined(CORTEX_M0)
    raw(x.a->CR) = ADC_CR_DEEPPWD; raw(x.a->CFGR) = ADC_CFGR_JQDIS;
#endif
  }
}
static void adcResets(uintptr_t p, uint32_t v) {  // which bit of the RCC resets which ADC
  auto resets = [&](const SimReg& r, uint32_t b, std::initializer_list<int> adcs) {
    if (p == (uintptr_t)&r && (v & b)) for (int n : adcs) adcReset(n);
  };
#ifdef STM32G0xx
  resets(RCC->APBRSTR2, RCC_APBRSTR2_ADCRST, {1});
#elif defined(STM32F0xx)
  resets(RCC->APB2RSTR, RCC_APB2RSTR_ADCRST, {1});
#elif defined(STM32F1xx)
  resets(RCC->APB2RSTR, RCC_APB2RSTR_ADC1RST, {1});
#ifdef ADC2
  resets(RCC->APB2RSTR, RCC_APB2RSTR_ADC2RST, {2});
#endif
#ifdef ADC3
  resets(RCC->APB2RSTR, RCC_APB2RSTR_ADC3RST, {3});
#endif
#elif defined(ADC_F47)
  resets(RCC->APB2RSTR, RCC_APB2RSTR_ADCRST, {1, 2, 3});
#elif defined(STM32L4xx)
  resets(RCC->AHB2RSTR, RCC_AHB2RSTR_ADCRST, {1, 2, 3});
#elif defined(STM32H7xx)
  resets(RCC->AHB1RSTR, RCC_AHB1RSTR_ADC12RST, {1, 2});
  resets(RCC->AHB4RSTR, RCC_AHB4RSTR_ADC3RST, {3});
#elif defined(STM32F3xx)
  resets(RCC->AHBRSTR, RCC_AHBRSTR_ADC12RST, {1, 2});
  resets(RCC->AHBRSTR, RCC_AHBRSTR_ADC34RST, {3, 4});
#else
  resets(RCC->AHB2RSTR, RCC_AHB2RSTR_ADC12RST, {1, 2});
#ifdef ADC345_COMMON
  resets(RCC->AHB2RSTR, RCC_AHB2RSTR_ADC345RST, {3, 4, 5});
#endif
#endif
}
static void rccWrite(uintptr_t p, uint32_t v) {
  adcResets(p, v);
#ifdef STM32G0xx
  if (p == (uintptr_t)&RCC->APBRSTR2 && (v & RCC_APBRSTR2_SPI1RST)) spiReset();
#else
  if (p == (uintptr_t)&RCC->APB2RSTR && (v & RCC_APB2RSTR_SPI1RST)) spiReset();
#endif
#ifdef STM32F0xx
  if (p == (uintptr_t)&RCC->CR2) v = (v & ~(RCC_CR2_HSI14RDY | RCC_CR2_HSI48RDY)) | (v & RCC_CR2_HSI14ON ? RCC_CR2_HSI14RDY : 0) | (v & RCC_CR2_HSI48ON ? RCC_CR2_HSI48RDY : 0);
#endif
  // every clock is ready as soon as it is switched on
  auto ready = [&](const SimReg& r, uint32_t on, uint32_t rdy) { if (p == (uintptr_t)&r) v = (v & ~rdy) | (v & on ? rdy : 0); };
  ready(RCC->CR, RCC_CR_HSION, RCC_CR_HSIRDY);
  ready(RCC->CR, RCC_CR_HSEON, RCC_CR_HSERDY);
#ifdef STM32H7xx
  ready(RCC->CR, RCC_CR_PLL1ON, RCC_CR_PLL1RDY);
  ready(RCC->CR, RCC_CR_PLL2ON, RCC_CR_PLL2RDY);
  ready(RCC->CR, RCC_CR_PLL3ON, RCC_CR_PLL3RDY);
  ready(RCC->CR, RCC_CR_CSION, RCC_CR_CSIRDY);
  ready(RCC->CR, RCC_CR_HSI48ON, RCC_CR_HSI48RDY);
#else
  ready(RCC->CR, RCC_CR_PLLON, RCC_CR_PLLRDY);
#endif
#ifdef RCC_CR_MSION
  ready(RCC->CR, RCC_CR_MSION, RCC_CR_MSIRDY);
#endif
#ifdef RCC_CR_PLLSAION
  ready(RCC->CR, RCC_CR_PLLSAION, RCC_CR_PLLSAIRDY);
#endif
#ifdef RCC_CR_PLLSAI1ON
  ready(RCC->CR, RCC_CR_PLLSAI1ON, RCC_CR_PLLSAI1RDY);
#endif
  ready(RCC->CSR, RCC_CSR_LSION, RCC_CSR_LSIRDY);
  ready(RCC->BDCR, RCC_BDCR_LSEON, RCC_BDCR_LSERDY);
#ifdef RCC_CRRCR_HSI48ON
  ready(RCC->CRRCR, RCC_CRRCR_HSI48ON, RCC_CRRCR_HSI48RDY);
#endif
  if (p == (uintptr_t)&RCC->CFGR) v = (v & ~RCC_CFGR_SWS) | (v & RCC_CFGR_SW) << RCC_CFGR_SWS_Pos;
  at(p) = v;
}

// ---------------------------------------------------------------- the bus
// Bit-band addresses of the processor: one word for each bit of the registers (the HAL of the F1 uses them)
static bool bitBand(uintptr_t p) { return p >= 0x42000000 && p < 0x44000000; }
static uintptr_t bandWord(uintptr_t p) { return (0x40000000 + (p - 0x42000000) / 32) & ~3u; }
static int bandBit(uintptr_t p) { return ((p - 0x42000000) / 32 & 3) * 8 + ((p - 0x42000000) / 4 & 7); }
uint32_t simRegRead(uintptr_t p) {
  if (bitBand(p)) return simRegRead(bandWord(p)) >> bandBit(p) & 1;
  spend();
  if (g_model) return at(p);
  const int64_t now = nowH();
  if (Timer* T = timer(p)) return timRead(*T, p, now);
  if (Adc* a = adc(p)) return adcRead(*a, p);
  if (GPIO_TypeDef* g = gpio(p)) return gpioRead(g, p);
  uint32_t v = 0;
  if (busRead(p, v, now)) { g_next = -1; return v; }
  return at(p);
}
static bool g_byte = false;
uint8_t simRegRead8(uintptr_t p) { return simRegRead(p); }
void simRegWrite8(uintptr_t p, uint8_t v) { g_byte = true; simRegWrite(p, v); g_byte = false; }
void simRegWrite(uintptr_t p, uint32_t v) {
  if (bitBand(p)) {
    const uintptr_t w = bandWord(p);
    const uint32_t bit = 1u << bandBit(p);
    simRegWrite(w, (simRegRead(w) & ~bit) | (v & 1 ? bit : 0));
    return;
  }
  spend();
  const int64_t now = nowH();
  g_next = -1; g_changes++;
  if (Timer* T = timer(p)) timWrite(*T, p, v, now);
  else if (Adc* a = adc(p)) adcWrite(*a, p, v, now);
  else if (GPIO_TypeDef* g = gpio(p)) gpioWrite(g, p, v);
  else if (busWrite(p, v, g_byte, now)) {}
  else if (isDog(p)) dogWrite(p, v, now);
  else if (p == (uintptr_t)&EXTI_PENDING || p == (uintptr_t)&EXTI_PENDING_DOWN) at(p) &= ~v;
  else if ((p & ~1023u) == RCC_BASE) {
    rccWrite(p, v);
    g_clk.ok = false;
    for (Adc& x : g_adc) if (!adcClock(x.n)) x.stop();
  }
#ifdef ADC_F47
  else if (p == (uintptr_t)&ADC_F47_COMMON->CCR) { at(p) = v; g_clk.ok = false; }
#elif defined(CORTEX_M0)
  else if (p == (uintptr_t)&ADC1_COMMON->CCR) { at(p) = v; g_clk.ok = false; }
#elif !defined(ADC_OLD)
  else if (p == (uintptr_t)&ADC_COMMON_REGS->CCR) { at(p) = v; g_clk.ok = false; }
#endif
#ifdef STM32H7xx
  else if (p == (uintptr_t)&ADC3_COMMON->CCR) { at(p) = v; g_clk.ok = false; }
#elif defined(ADC345_COMMON)
  else if (p == (uintptr_t)&ADC345_COMMON->CCR) { at(p) = v; g_clk.ok = false; }
#elif defined(STM32F3xx)
  else if (p == (uintptr_t)&ADC34_COMMON->CCR) { at(p) = v; g_clk.ok = false; }
#endif
#ifdef STM32G4xx
  else if (p >= OPAMP1_BASE && p < OPAMP3_BASE + 4 + sizeof(uint32_t) * 6 && !(raw(RCC->APB2ENR) & RCC_APB2ENR_SYSCFGEN))
    simEvent("mcu_no_clock", 0, "write to an op-amp whose clock is off: lost");
  else if (dmaWrite(p, v)) {}
#endif
  else {
    if (IS_TIM_INSTANCE((TIM_TypeDef*)(p & ~1023u))) unsupported("timer that is not simulated");
    at(p) = v;
    breakWritten(p, now);
  }
  serve();
}
double simMcuNext() {  // time of the next event, for advance() of sim/hal.cpp
  if (g_next >= 0) return g_next;
  int64_t n = INT64_MAX;
  clocks();
  for (auto& x : g_tim) n = std::min(n, x.second.next());
  for (const Adc& x : g_adc) n = std::min(n, x.next());
  n = std::min(n, std::min(busNext(), protectNext()));
  double t = std::min(n == INT64_MAX ? 1e30 : toS(n), g_tick0 + 1e-3);
  if (!g_edges.empty()) t = std::min(t, g_edges.begin()->first);
  return g_next = t;
}
static bool level(int irq) {
  if (irq == SysTick_IRQn) return g_tick_pending;
  if (extiLevel(irq) || busLevel(irq)) return true;
#ifdef ADC_OLD
  for (const Adc& x : g_adc) {
    if (irq != adcIrq(x.n)) continue;
    const uint32_t sr = raw(x.a->SR), c = raw(x.a->CR1);
    if (((sr & ADC_SR_JEOC) && (c & ADC_CR1_JEOCIE)) || ((sr & ADC_SR_EOC) && (c & ADC_CR1_EOCIE))) return true;
  }
#else
  for (const Adc& x : g_adc) if (irq == adcIrq(x.n) && (raw(x.a->ISR) & raw(x.a->IER))) return true;
#ifdef STM32G4xx
  for (const Dma& d : g_dma)
    if (irq == (d.bit ? DMA1_Channel2_IRQn : DMA1_Channel1_IRQn) && (raw(DMA1->ISR) >> d.bit & raw(d.c->CCR) & 14)) return true;
#endif
#endif
  return false;
}
static void handler(int irq) {
  if (irq == SysTick_IRQn) { tickHandler(); return; }
  if (extiHandler(irq) || busHandler(irq)) return;
  switch (irq) {
#if defined(ADC_F47) || defined(STM32H7xx)
    case ADC_IRQn: ADC_IRQHandler(); break;
#elif defined(CORTEX_M0)
    case ADC1_COMP_IRQn: ADC1_COMP_IRQHandler(); break;
#else
    case ADC1_2_IRQn: ADC1_2_IRQHandler(); break;
#endif
#if defined(ADC3) && !defined(ADC_F47)
    case ADC3_IRQn: ADC3_IRQHandler(); break;
#endif
#ifdef ADC4
    case ADC4_IRQn: ADC4_IRQHandler(); break;
#endif
#ifdef ADC5
    case ADC5_IRQn: ADC5_IRQHandler(); break;
#endif
#ifdef STM32G4xx
    case DMA1_Channel1_IRQn: DMA1_Channel1_IRQHandler(); break;
    case DMA1_Channel2_IRQn: DMA1_Channel2_IRQHandler(); break;
#endif
    default: unsupported("interrupt that is not simulated");
  }
}
static void serve() {  // the pending interrupt of highest priority first; it can interrupt one of lower priority
  std::map<int, int> again;
  while (!g_primask && !g_model) {
    int irq = 0;
    uint32_t prio = g_running;
    for (auto& x : g_irqs) if (g_prio[x.first] < prio && level(x.first)) { irq = x.first; prio = g_prio[x.first]; }
    if (prio == g_running) return;
    if (++again[irq] > 1000) { simEvent("mcu_irq_storm", irq, "the interrupt comes back for ever: its flag is never cleared"); sim_end(); }
    const uint32_t before = g_running;
    const bool in = g_in_irq;
    g_running = prio; g_in_irq = true;
    g_irqs[irq]++;
    g_busy = simMcuTime() + ENTRY / g_fsys;
    handler(irq);
    g_running = before; g_in_irq = in;
  }
}
static void runEvents(int64_t now) {  // what the timers and the ADC do until now, in order
  for (;;) {
    int64_t n = INT64_MAX;
    Timer* T = nullptr;
    Adc* A = nullptr;
    for (auto& x : g_tim) if (x.second.next() < n) { n = x.second.next(); T = &x.second; }
    for (Adc& x : g_adc) if (x.next() < n) { n = x.next(); T = nullptr; A = &x; }
    const int64_t bus = std::min(busNext(), protectNext());
    if (bus < n) { n = bus; T = nullptr; A = nullptr; }
    const int64_t tick = toH(g_tick0 + 1e-3), edge = g_edges.empty() ? INT64_MAX : toH(g_edges.begin()->first);
    if (std::min(n, std::min(tick, edge)) > now) return;
    g_next = -1; g_changes++;
    if (tick < n && tick <= edge) { g_tick0 += 1e-3; g_tick_pending = true; }
    else if (edge < n) {
      const SimEdge e = g_edges.begin()->second;
      g_edges.erase(g_edges.begin());
      pinChange(pinKey(e.pin), e.high, edge);
    }
    else if (T) T->event();
    else if (A) A->event(n);
    else if (busNext() <= n) busEvent(n);
    else protectEvent(n);
    serve();
  }
}
void simMcuRun() { runEvents(toH(simTime())); g_next = -1; }

#include "motor_link.h"

// ---------------------------------------------------------------- start: reset values, then the clock of the board
#ifdef GD32F1x0
extern "C" void fatal(const char* text, ...) { simEvent("mcu_error_handler", 0, text); }  // the core says nothing and goes on
#else
extern "C" {
uint32_t SystemCoreClock = 8000000, uwTickPrio = TICK_INT_PRIORITY;
#ifdef STM32G0xx
#define PRESC_T uint32_t
#else
#define PRESC_T uint8_t
#endif
extern const PRESC_T AHBPrescTable[16] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 6, 7, 8, 9};
extern const PRESC_T APBPrescTable[8] = {0, 0, 0, 0, 1, 2, 3, 4};
#ifdef STM32L4xx
extern const uint32_t MSIRangeTable[12] = {100000, 200000, 400000, 800000, 1000000, 2000000, 4000000, 8000000, 16000000, 24000000, 32000000, 48000000};
#endif
#ifdef STM32H7xx
uint32_t SystemD2Clock = 64000000;
extern const uint8_t D1CorePrescTable[16] = {0, 0, 0, 0, 1, 2, 3, 4, 1, 2, 3, 4, 6, 7, 8, 9};
#endif
#ifdef STM32H7xx
uint32_t HAL_GetREVID(void) { return DBGMCU->IDCODE >> 16; }
#endif
HAL_StatusTypeDef HAL_Init(void) { return HAL_OK; }
HAL_StatusTypeDef HAL_InitTick(uint32_t) { return HAL_OK; }
void HAL_Delay(uint32_t ms) { delay(ms); }
void _Error_Handler(const char* text, int value) {  // the core stops there for ever

  if (sim_on_error) sim_on_error(text, value);
  simEvent("mcu_error_handler", value, "the board stops in _Error_Handler");
  Serial.println(text);
  sim_end();
}
void SystemClock_Config(void);
}
#endif
void simMcuStart() {
  // nothing of the program itself may be at the addresses of the peripherals (SimReg tells them apart by the address)
  void* const base = (void*)0x40000000;
  if (mmap(base, SIM_REG_END - 0x40000000, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | 0x100000 /* MAP_FIXED_NOREPLACE */, -1, 0) != base) {
    fprintf(stderr, "the addresses of the simulated peripherals are not free on this computer\n");
    exit(2);
  }
  static const struct { TIM_TypeDef* t; bool rcr; bool wide; } all[] = {
      {TIM1, true, false}, {TIM3, false, false},
#ifdef CORTEX_M0
      {TIM2, false, true}};
#else
#ifdef TIM8
      {TIM8, true, false},
#endif
#ifdef TIM20
      {TIM20, true, false},
#endif
#ifdef TIM4
      {TIM4, false, false},
#endif
#ifdef GPIO_F1
#ifdef TIM5
      {TIM5, false, false},
#endif
      {TIM2, false, false}};
#else
#ifdef TIM5
      {TIM5, false, true},
#endif
      {TIM2, false, true}};
#endif
#endif
  for (auto& x : all) {
    Timer T{};
    T.t = x.t; T.rcr = x.rcr; T.wide = x.wide;
    T.arr = raw(x.t->ARR) = x.wide ? 0xffffffff : 0xffff;
    g_tim.emplace((uintptr_t)x.t, T);
  }
  int n = 0;
  for (ADC_TypeDef* a : {ADC1,
#ifdef ADC2
                         ADC2,
#endif
#ifdef ADC3
                         ADC3,
#endif
#ifdef ADC4
                         ADC4,
#endif
#ifdef ADC5
                         ADC5,
#endif
       }) { Adc x; x.a = a; x.n = ++n; g_adc.push_back(x); }
#ifdef STM32F0xx
  raw(RCC->CR) = 0x83;
#elif defined(STM32G0xx)
  raw(RCC->CR) = 0x500; raw(RCC->PLLCFGR) = 0x1000;
  raw(PWR->CR1) = 0x208;
  SystemCoreClock = 16000000;
#elif defined(STM32F1xx)
  raw(RCC->CR) = 0x83;
#elif defined(ADC_F47)
  raw(RCC->CR) = 0x83; raw(RCC->PLLCFGR) = 0x24003010;
#ifdef STM32F4xx
  raw(PWR->CSR) = PWR_CSR_VOSRDY
#ifdef PWR_CSR_ODRDY
                  | PWR_CSR_ODRDY | PWR_CSR_ODSWRDY
#endif
      ;
#else
  raw(PWR->CSR1) = PWR_CSR1_VOSRDY | PWR_CSR1_ODRDY | PWR_CSR1_ODSWRDY;
#endif
  SystemCoreClock = 16000000;
#elif defined(STM32F3xx)
  for (Adc& x : g_adc) raw(x.a->CR) = ADC_CR_ADVREGEN_1;  // regulator off
  raw(RCC->CR) = 0x83;
#elif defined(STM32L4xx)
  for (Adc& x : g_adc) { raw(x.a->CR) = ADC_CR_DEEPPWD; raw(x.a->CFGR) = ADC_CFGR_JQDIS; }
  raw(RCC->CR) = 0x63; raw(RCC->PLLCFGR) = 0x1000; raw(RCC->PLLSAI1CFGR) = 0x1000;
  raw(PWR->CR1) = 0x200;
  SystemCoreClock = 4000000;
#elif defined(STM32H7xx)
  for (Adc& x : g_adc) { raw(x.a->CR) = ADC_CR_DEEPPWD; raw(x.a->CFGR) = ADC_CFGR_JQDIS; }
  raw(RCC->CR) = RCC_CR_HSION | RCC_CR_HSIRDY | RCC_CR_HSIDIVF | RCC_CR_D1CKRDY | RCC_CR_D2CKRDY;
  raw(RCC->PLLCKSELR) = 0x02020200; raw(RCC->PLLCFGR) = 0x01ff0000;
  raw(RCC->PLL1DIVR) = raw(RCC->PLL2DIVR) = raw(RCC->PLL3DIVR) = 0x01010280;
  raw(PWR->CR3) = 6; raw(PWR->CSR1) = PWR_CSR1_ACTVOSRDY; raw(PWR->D3CR) = 0x4000 | PWR_D3CR_VOSRDY;
#ifdef ADC_VER_V5_V90
  raw(DBGMCU->IDCODE) = 0x10010483;  // STM32H723, revision Z
#else
  raw(DBGMCU->IDCODE) = 0x20036450;  // STM32H743, revision V
#endif
  SystemCoreClock = 64000000;
#else
  for (Adc& x : g_adc) { raw(x.a->CR) = ADC_CR_DEEPPWD; raw(x.a->CFGR) = ADC_CFGR_JQDIS; }
  raw(RCC->CR) = 0x500; raw(RCC->CFGR) = 5; raw(RCC->PLLCFGR) = 0x1000;
  raw(PWR->CR1) = 0x200; raw(PWR->CR5) = 0x100;
  SystemCoreClock = 16000000;
#endif
  busStart();
  protectStart();
#ifdef GD32F1x0
  { Model m; SystemInit(); }
#else
  { Model m; SystemClock_Config(); }
#endif
  g_clk.ok = false;
  g_fsys = clocks().sys;
  g_t0 = g_tick0 = simTime(); g_h0 = 0;
#ifdef GD32F1x0
  systick_config();
#else
  g_irqs[SysTick_IRQn] = 0; g_prio[SysTick_IRQn] = TICK_INT_PRIORITY;
#endif
  for (auto& x : g_tim) x.second.h = 0;
  if (std::fabs(SystemCoreClock - g_fsys) > 1) unsupported("processor clock divided from the system clock");
}
