// Stands for core_cm3.h of ARM for the code of GigaDevice, which writes to the registers of the interrupt controller and of the 1 ms clock itself.
#pragma once
#include "../../stm32/board/sim_core_cm.h"
#undef SysTick
extern "C++" {
void simNvic(int what, int irq, uint32_t value);  // mcu.cpp. what: 0 priority, 1 enable, 2 disable
uint32_t simSysTickRead(int what);                // 0 CTRL, 1 LOAD, 2 VAL
uint32_t SysTick_Config(uint32_t ticks);
uint32_t simAlternate(int pin, uint32_t af, uint32_t mode);  // GD_GPIO_AF[af] of the core, and what lies after its end
void simSlowFlash();
template <int what> struct SimNvicBits {          // ISER, ICER: one bit for each interrupt
  struct Word { int n; void operator=(uint32_t v) { for (int k = 0; k < 32; k++) if (v >> k & 1) simNvic(what, 32 * n + k, 1); } };
  Word operator[](int n) const { return {n}; }
};
struct SimNvicPriorities {
  struct Byte { int n; void operator=(uint8_t v) { simNvic(0, n, v >> 4); } };  // 4 bits are wired
  Byte operator[](int n) const { return {n}; }
};
struct SimNvic { SimNvicBits<1> ISER; SimNvicBits<2> ICER; SimNvicPriorities IP; };
inline SimNvic sim_nvic;
#define NVIC (&sim_nvic)
inline void NVIC_ClearPendingIRQ(int) {}  // an interrupt waits here as long as its flag is set
template <int what> struct SimTickReg {
  operator uint32_t() const { return simSysTickRead(what); }
  void operator|=(uint32_t) {}
  void operator&=(uint32_t) {}
};
struct SimTicks { SimTickReg<0> CTRL; SimTickReg<1> LOAD; SimTickReg<2> VAL; };
inline SimTicks sim_ticks;
#define SysTick (&sim_ticks)
#define NVIC_SetPriority(irq, x) simNvic(0, irq, x)
#define NVIC_EnableIRQ(irq) simNvic(1, irq, 1)
#define NVIC_DisableIRQ(irq) simNvic(2, irq, 1)
}
