// Emergency stop, comparators and watchdog of the simulated STM32: part of mcu.cpp, which includes it once.
//
//   break       TIM1: the pin BKIN (PB12) and, on G4, the comparators switch its outputs off without the program; they stay off until the
//               program sets MOE again, which it cannot do while the break lasts
//   comparators G4: COMP1 to COMP4, a pin against the DAC3 or a part of the internal reference (1.212 V), looked at every 100 ns
//   watchdog    IWDG: resets the processor when the program does not come back in time (sim_on_reset, then the end of the run)
// Not simulated: the second break input, the filters, the interrupt of the break, TIM8, WWDG, the blanking and the delay of the
// comparators (tens of ns).

#if defined(TIM1_AF1_BKINE)
#define BREAK_SOURCES TIM1->AF1
#elif defined(TIM1_OR2_BKINE)
#define BREAK_SOURCES TIM1->OR2
#endif
#ifdef STM32G4xx
struct Comp { COMP_TypeDef* c; PinName plus[2]; int dac; };  // RM0440, "COMPx non-inverting input assignment"
static const Comp COMPS[4] = {{COMP1, {PA_1, PB_1}, 1}, {COMP2, {PA_7, PA_3}, 2}, {COMP3, {PA_0, PC_1}, 1}, {COMP4, {PB_0, NC}, 2}};
static const int64_t COMP_STEP_NS = 100;
static int64_t g_comp_next = INT64_MAX;
static double compMinus(const Comp& x, uint32_t c) {
  const uint32_t sel = c >> COMP_CSR_INMSEL_Pos & 7;
  if (sel < 4) return 1.212 * (sel + 1) / 4;
  if (sel != 4) { unsupported("this inverting input of a comparator"); return 0; }
  if (!(raw(RCC->AHB2ENR) & RCC_AHB2ENR_DAC3EN) || !(raw(DAC3->CR) & (x.dac == 1 ? DAC_CR_EN1 : DAC_CR_EN2))) return 0;
  return 3.3 * (raw(x.dac == 1 ? DAC3->DHR12R1 : DAC3->DHR12R2) & 4095) / 4096;
}
static void compRun(int64_t now) {
  bool any = false;
  for (const Comp& x : COMPS) {
    uint32_t& c = raw(x.c->CSR);
    if (!(c & COMP_CSR_EN)) { c &= ~COMP_CSR_VALUE; continue; }
    any = true;
    if (c & COMP_CSR_BLANKING) unsupported("blanking of a comparator");
    const PinName pin = x.plus[c >> COMP_CSR_INPSEL_Pos & 1];
    const double plus = pin != NC && sim_opamp_pin ? sim_opamp_pin(pin, toS(now)) : 0, minus = compMinus(x, c);
    const bool inverted = c & COMP_CSR_POLARITY;
    bool high = ((c & COMP_CSR_VALUE) != 0) != inverted;
    high = plus > (high ? minus - 0.010 * (c >> COMP_CSR_HYST_Pos & 7) : minus);
    c = high != inverted ? c | COMP_CSR_VALUE : c & ~COMP_CSR_VALUE;
  }
  g_comp_next = any ? now + llround(COMP_STEP_NS * 1e-9 * 2 * g_fsys) : INT64_MAX;
}
#endif
static bool breakActive() {
  const uint32_t b = raw(TIM1->BDTR);
  const bool high = b & TIM_BDTR_BKP;
  bool active = false;
#ifdef BREAK_SOURCES
  const uint32_t from = raw(BREAK_SOURCES);
  const bool pin = from & 1;
#else
  const uint32_t from = 1;
  const bool pin = true;
#endif
  if (pin) {
    const auto e = g_ext.find(pinKey(PB_12));
    const PinMode m = pinModeOf(GPIOB, 12);
#ifdef GPIO_F1
    const bool wired = !m.out;  // the pin as an input
#else
    const bool wired = m.af && (raw(GPIOB->AFR[1]) >> 16 & 15) ==
#if defined(STM32G4xx) || defined(STM32F3xx)
        6;
#elif defined(CORTEX_M0) || defined(GD32F1x0)
        2;
#else
        1;
#endif
#endif
    if (wired && (e == g_ext.end() ? m.up : e->second) == high) active = true;  // a pin left alone is low here
  }
#ifdef STM32G4xx
  if (from & TIM1_AF1_BKINP) unsupported("BKIN inverted by TIM1_AF1");
  for (int k = 0; k < 4; k++)
    if (from & TIM1_AF1_BKCMP1E << k) {
      const bool inverted = k < 3 && (from & TIM1_AF1_BKCMP1P << k);
      if ((((raw(COMPS[k].c->CSR) & COMP_CSR_VALUE) != 0) != inverted) == high) active = true;
    }
#else
  if (from & ~1u) unsupported("break by a comparator on this processor");
#endif
  return active;
}
static void breakCheck() {
  uint32_t& b = raw(TIM1->BDTR);
  if (!(b & TIM_BDTR_BKE)) return;
  if (b & TIM_BDTR_AOE) unsupported("outputs that come back alone after a break");
#ifdef TIM_BDTR_BKF
  if (b & TIM_BDTR_BKF) unsupported("filter of the break");
#endif
  if (!breakActive()) return;
  b &= ~TIM_BDTR_MOE;
  raw(TIM1->SR) |= TIM_SR_BIF;
}
static void breakWritten(uintptr_t a, int64_t now) {  // a register of the break has just been written
#ifdef STM32G4xx
  for (const Comp& x : COMPS) if (a == (uintptr_t)x.c) { compRun(now); breakCheck(); return; }
#endif
#ifdef TIM_BDTR_BK2E
  if (a == (uintptr_t)&TIM1->BDTR && (raw(TIM1->BDTR) & TIM_BDTR_BK2E)) unsupported("second break input");
#endif
  if (a == (uintptr_t)&TIM1->BDTR) breakCheck();
#ifdef BREAK_SOURCES
  if (a == (uintptr_t)&BREAK_SOURCES) breakCheck();
#endif
}

// ---------------------------------------------------------------- watchdog
#ifdef STM32H7xx
#define WATCHDOG IWDG1
#else
#define WATCHDOG IWDG
#endif
#ifdef STM32F1xx
static const double LSI = 40e3;  // 30 to 60 kHz on a real one
#else
static const double LSI = 32e3;
#endif
void (*sim_on_reset)(double t) = nullptr;
static int64_t g_dog = INT64_MAX;
static bool g_dog_open = false;
static bool isDog(uintptr_t p) { return p >= (uintptr_t)WATCHDOG && p < (uintptr_t)WATCHDOG + 0x14; }
static void dogReload(int64_t now) {
  g_dog = now + llround(((raw(WATCHDOG->RLR) & 0xfff) + 1) * (double)(4 << std::min<uint32_t>(raw(WATCHDOG->PR) & 7, 6)) / LSI * 2 * g_fsys);
}
static void dogWrite(uintptr_t p, uint32_t v, int64_t now) {
  if (p == (uintptr_t)&WATCHDOG->KR) {
    g_dog_open = v == 0x5555;
    if (v == 0xCCCC || (v == 0xAAAA && g_dog != INT64_MAX)) dogReload(now);
    return;
  }
  if (p == (uintptr_t)&WATCHDOG->SR || !g_dog_open) return;
#ifdef IWDG_WINR_WIN
  if (p == (uintptr_t)&WATCHDOG->WINR) {
    if (v != 0xfff) unsupported("window of the watchdog");
    if (g_dog != INT64_MAX) dogReload(now);
  }
#endif
  at(p) = v;
}
static void dogBite(int64_t now) {
  for (auto& x : g_tim) raw(x.second.t->CR1) = raw(x.second.t->CCER) = raw(x.second.t->BDTR) = 0;  // every register goes back to its reset value
  if (sim_on_reset) sim_on_reset(toS(now)); else simEvent("mcu_watchdog", 0, "the watchdog resets the processor");
  sim_end();
}

static int64_t protectNext() {
#ifdef STM32G4xx
  return std::min(g_comp_next, g_dog);
#else
  return g_dog;
#endif
}
static void protectEvent(int64_t now) {
#ifdef STM32G4xx
  if (g_comp_next <= now) { compRun(now); breakCheck(); return; }
#endif
  if (g_dog <= now) dogBite(now);
}
static void protectStart() {
#ifdef BREAK_SOURCES
  raw(BREAK_SOURCES) = 1;  // BKINE
#endif
  raw(WATCHDOG->RLR) = 0xfff;
#ifdef IWDG_WINR_WIN
  raw(WATCHDOG->WINR) = 0xfff;
#endif
}
