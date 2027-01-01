// The pins of the simulated STM32 as inputs: part of mcu.cpp, which includes it once.
//
//   pins   levels given by the sketch at exact instants (simPinAt), read through the GPIO registers
//   EXTI   the interrupts of the pins: port of each line, edges, pending flags. A second edge before the interrupt has cleared the flag
//          is lost, as on a chip
//   timers inputs of channels 1 to 4: capture, encoder mode on both inputs, counter reset by an input
//   time   the 1 ms interrupt of the core and micros(), which goes back by 1 ms when this interrupt is held up
// Not simulated: the input filters, and the few clock cycles that an edge takes to get through the input stages.

// ---------------------------------------------------------------- levels
struct SimEdge { PinName pin; bool high; };
static std::multimap<double, SimEdge> g_edges;  // to come
static std::map<int, bool> g_ext;               // pin -> level given from outside
static int pinKey(PinName p) { return p & ~ALTX_MASK; }
#if defined(GPIO_F1) || defined(STM32G4xx)
static const int PORTS = 7;  // other peripherals follow
#elif defined(STM32F0xx) || defined(STM32G0xx) || defined(GD32F1x0)
static const int PORTS = 6;
#elif defined(STM32F4xx) || defined(STM32L4xx)
static const int PORTS = 8;
#else
static const int PORTS = 11;
#endif
static GPIO_TypeDef* gpio(uintptr_t a) {
  return a >= GPIOA_BASE && a < GPIOA_BASE + PORTS * 0x400u ? (GPIO_TypeDef*)(a & ~1023u) : nullptr;
}
struct PadMode { bool out, af, open, up; };
static PadMode pinModeOf(const GPIO_TypeDef* g, int n) {
#ifdef GPIO_F1
  const uint32_t c = (n < 8 ? raw(g->CRL) : raw(g->CRH)) >> 4 * (n & 7) & 15;
  const bool drives = c & 3;
  return {drives && !(c & 8), drives && (c & 8), drives && (c & 4), c == 8 && (raw(g->ODR) >> n & 1)};
#else
  const uint32_t m = raw(g->MODER) >> 2 * n & 3;
  return {m == 1, m == 2, (bool)(raw(g->OTYPER) >> n & 1), (raw(g->PUPDR) >> 2 * n & 3) == 1};
#endif
}
static bool pinLevel(const GPIO_TypeDef* g, int n) {
  const int key = (int)(((uintptr_t)g - GPIOA_BASE) / 0x400) << 4 | n;
  const PadMode m = pinModeOf(g, n);
  const auto e = g_ext.find(key);
  const bool odr = raw(g->ODR) >> n & 1;
  if (m.out && !m.open) return odr;
  if (m.out && !odr) return false;
  if (e != g_ext.end()) return e->second;
  if (m.af) return simPinHigh((PinName)key, simMcuTime());
  return m.out || m.up;
}
static uint32_t gpioRead(GPIO_TypeDef* g, uintptr_t a) {
  if (a != (uintptr_t)&g->IDR) return at(a);
  uint32_t v = 0;
  for (int n = 0; n < 16; n++) v |= (uint32_t)pinLevel(g, n) << n;
  return v;
}
void (*sim_pin_written)(PinName, bool, double) = nullptr;
static void gpioWrite(GPIO_TypeDef* g, uintptr_t a, uint32_t v) {
  uint32_t& odr = raw(g->ODR);
  const uint32_t before = odr;
  if (a == (uintptr_t)&g->BSRR) odr = (odr & ~(v >> 16)) | (v & 0xffff);
#if !defined(STM32F4xx) && !defined(STM32F7xx) && !defined(STM32H7xx)
  else if (a == (uintptr_t)&g->BRR) odr &= ~v;
#endif
  else if (a != (uintptr_t)&g->IDR) at(a) = v;
#ifdef GD32F1x0
  if (a == (uintptr_t)&g->MODER || a == (uintptr_t)&g->AFR[0] || a == (uintptr_t)&g->AFR[1])
    for (int n = 0; n < 16; n++)
      pinWired((PinName)((((uintptr_t)g - GPIOA_BASE) / 0x400) << 4 | n), pinModeOf(g, n).af, raw(g->AFR[n / 8]) >> 4 * (n % 8) & 15);
#endif
  if (sim_pin_written && odr != before)
    for (int n = 0; n < 16; n++)
      if ((odr ^ before) >> n & 1 && pinModeOf(g, n).out) sim_pin_written((PinName)((((uintptr_t)g - GPIOA_BASE) / 0x400) << 4 | n), odr >> n & 1, simMcuTime());
}

// ---------------------------------------------------------------- interrupts of the pins
#if defined(STM32F0xx) || defined(STM32F1xx) || defined(STM32F3xx) || defined(ADC_F47)
#define EXTI_PENDING EXTI->PR
#define EXTI_MASK EXTI->IMR
#define EXTI_RISING EXTI->RTSR
#define EXTI_FALLING EXTI->FTSR
#else
#ifdef STM32H7xx
#define EXTI_PENDING EXTI_D1->PR1
#define EXTI_MASK EXTI_D1->IMR1
#elif defined(STM32G0xx)
#define EXTI_PENDING EXTI->RPR1  // and FPR1: one register for each direction
#define EXTI_PENDING_DOWN EXTI->FPR1
#define EXTI_MASK EXTI->IMR1
#else
#define EXTI_PENDING EXTI->PR1
#define EXTI_MASK EXTI->IMR1
#endif
#define EXTI_RISING EXTI->RTSR1
#define EXTI_FALLING EXTI->FTSR1
#endif
#ifndef EXTI_PENDING_DOWN
#define EXTI_PENDING_DOWN EXTI_PENDING
#endif
static long g_edges_lost = 0;
long simEdgesLost() { return g_edges_lost; }
static void extiEdge(int key, bool high) {
  const int n = key & 15;
#ifdef STM32F1xx
  const uint32_t sel = raw(AFIO->EXTICR[n / 4]) >> 4 * (n % 4) & 15;
#elif defined(STM32G0xx)
  const uint32_t sel = raw(EXTI->EXTICR[n / 4]) >> 8 * (n % 4) & 255;
#else
  const uint32_t sel = raw(SYSCFG->EXTICR[n / 4]) >> 4 * (n % 4) & 15;
#endif
  if ((int)sel != key >> 4) return;  // another port has this line
  if (!(raw(high ? EXTI_RISING : EXTI_FALLING) >> n & 1)) return;
  const SimReg& pending = high ? EXTI_PENDING : EXTI_PENDING_DOWN;
  if (raw(pending) >> n & raw(EXTI_MASK) >> n & 1) g_edges_lost++;
  raw(pending) |= 1u << n;
}
static bool extiLevel(int irq) {
  const uint32_t p = (raw(EXTI_PENDING) | raw(EXTI_PENDING_DOWN)) & raw(EXTI_MASK);
  switch (irq) {
#ifdef EXTI_GROUPS
    case EXTI0_1_IRQn: return p & 3;
    case EXTI2_3_IRQn: return p & 12;
    case EXTI4_15_IRQn: return p & 0xfff0;
#else
    case EXTI0_IRQn: return p & 1;
    case EXTI1_IRQn: return p & 2;
    case EXTI2_IRQn: return p & 4;
    case EXTI3_IRQn: return p & 8;
    case EXTI4_IRQn: return p & 16;
    case EXTI9_5_IRQn: return p & 0x3e0;
    case EXTI15_10_IRQn: return p & 0xfc00;
#endif
  }
  return false;
}
extern "C" {
#ifdef EXTI_GROUPS
void EXTI0_1_IRQHandler(void); void EXTI2_3_IRQHandler(void); void EXTI4_15_IRQHandler(void);
#else
void EXTI0_IRQHandler(void); void EXTI1_IRQHandler(void); void EXTI2_IRQHandler(void); void EXTI3_IRQHandler(void);
void EXTI4_IRQHandler(void); void EXTI9_5_IRQHandler(void); void EXTI15_10_IRQHandler(void);
#endif
}
static bool extiHandler(int irq) {
  switch (irq) {
#ifdef EXTI_GROUPS
    case EXTI0_1_IRQn: EXTI0_1_IRQHandler(); return true;
    case EXTI2_3_IRQn: EXTI2_3_IRQHandler(); return true;
    case EXTI4_15_IRQn: EXTI4_15_IRQHandler(); return true;
#else
    case EXTI0_IRQn: EXTI0_IRQHandler(); return true;
    case EXTI1_IRQn: EXTI1_IRQHandler(); return true;
    case EXTI2_IRQn: EXTI2_IRQHandler(); return true;
    case EXTI3_IRQn: EXTI3_IRQHandler(); return true;
    case EXTI4_IRQn: EXTI4_IRQHandler(); return true;
    case EXTI9_5_IRQn: EXTI9_5_IRQHandler(); return true;
    case EXTI15_10_IRQn: EXTI15_10_IRQHandler(); return true;
#endif
  }
  return false;
}

// ---------------------------------------------------------------- inputs of the timers
static uint32_t ccmr(const TIM_TypeDef* t, int k) { return (k < 2 ? raw(t->CCMR1) : raw(t->CCMR2)) >> (k & 1 ? 8 : 0) & 255; }
static bool timInputLevel(const Timer& T, int k) {
  for (auto& x : g_pin_tim)
    if ((TIM_TypeDef*)x.second->peripheral == T.t && (int)STM_PIN_CHANNEL(x.second->function) == k + 1) {
      const auto e = g_ext.find(x.first);
      if (e != g_ext.end()) return e->second;
    }
  return false;
}
static bool activeEdge(const Timer& T, int k, bool high) {  // polarity of input k: rising, falling or both
  const uint32_t e = raw(T.t->CCER) >> 4 * k;
  return (e & 10) == 10 || high != (bool)(e & 2);
}
static void timInput(Timer& T, int k, bool high, int64_t now) {  // an edge on input k + 1
  TIM_TypeDef* t = T.t;
  if (!timClock(t)) return;
  T.sync(now);
  const uint32_t smcr = raw(t->SMCR), sms = smcr & TIM_SMCR_SMS, ts = smcr & TIM_SMCR_TS;
  for (int c = 0; c < 4; c++) {  // captures, before the counter is reset
    const uint32_t m = ccmr(t, c), sel = m & 3;
    if (!sel || !(raw(t->CCER) >> 4 * c & 1)) continue;
    if (sel == 3) { unsupported("capture of a timer on its trigger"); continue; }
    if ((sel == 1 ? c : c ^ 1) != k || !activeEdge(T, c, high)) continue;
    if (m & 0xfc) unsupported("filter or prescaler of a timer input");
    Timer::ccrReg(t, c) = T.cnt(T.pos);
    raw(t->SR) |= (raw(t->SR) >> (c + 1) & 1 ? 1u << (c + 9) : 0) | 1u << (c + 1);
  }
  if (!(raw(t->CR1) & TIM_CR1_CEN)) return;
  if (sms == TIM_ENCODERMODE_TI12 && k < 2) {
    if ((ccmr(t, 0) | ccmr(t, 1)) & 0xf0) unsupported("filter of a timer input");
    // RM0008, table "Counting direction versus encoder signals"
    const bool inv = raw(t->CCER) >> 4 * k & 2, inv2 = raw(t->CCER) >> 4 * (k ^ 1) & 2;
    const bool rise = high != inv, other = timInputLevel(T, k ^ 1) != inv2;
    const bool up = (k == 0) ? rise != other : rise == other;
    if (up) { raw(t->CR1) &= ~TIM_CR1_DIR; if (T.pos >= T.arr) { T.pos = 0; T.update(false); } else T.pos++; }
    else { raw(t->CR1) |= TIM_CR1_DIR; if (T.pos == 0) { T.pos = T.arr; T.update(false); } else T.pos--; }
  }
  if (sms == TIM_SLAVEMODE_RESET && ((ts == TIM_TS_TI1FP1 && k == 0) || (ts == TIM_TS_TI2FP2 && k == 1)) && activeEdge(T, k, high)) {
    T.pos = 0; T.h = now;
    raw(t->SR) |= TIM_SR_TIF;
    T.update(true);  // also takes a new prescaler
  }
}

// ---------------------------------------------------------------- an edge
static void busFreed(int64_t now);  // bus.h
static void pinChange(int key, bool high, int64_t now) {
  const auto e = g_ext.find(key);
  const bool same = e != g_ext.end() ? e->second == high : pinLevel((GPIO_TypeDef*)(GPIOA_BASE + (key >> 4) * 0x400u), key & 15) == high;
  g_ext[key] = high;
  if (same) return;
  extiEdge(key, high);
  busFreed(now);
  breakCheck();
  const auto m = g_pin_tim.find(key);
  if (m == g_pin_tim.end()) return;
  if (Timer* T = timer((uintptr_t)m->second->peripheral)) timInput(*T, STM_PIN_CHANNEL(m->second->function) - 1, high, now);
}
static void serve();
static double g_next = -1;  // simMcuNext(), -1: to compute again
void simPinAt(PinName pin, double t, bool high) { g_edges.insert({t, {pin, high}}); g_next = -1; }
void simPin(PinName pin, bool high) { g_next = -1; pinChange(pinKey(pin), high, nowH()); serve(); }
bool simPinLevel(PinName pin) { return pinLevel((GPIO_TypeDef*)(GPIOA_BASE + STM_PORT(pin) * 0x400u), STM_PIN(pin)); }

// ---------------------------------------------------------------- the clock of the program
static double g_tick0 = 0;            // instant of the last 1 ms interrupt that was due
static bool g_tick_pending = false;   // a second one before the first is served is lost
#ifdef GD32F1x0
static void tickHandler() { g_tick_pending = false; SysTick_Handler(); }
static uint32_t g_tick_load = 71999;
uint32_t simSysTickRead(int what) {
  // micros() of the core reads its count of milliseconds, then this counter, a few cycles later: a tick in between goes unseen
  static const double soon = 3;
  spend(what == 2 ? soon : ACCESS);
  struct Rest { bool on; ~Rest() { if (on) spend(ACCESS - soon); } } rest{what == 2};
  if (what == 0) return 7;
  // the counter goes down from LOAD to 0 and the interrupt is asked for when it starts again
  return what == 1 ? g_tick_load : g_tick_load - std::min(g_tick_load, (uint32_t)((simMcuTime() - g_tick0) * 1e3 * (g_tick_load + 1)));
}
void simNvic(int what, int irq, uint32_t v);
uint32_t SysTick_Config(uint32_t ticks) {
  if (std::fabs(ticks - g_fsys * 1e-3) > 0.5) unsupported("interrupt of SysTick other than every millisecond");
  g_tick_load = ticks - 1;
  simNvic(0, SysTick_IRQn, 15);
  simNvic(1, SysTick_IRQn, 1);
  return 0;
}
extern "C" uint32_t getCurrentMillis(void);
extern "C" uint32_t getCurrentMicros(void);
#else
static uint32_t g_ticks = 0;          // uwTick of the HAL
static void tickHandler() { g_tick_pending = false; spend(); g_ticks++; spend(); }
extern "C" uint32_t HAL_GetTick(void) { spend(); return g_ticks; }
extern "C" uint32_t getCurrentMillis(void) { return HAL_GetTick(); }
extern "C" uint32_t getCurrentMicros(void) {  // clock.c of the core, where the time inside the millisecond comes from the counter of SysTick
  auto inside = [] { spend(); return (uint32_t)std::min(999.0, (simMcuTime() - g_tick0) * 1e6); };
  const uint32_t m0 = HAL_GetTick(), u0 = inside(), m1 = HAL_GetTick(), u1 = inside();
  return m1 != m0 ? m1 * 1000 + u1 : m0 * 1000 + u0;
}
#endif
unsigned long micros() {
  if (g_in_irq || simInAdvance() || !simClockFree()) return getCurrentMicros();
  g_free = true;  // in loop(): without the time it takes
  const unsigned long us = getCurrentMicros();
  g_free = false;
  return us;
}
unsigned long millis() { return getCurrentMillis(); }
