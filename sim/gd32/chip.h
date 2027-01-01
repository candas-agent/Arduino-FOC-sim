// The simulated GD32F130 for sim/stm32/board/mcu.cpp, which includes it once, after the headers of a STM32F103. The peripherals of this
// processor are laid out as those of ST, under other names (GD32F1x0 User Manual and the headers of GigaDevice):
//   as on a STM32F1   TIMER0 to TIMER2 (TIM1 to TIM3), one ADC, I2C0 and I2C1, SPI0, watchdog, the lines of the interrupts of the pins
//   as on a STM32F0   the pins (modes, alternate functions), the clocks, USART0 and USART1, the numbers of the interrupts
// The code of GigaDevice and of its Arduino core does not see this file: it has its own headers, and comes here through its registers.
#undef ADC2
#undef TIM4
#undef USART3
// ---- pins
struct GpioF0 { SimReg MODER, OTYPER, OSPEEDR, PUPDR, IDR, ODR, BSRR, LCKR, AFR[2], BRR; };
#define GPIO_TypeDef GpioF0
#undef GPIOA_BASE
#undef GPIOA
#undef GPIOB
#define GPIOA_BASE 0x48000000u
#define GPIOA ((GpioF0*)GPIOA_BASE)
#define GPIOB ((GpioF0*)(GPIOA_BASE + 0x400u))
// ---- serial port: USART1 of GigaDevice is USART2 of ST, at the same address
struct UsartF0 { SimReg CR1, CR2, CR3, BRR, GTPR, RTOR, RQR, ISR, ICR, RDR, TDR; };
#define USART_TypeDef UsartF0
#undef USART2
#define USART2 ((UsartF0*)USART2_BASE)
#undef USART_CR1_UE
#undef USART_CR1_RE
#undef USART_CR1_TE
#undef USART_CR3_EIE
#undef USART_CR3_DMAR
#undef USART_CR3_DMAT
#undef USART_CR2_STOP_1
#define USART_CR1_UE 1u
#define USART_CR1_RE 4u
#define USART_CR1_TE 8u
#define USART_CR1_M0 0x1000u
#define USART_CR1_OVER8 0x8000u
#define USART_CR2_STOP_1 0x2000u
#define USART_CR3_EIE 1u
#define USART_CR3_DMAR 0x40u
#define USART_CR3_DMAT 0x80u
#define USART_RQR_RXFRQ 8u
#define USART_ISR_RXNE 0x20u
#define USART_ISR_TEACK 0x200000u
#define USART_ISR_REACK 0x400000u
#define __HAL_RCC_GET_USART2_SOURCE() 0  // no other clock than APB1
// ---- interrupts: the numbers, and the names of the handlers
#undef ADC1_2_IRQn
#define EXTI0_1_IRQn ((IRQn_Type)5)
#define EXTI2_3_IRQn ((IRQn_Type)6)
#define EXTI4_15_IRQn ((IRQn_Type)7)
#define ADC1_2_IRQn ((IRQn_Type)12)
#define I2C1_EV_IRQn ((IRQn_Type)23)
#define I2C2_EV_IRQn ((IRQn_Type)24)
#define USART2_IRQn ((IRQn_Type)28)
#define I2C1_ER_IRQn ((IRQn_Type)32)
#define I2C2_ER_IRQn ((IRQn_Type)34)
#define ADC1_2_IRQHandler ADC_CMP_IRQHandler
extern "C" {
void I2C1_EV_IRQHandler(void) __asm__("I2C0_EV_IRQHandler");
void I2C1_ER_IRQHandler(void) __asm__("I2C0_ER_IRQHandler");
void I2C2_EV_IRQHandler(void) __asm__("I2C1_EV_IRQHandler");
void I2C2_ER_IRQHandler(void) __asm__("I2C1_ER_IRQHandler");
void USART2_IRQHandler(void) __asm__("USART1_IRQHandler");
void SysTick_Handler(void);
void SystemInit(void);
void systick_config(void);
// ---- clocks: computed by the code of GigaDevice from the registers
uint32_t rcu_clock_freq_get(int which);  // rcu_clock_freq_enum: system, AHB, APB1, APB2, ADC
extern uint32_t SystemCoreClock;
}
#define HAL_RCC_GetSysClockFreq() rcu_clock_freq_get(0)
#define HAL_RCC_GetHCLKFreq() rcu_clock_freq_get(1)
#define HAL_RCC_GetPCLK1Freq() rcu_clock_freq_get(2)
#define HAL_RCC_GetPCLK2Freq() rcu_clock_freq_get(3)
#define HAL_RCCEx_GetPeriphCLKFreq(x) rcu_clock_freq_get(4)
#define getTimerClkSrc(t) ((t) == TIM1 ? 2 : 1)
#define spi_getClkFreqInst(x) rcu_clock_freq_get(3)
// ---- the tables of the pins of its Arduino core, in the form of those of ST
#undef digitalPinToPinName
extern "C" const PinName digital_pins[];
#define digitalPinToPinName(p) ((uint32_t)(p) < 39 ? digital_pins[p] : NC)
#undef PinMap_PWM
extern const PinMap PinMap_PWM[];
// the timers of the chip that this simulator does not have: TIMER5, 13 to 16
#undef IS_TIM_INSTANCE
#define IS_TIM_INSTANCE(t) ((uintptr_t)(t) == 0x40001000 || (uintptr_t)(t) == 0x40002000 || ((uintptr_t)(t) >= 0x40014000 && (uintptr_t)(t) < 0x40014C00))
// The core does not say which outputs are the complementary ones (TIMER0_CH0_ON...), but in the comments of the table: from the datasheet
static bool complementary(PinName p, int af) {
  return (af == 2 && (p == PA_7 || p == PB_0 || p == PB_1 || p == PB_13 || p == PB_14 || p == PB_15 || p == PB_6 || p == PB_7)) || (af == 3 && p == PB_15);
}
static const PinMap* stMap(const PinMap* from, bool timer) {
  static std::vector<PinMap> maps[2];
  std::vector<PinMap>& v = maps[timer];
  if (v.empty())
    for (const PinMap* m = from;; m++) {
      const int f = m->function, af = f >> 15 & 15, channel = f >> 19 & 31;
      v.push_back({m->pin, m->peripheral, m->pin == NC ? 0 : timer ? (int)STM_PIN_DATA_EXT(STM_MODE_AF_PP, GPIO_NOPULL, af, channel + 1, complementary(m->pin, af))
                                                                   : (int)STM_PIN_DATA_EXT(STM_MODE_ANALOG, GPIO_NOPULL, 0, channel, 0)});
      if (m->pin == NC) break;
    }
  return v.data();
}
static const PinMap* gdAdcMap() { return stMap(PinMap_ADC, false); }
static const PinMap* gdTimMap() { return stMap(PinMap_PWM, true); }
