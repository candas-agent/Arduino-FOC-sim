// Simulated STM32F103 timers, for sketches/targeted_stm32 only: the few functions of the STM32 HAL / LL libraries and of
// the STM32 Arduino core that the library's STM32 driver code (src/drivers/hardware_specific/stm32) calls, writing real
// register bits in plain memory. pinSignal() then says what a pin does over one PWM period, from the registers alone, as
// the reference manual describes them (RM0008: output compare modes, complementary outputs and dead time, table 83).
// Nothing here decides which timer or mode is right: that is the library's code, and the sketch judges it.
// A library version that calls another HAL / LL function does not compile until it is added here.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <map>
#include <vector>

#define _STM32_DEF_
#define STM32F1xx
#define STM32F103xE
#define STM32F1xx_HAL_TIM_H
#define STM32_CORE_VERSION_MAJOR 2
#define STM32_CORE_VERSION_MINOR 7

// ---------------------------------------------------------------- registers
struct TIM_TypeDef {
  volatile uint32_t CR1, CR2, SMCR, DIER, SR, EGR, CCMR1, CCMR2, CCER, CNT, PSC, ARR, RCR, CCR1, CCR2, CCR3, CCR4, BDTR, DCR, DMAR;
};
inline TIM_TypeDef sim_tim[9];
#define TIM1_BASE 1
#define TIM2_BASE 2
#define TIM3_BASE 3
#define TIM4_BASE 4
#define TIM5_BASE 5
#define TIM8_BASE 8
#define TIM1 (&sim_tim[1])
#define TIM2 (&sim_tim[2])
#define TIM3 (&sim_tim[3])
#define TIM4 (&sim_tim[4])
#define TIM5 (&sim_tim[5])
#define TIM8 (&sim_tim[8])
inline int simTimNumber(const TIM_TypeDef* t) { return (int)(t - sim_tim); }
static inline bool simAdvanced(const TIM_TypeDef* t) { return t == TIM1 || t == TIM8; }
#define IS_TIM_BREAK_INSTANCE(t) simAdvanced(t)
#define IS_TIM_MASTER_INSTANCE(t) ((t) != nullptr)
#define TIM_CR1_CEN 0x0001u
#define TIM_CR1_UDIS 0x0002u
#define TIM_CR1_DIR 0x0010u
#define TIM_CR1_CMS 0x0060u
#define TIM_CR1_ARPE 0x0080u
#define TIM_CR1_CKD 0x0300u
#define TIM_CR2_MMS 0x0070u
#define TIM_CR2_OIS1 0x0100u
#define TIM_SMCR_SMS 0x0007u
#define TIM_SMCR_TS 0x0070u
#define TIM_CCER_CC1NE 0x0004u
#define TIM_RCR_REP 0xFFu
#define TIM_BDTR_DTG 0x00FFu
#define TIM_BDTR_OSSI 0x0400u
#define TIM_BDTR_OSSR 0x0800u
#define TIM_BDTR_MOE 0x8000u
#define TIM_EVENTSOURCE_UPDATE 0x0001u

// ---------------------------------------------------------------- HAL
typedef enum { HAL_OK = 0, HAL_ERROR } HAL_StatusTypeDef;
typedef enum { HAL_UNLOCKED = 0, HAL_LOCKED } HAL_LockTypeDef;
typedef enum { HAL_TIM_STATE_RESET = 0, HAL_TIM_STATE_READY } HAL_TIM_StateTypeDef;
typedef enum { HAL_TIM_ACTIVE_CHANNEL_CLEARED = 0 } HAL_TIM_ActiveChannel;
typedef struct DMA_HandleTypeDef DMA_HandleTypeDef;
typedef struct { uint32_t Prescaler, CounterMode, Period, ClockDivision, RepetitionCounter, AutoReloadPreload; } TIM_Base_InitTypeDef;
typedef struct { uint32_t OCMode, Pulse, OCPolarity, OCNPolarity, OCFastMode, OCIdleState, OCNIdleState; } TIM_OC_InitTypeDef;
typedef struct {
  TIM_TypeDef* Instance;
  TIM_Base_InitTypeDef Init;
  HAL_TIM_ActiveChannel Channel;
  DMA_HandleTypeDef* hdma[7];
  HAL_LockTypeDef Lock;
  volatile HAL_TIM_StateTypeDef State;
} TIM_HandleTypeDef;
#define TIM_CHANNEL_1 0x0u
#define TIM_CHANNEL_2 0x4u
#define TIM_CHANNEL_3 0x8u
#define TIM_CHANNEL_4 0xCu
#define TIM_COUNTERMODE_CENTERALIGNED1 0x20u
#define TIM_COUNTERMODE_CENTERALIGNED2 0x40u
#define TIM_COUNTERMODE_CENTERALIGNED3 0x60u
#define TIM_CLOCKDIVISION_DIV1 0u
#define TIM_AUTORELOAD_PRELOAD_ENABLE TIM_CR1_ARPE
#define TIM_OCMODE_PWM1 0x60u
#define TIM_OCMODE_PWM2 0x70u
#define TIM_OCPOLARITY_HIGH 0u
#define TIM_OCPOLARITY_LOW 2u
#define TIM_OCNPOLARITY_HIGH 0u
#define TIM_OCNPOLARITY_LOW 8u
#define TIM_OCFAST_DISABLE 0u
#define TIM_OCIDLESTATE_RESET 0u
#define TIM_OCIDLESTATE_SET 0x100u
#define TIM_OCNIDLESTATE_RESET 0u
#define TIM_OCNIDLESTATE_SET 0x200u
inline HAL_StatusTypeDef HAL_TIM_Base_Init(TIM_HandleTypeDef* h) {
  TIM_TypeDef* t = h->Instance;
  t->CR1 = (t->CR1 & ~(TIM_CR1_CMS | TIM_CR1_DIR | TIM_CR1_CKD | TIM_CR1_ARPE)) | h->Init.CounterMode | h->Init.ClockDivision | h->Init.AutoReloadPreload;
  t->ARR = h->Init.Period; t->PSC = h->Init.Prescaler;
  if (simAdvanced(t)) t->RCR = h->Init.RepetitionCounter;
  t->EGR = TIM_EVENTSOURCE_UPDATE;
  return HAL_OK;
}
inline volatile uint32_t* simCcr(TIM_TypeDef* t, int ch) { return ch == 1 ? &t->CCR1 : ch == 2 ? &t->CCR2 : ch == 3 ? &t->CCR3 : &t->CCR4; }
// as the HAL: switches the channel (and its complementary output) off, then sets its mode, polarity and compare value
inline HAL_StatusTypeDef HAL_TIM_PWM_ConfigChannel(TIM_HandleTypeDef* h, const TIM_OC_InitTypeDef* c, uint32_t channel) {
  if (channel > TIM_CHANNEL_4) return HAL_ERROR;
  TIM_TypeDef* t = h->Instance;
  const int k = (int)channel / 4;  // 0..3
  t->CCER = t->CCER & ~(0xFu << 4 * k);
  t->CCER = t->CCER | c->OCPolarity << 4 * k;
  if (simAdvanced(t) && k < 3) {
    t->CCER = t->CCER | c->OCNPolarity << 4 * k;
    t->CR2 = (t->CR2 & ~(0x300u << 2 * k)) | (c->OCIdleState | c->OCNIdleState) << 2 * k;
  }
  volatile uint32_t& m = k < 2 ? t->CCMR1 : t->CCMR2;
  const int s = k % 2 * 8;
  m = (m & ~(0xFFu << s)) | (c->OCMode | 0x8u) << s;  // OCxPE: preload
  *simCcr(t, k + 1) = c->Pulse;
  return HAL_OK;
}
#define __HAL_TIM_MOE_ENABLE(h) ((h)->Instance->BDTR = (h)->Instance->BDTR | TIM_BDTR_MOE)
#define __HAL_TIM_SET_AUTORELOAD(h, v) ((h)->Instance->ARR = (v), (h)->Init.Period = (v))
#define __HAL_TIM_GET_AUTORELOAD(h) ((h)->Instance->ARR)
#define __HAL_TIM_GET_COMPARE(h, ch) (*simCcr((h)->Instance, (int)(ch) / 4 + 1))
#define __HAL_TIM_SET_COMPARE(h, ch, v) (*simCcr((h)->Instance, (int)(ch) / 4 + 1) = (v))
#define __HAL_TIM_IS_TIM_COUNTING_DOWN(h) (((h)->Instance->CR1 & TIM_CR1_DIR) != 0)
#define LL_TIM_COUNTERDIRECTION_UP 0x0U
#define LL_TIM_COUNTERDIRECTION_DOWN TIM_CR1_DIR
inline uint32_t LL_TIM_GetDirection(const TIM_TypeDef* t) { return t->CR1 & TIM_CR1_DIR; }
// clocks of an F103 at 72 MHz: APB1 36 MHz (its timers at twice that), APB2 72 MHz
typedef struct { uint32_t ClockType, SYSCLKSource, AHBCLKDivider, APB1CLKDivider, APB2CLKDivider; } RCC_ClkInitTypeDef;
#define RCC_HCLK_DIV1 0u
#define RCC_HCLK_DIV2 0x400u
#define RCC_HCLK_DIV4 0x500u
#define RCC_HCLK_DIV8 0x600u
#define RCC_HCLK_DIV16 0x700u
inline void HAL_RCC_GetClockConfig(RCC_ClkInitTypeDef* c, uint32_t* latency) { c->APB1CLKDivider = RCC_HCLK_DIV2; c->APB2CLKDivider = RCC_HCLK_DIV1; *latency = 2; }
inline uint32_t HAL_RCC_GetPCLK1Freq() { return 36000000; }
inline uint32_t HAL_RCC_GetPCLK2Freq() { return 72000000; }
inline uint32_t HAL_RCC_GetHCLKFreq() { return 72000000; }
static const double SIM_TIM_CLOCK = 72e6;

// ---------------------------------------------------------------- LL
#define LL_TIM_CHANNEL_CH1 0x0001u
#define LL_TIM_CHANNEL_CH1N 0x0004u
#define LL_TIM_CHANNEL_CH2 0x0010u
#define LL_TIM_CHANNEL_CH2N 0x0040u
#define LL_TIM_CHANNEL_CH3 0x0100u
#define LL_TIM_CHANNEL_CH3N 0x0400u
#define LL_TIM_CHANNEL_CH4 0x1000u
#define LL_TIM_OSSI_DISABLE 0u
#define LL_TIM_OSSI_ENABLE TIM_BDTR_OSSI
#define LL_TIM_OSSR_DISABLE 0u
#define LL_TIM_OSSR_ENABLE TIM_BDTR_OSSR
#define LL_TIM_TRGO_RESET 0x00u
#define LL_TIM_TRGO_ENABLE 0x10u
#define LL_TIM_TRGO_UPDATE 0x20u
#define LL_TIM_TS_ITR0 0x00u
#define LL_TIM_TS_ITR1 0x10u
#define LL_TIM_TS_ITR2 0x20u
#define LL_TIM_TS_ITR3 0x30u
#define LL_TIM_SLAVEMODE_DISABLED 0u
#define LL_TIM_SLAVEMODE_RESET 4u
#define LL_TIM_SLAVEMODE_GATED 5u
#define LL_TIM_SLAVEMODE_TRIGGER 6u
inline void LL_TIM_EnableCounter(TIM_TypeDef* t) { t->CR1 = t->CR1 | TIM_CR1_CEN; }
inline void LL_TIM_DisableCounter(TIM_TypeDef* t) { t->CR1 = t->CR1 & ~TIM_CR1_CEN; }
inline uint32_t LL_TIM_IsEnabledCounter(const TIM_TypeDef* t) { return t->CR1 & TIM_CR1_CEN; }
inline void LL_TIM_EnableUpdateEvent(TIM_TypeDef* t) { t->CR1 = t->CR1 & ~TIM_CR1_UDIS; }
inline void LL_TIM_DisableUpdateEvent(TIM_TypeDef* t) { t->CR1 = t->CR1 | TIM_CR1_UDIS; }
inline void LL_TIM_GenerateEvent_UPDATE(TIM_TypeDef* t) { t->EGR = TIM_EVENTSOURCE_UPDATE; }
inline void LL_TIM_SetPrescaler(TIM_TypeDef* t, uint32_t v) { t->PSC = v; }
inline uint32_t LL_TIM_GetPrescaler(const TIM_TypeDef* t) { return t->PSC; }
inline void LL_TIM_SetAutoReload(TIM_TypeDef* t, uint32_t v) { t->ARR = v; }
inline uint32_t LL_TIM_GetAutoReload(const TIM_TypeDef* t) { return t->ARR; }
inline uint32_t LL_TIM_GetClockDivision(const TIM_TypeDef* t) { return t->CR1 & TIM_CR1_CKD; }
inline void LL_TIM_CC_EnableChannel(TIM_TypeDef* t, uint32_t ch) { t->CCER = t->CCER | ch; }
inline void LL_TIM_CC_DisableChannel(TIM_TypeDef* t, uint32_t ch) { t->CCER = t->CCER & ~ch; }
inline uint32_t LL_TIM_CC_IsEnabledChannel(const TIM_TypeDef* t, uint32_t ch) { return (t->CCER & ch) == ch; }
inline void LL_TIM_OC_EnablePreload(TIM_TypeDef* t, uint32_t ch) {
  for (int k = 0; k < 4; k++) if (ch & 0x5u << 4 * k) { volatile uint32_t& m = k < 2 ? t->CCMR1 : t->CCMR2; m = m | 0x8u << k % 2 * 8; }
}
inline void LL_TIM_OC_SetDeadTime(TIM_TypeDef* t, uint32_t v) { t->BDTR = (t->BDTR & ~TIM_BDTR_DTG) | (v & TIM_BDTR_DTG); }
inline void LL_TIM_SetOffStates(TIM_TypeDef* t, uint32_t ossi, uint32_t ossr) { t->BDTR = (t->BDTR & ~(TIM_BDTR_OSSI | TIM_BDTR_OSSR)) | ossi | ossr; }
inline void LL_TIM_EnableAllOutputs(TIM_TypeDef* t) { t->BDTR = t->BDTR | TIM_BDTR_MOE; }
inline void LL_TIM_DisableAllOutputs(TIM_TypeDef* t) { t->BDTR = t->BDTR & ~TIM_BDTR_MOE; }
inline void LL_TIM_SetSlaveMode(TIM_TypeDef* t, uint32_t m) { t->SMCR = (t->SMCR & ~TIM_SMCR_SMS) | m; }
inline void LL_TIM_SetTriggerInput(TIM_TypeDef* t, uint32_t s) { t->SMCR = (t->SMCR & ~TIM_SMCR_TS) | s; }
inline void LL_TIM_SetTriggerOutput(TIM_TypeDef* t, uint32_t o) { t->CR2 = (t->CR2 & ~TIM_CR2_MMS) | o; }
inline void LL_TIM_EnableMasterSlaveMode(TIM_TypeDef* t) { t->SMCR = t->SMCR | 0x80u; }
// dead time in register steps (DTG, four ranges) for ns nanoseconds; 0 when it is too long
inline uint32_t __LL_TIM_CALC_DEADTIME(uint32_t clk, uint32_t ckd, uint32_t ns) {
  const uint32_t mhz = clk / 1000000u;
  if (!mhz) return 0;
  const uint64_t dts = (uint64_t)1000000u / mhz * (ckd == 0 ? 1 : ckd == 0x100u ? 2 : 4), ps = (uint64_t)ns * 1000u;  // [ps]
  if (ps < 128 * dts) return (uint32_t)(ps / dts) & 0x7F;
  if (ps < 128 * 2 * dts) return 0x80u | (((uint32_t)(ps / (2 * dts)) - 64) & 0x3F);
  if (ps < 64 * 8 * dts) return 0xC0u | (((uint32_t)(ps / (8 * dts)) - 32) & 0x1F);
  if (ps < 64 * 16 * dts) return 0xE0u | (((uint32_t)(ps / (16 * dts)) - 32) & 0x1F);
  return 0;
}

// ---------------------------------------------------------------- Arduino core: pins and clocks
typedef int PinName;  // port * 16 + number, plus ALT1, ALT2... for the other timers of the same pin
#define NC (-1)
#define ALTX_MASK 0x700
#define ALT1 0x100
#define ALT2 0x200
#define ALT3 0x300
typedef struct { PinName pin; void* peripheral; int function; } PinMap;
#define STM_PIN_CHANNEL(X) (((X) >> 15) & 0x1F)
#define STM_PIN_INVERTED(X) (((X) >> 20) & 0x01)
inline const PinMap* sim_pin_map = nullptr;  // the timer table of the simulated board, set by the sketch
#define PinMap_TIM sim_pin_map
#define digitalPinToPinName(p) ((PinName)(p))
inline std::map<int, const PinMap*> sim_pin_af;  // timer output really connected to each pin
inline void pinmap_pinout(PinName pin, const PinMap* map) {
  for (const PinMap* m = map; m->pin != NC; m++) if (m->pin == pin) { sim_pin_af[pin & ~ALTX_MASK] = m; return; }
}
inline void enableTimerClock(TIM_TypeDef*) {}
inline void enableTimerClock(TIM_HandleTypeDef*) {}
inline uint8_t getTimerClkSrc(TIM_TypeDef* t) { return simAdvanced(t) ? 2 : 1; }

// ---------------------------------------------------------------- what the registers do on the pins
inline void simTimersReset() { for (auto& t : sim_tim) t = TIM_TypeDef(); sim_pin_af.clear(); }
inline double simDeadTicks(uint32_t bdtr) {
  const uint32_t g = bdtr & TIM_BDTR_DTG;
  return g < 0x80 ? g : g < 0xC0 ? (64 + (g & 0x3F)) * 2 : g < 0xE0 ? (32 + (g & 0x1F)) * 8 : (32 + (g & 0x1F)) * 16;
}
// level of the pin at each counter step of one centre-aligned PWM period (true = high); empty: the pin is not driven by
// a timer output, or its channel is off (the pin is then at its inactive level)
inline std::vector<char> pinSignal(int pin) {
  auto it = sim_pin_af.find(pin);
  if (it == sim_pin_af.end()) return {};
  TIM_TypeDef* t = (TIM_TypeDef*)it->second->peripheral;
  const int ch = STM_PIN_CHANNEL(it->second->function), k = ch - 1;
  const bool n = STM_PIN_INVERTED(it->second->function);
  const uint32_t e = t->CCER >> 4 * k;
  const bool on = e & 1, on_n = simAdvanced(t) && (e & 4);
  if (!(n ? on_n : on) || (simAdvanced(t) && !(t->BDTR & TIM_BDTR_MOE))) return {};
  const uint32_t mode = (k < 2 ? t->CCMR1 : t->CCMR2) >> (k % 2 * 8) & 0x70;
  const long top = t->ARR, ccr = (long)*simCcr(t, ch), T = 2 * top;
  std::vector<char> ref(T);
  for (long i = 0; i < T; i++) {
    const long cnt = i < top ? i : T - i;
    bool x = ccr > top ? true : ccr == 0 ? false : i < top ? cnt < ccr : cnt <= ccr;
    if (mode == TIM_OCMODE_PWM2) x = !x;
    ref[i] = x;
  }
  // both outputs of a channel on: complementary, each switching on is delayed by the dead time; one alone follows the
  // reference (the complementary output too: it is then not inverted)
  std::vector<char> out(T);
  const bool both = on && on_n, want = !(both && n);
  const long dt = both ? (long)(simDeadTicks(t->BDTR) / (t->PSC + 1.0) + 0.999) : 0;
  long since = 0;
  for (int pass = 0; pass < 2; pass++)
    for (long i = 0; i < T; i++) {
      since = (ref[i] != 0) == want ? since + 1 : 0;
      out[i] = since > dt;
    }
  const bool low = e & (n ? 8 : 2);
  if (low) for (char& x : out) x = !x;
  return out;
}
