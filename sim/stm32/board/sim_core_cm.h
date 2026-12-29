// Stands for core_cm3.h / core_cm4.h of ARM: the few functions of the processor itself that the code of ST uses.
#pragma once
#include <stdint.h>
#include "sim_reg.h"
#define _Static_assert static_assert
#define __I volatile const
#define __O volatile
#define __IO volatile
#define __IM volatile const
#define __OM volatile
#define __IOM volatile
#define __ASM(x)
#define __STATIC_INLINE static inline
#define __STATIC_FORCEINLINE static inline
#define __INLINE inline
#define __WEAK __attribute__((weak))
#define __PACKED __attribute__((packed))
#define __ALIGNED(x) __attribute__((aligned(x)))
#define __NOP() ((void)0)
#define __WFI() ((void)0)
#define __WFE() ((void)0)
#define __SEV() ((void)0)
#define __DSB() ((void)0)
#define __ISB() ((void)0)
#define __DMB() ((void)0)
#define __BKPT(x) ((void)0)
#define __CLZ(x) ((x) ? (uint8_t)__builtin_clz(x) : 32)
#define __LDREXW(p) ((uint32_t)*(p))
#define __STREXW(x, p) ((*(p) = (x)), 0u)
#define __LDREXH(p) (*(p))
#define __STREXH(x, p) ((*(p) = (uint16_t)(x)), 0u)
static inline uint32_t __RBIT(uint32_t x) { uint32_t r = 0; for (int i = 0; i < 32; i++) r |= (x >> i & 1u) << (31 - i); return r; }
extern "C" {
void __disable_irq(void);
void __enable_irq(void);
uint32_t __get_PRIMASK(void);
void __set_PRIMASK(uint32_t x);
}
struct SimScb { uint32_t CPUID, ICSR, VTOR, AIRCR, SCR, CCR, CPACR; };
struct SimSysTick { uint32_t CTRL, LOAD, VAL, CALIB; };
inline SimScb sim_scb;
inline SimSysTick sim_systick;
#define SCB (&sim_scb)
#define SysTick (&sim_systick)
#define SCB_SCR_SLEEPDEEP_Msk 4u
#define SCB_SCR_SLEEPONEXIT_Msk 2u
#define SCB_SCR_SEVONPEND_Msk 16u
