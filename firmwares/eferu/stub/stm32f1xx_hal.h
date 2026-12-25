// Minimal stand-in for the STM32F1 HAL: just what the EFeru sources (bldc.c, util.c, main.c, the generated controller)
// touch. Registers are plain variables, read and written by harness.cpp.
#pragma once
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct { volatile uint32_t IDR, ODR, BSRR, BRR; } GPIO_TypeDef;
typedef struct { volatile uint32_t CR1, SR, CCER, CCR1, CCR2, CCR3, CCR4, BDTR, CNT, RCR; } TIM_TypeDef;
typedef struct { volatile uint32_t SR, CR1, CR2, JSQR, JDR1; } ADC_TypeDef;
typedef struct { volatile uint32_t ISR, IFCR; } DMA_TypeDef;
extern GPIO_TypeDef sim_gpioa, sim_gpiob, sim_gpioc;
extern TIM_TypeDef sim_tim1, sim_tim2, sim_tim8;
extern DMA_TypeDef sim_dma1;
#define GPIOA (&sim_gpioa)
#define GPIOB (&sim_gpiob)
#define GPIOC (&sim_gpioc)
#define TIM1 (&sim_tim1)
#define TIM2 (&sim_tim2)
#define TIM8 (&sim_tim8)
#define DMA1 (&sim_dma1)
#define TIM_BDTR_MOE 0x8000u
#define TIM_BDTR_AOE 0x4000u
#define TIM_SR_UIF 0x1u
#define TIM_SR_BIF 0x80u
#define TIM_CCER_CC1E 0x1u
#define TIM_CCER_CC1NE 0x4u
#define TIM_CCER_CC2E 0x10u
#define TIM_CCER_CC2NE 0x40u
#define TIM_CCER_CC3E 0x100u
#define TIM_CCER_CC3NE 0x400u
// injected ADC conversions, one motor at a time (firmwares that alternate between the motors)
extern ADC_TypeDef sim_adc1, sim_adc2, sim_adc3;
#define ADC1 (&sim_adc1)
#define ADC2 (&sim_adc2)
#define ADC3 (&sim_adc3)
#define ADC_CR2_JEXTSEL 0x7000u
#define ADC_CR2_JEXTTRIG 0x8000u
#define ADC_CR2_EXTTRIG 0x100000u
#define ADC_CR2_SWSTART 0x400000u
#define ADC_SR_JEOC 0x4u
#define ADC_FLAG_JEOC 0x4u
#define ADC_FLAG_JSTRT 0x8u
#define ADC_JSQR_JSQ4_Pos 15
#define ADC1_2_3_EXTERNALTRIGINJEC_T1_CC4 0x1000u
#define ADC1_2_EXTERNALTRIGINJEC_T8_CC4 0x4000u
#define ADC3_EXTERNALTRIGINJEC_T8_CC4 0x2000u
enum { ADC_CHANNEL_0, ADC_CHANNEL_1, ADC_CHANNEL_2, ADC_CHANNEL_3, ADC_CHANNEL_10 = 10, ADC_CHANNEL_11, ADC_CHANNEL_12,
       ADC_CHANNEL_13, ADC_CHANNEL_14, ADC_CHANNEL_15 };
#define GPIO_BSRR_BS2 0x4u
#define GPIO_BRR_BR2 0x4u
typedef struct { volatile uint32_t CYCCNT, CTRL; } DWT_Type;
typedef struct { volatile uint32_t DEMCR; } CoreDebug_Type;
typedef struct { volatile uint32_t KR, PR, RLR, SR; } IWDG_TypeDef;
typedef struct { volatile uint32_t CR; } DBGMCU_TypeDef;
extern DWT_Type sim_dwt;
extern CoreDebug_Type sim_coredebug;
extern IWDG_TypeDef sim_iwdg;
extern DBGMCU_TypeDef sim_dbgmcu;
#define DWT (&sim_dwt)
#define CoreDebug (&sim_coredebug)
#define IWDG (&sim_iwdg)
#define DBGMCU (&sim_dbgmcu)
#define DBGMCU_CR_DBG_IWDG_STOP 0x100u
#define CoreDebug_DEMCR_TRCENA_Msk 0x1000000u
#define DWT_CTRL_CYCCNTENA_Msk 0x1u
#define HAL_MAX_DELAY 0xFFFFFFFFu
#define __IO volatile
extern uint32_t SystemCoreClock;
typedef struct { uint32_t CPUID, CFGR; } SimCore;  // an STM32F103 (not a GD32F103)
extern SimCore sim_core;
#define SCB (&sim_core)
#define RCC (&sim_core)
#define __disable_irq()
#define __enable_irq()
#define SET_BIT(r, b) ((r) |= (b))
#define READ_BIT(r, b) ((r) & (b))
#define WRITE_REG(r, v) ((r) &= (v))  // only used on status registers: writing 1 keeps a flag
#define MODIFY_REG(r, c, b) ((r) = ((r) & ~(c)) | (b))
#define DMA_IFCR_CTCIF1 0x2u
#define GPIO_PIN_0 0x0001
#define GPIO_PIN_1 0x0002
#define GPIO_PIN_2 0x0004
#define GPIO_PIN_3 0x0008
#define GPIO_PIN_4 0x0010
#define GPIO_PIN_5 0x0020
#define GPIO_PIN_6 0x0040
#define GPIO_PIN_7 0x0080
#define GPIO_PIN_8 0x0100
#define GPIO_PIN_9 0x0200
#define GPIO_PIN_10 0x0400
#define GPIO_PIN_11 0x0800
#define GPIO_PIN_12 0x1000
#define GPIO_PIN_13 0x2000
#define GPIO_PIN_14 0x4000
#define GPIO_PIN_15 0x8000
typedef enum { GPIO_PIN_RESET = 0, GPIO_PIN_SET } GPIO_PinState;
typedef enum { HAL_OK = 0, HAL_ERROR, HAL_BUSY, HAL_TIMEOUT } HAL_StatusTypeDef;

typedef struct { TIM_TypeDef *Instance; } TIM_HandleTypeDef;
typedef struct { ADC_TypeDef *Instance; } ADC_HandleTypeDef;
typedef struct { int x; } I2C_HandleTypeDef;
#define __HAL_ADC_CLEAR_FLAG(h, f) ((h)->Instance->SR = ~(uint32_t)(f))
typedef struct { uint8_t *buf; uint32_t len, pos; } DMA_HandleTypeDef;
typedef struct { DMA_HandleTypeDef *hdmarx, *hdmatx; struct { uint32_t CR1, CR3; } inst, *Instance; } UART_HandleTypeDef;
#define __HAL_DMA_GET_COUNTER(h) ((h)->len - (h)->pos)
#define CLEAR_BIT(r, b) ((r) &= ~(b))
#define USART_CR1_PEIE 0x100u
#define USART_CR3_EIE 0x1u

void HAL_Delay(uint32_t ms);       // the simulation runs meanwhile
uint32_t HAL_GetTick(void);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *p, uint16_t pin);
void HAL_GPIO_WritePin(GPIO_TypeDef *p, uint16_t pin, GPIO_PinState s);
void HAL_GPIO_TogglePin(GPIO_TypeDef *p, uint16_t pin);
HAL_StatusTypeDef HAL_UART_Receive_DMA(UART_HandleTypeDef *h, uint8_t *b, uint16_t n);
HAL_StatusTypeDef HAL_UART_Transmit_DMA(UART_HandleTypeDef *h, uint8_t *b, uint16_t n);
HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *h, uint8_t *b, uint16_t n, uint32_t t);
static inline HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef *h) { (void)h; return HAL_OK; }
static inline HAL_StatusTypeDef HAL_FLASH_Unlock(void) { return HAL_OK; }
static inline HAL_StatusTypeDef HAL_FLASH_Lock(void) { return HAL_OK; }
static inline HAL_StatusTypeDef HAL_Init(void) { return HAL_OK; }

// clock and interrupt set-up of main.c: nothing to simulate
#define __HAL_RCC_AFIO_CLK_ENABLE()
#define __HAL_RCC_DMA1_CLK_DISABLE()
#define HAL_NVIC_SetPriorityGrouping(g)
#define HAL_NVIC_SetPriority(i, p, s)
#define HAL_SYSTICK_Config(x)
#define HAL_SYSTICK_CLKSourceConfig(x)
#define HAL_RCC_GetHCLKFreq() 64000000
typedef struct { int OscillatorType, HSIState, HSICalibrationValue; struct { int PLLState, PLLSource, PLLMUL; } PLL; } RCC_OscInitTypeDef;
typedef struct { int ClockType, SYSCLKSource, AHBCLKDivider, APB1CLKDivider, APB2CLKDivider; } RCC_ClkInitTypeDef;
typedef struct { int PeriphClockSelection, AdcClockSelection; } RCC_PeriphCLKInitTypeDef;
#define HAL_RCC_OscConfig(x) (void)(x)
#define HAL_RCC_ClockConfig(x, l) (void)(x)
#define HAL_RCCEx_PeriphCLKConfig(x) (void)(x)
enum { RCC_OSCILLATORTYPE_HSI, RCC_HSI_ON, RCC_PLL_ON, RCC_PLLSOURCE_HSI_DIV2, RCC_PLL_MUL16, RCC_CLOCKTYPE_HCLK,
       RCC_CLOCKTYPE_SYSCLK, RCC_CLOCKTYPE_PCLK1, RCC_CLOCKTYPE_PCLK2, RCC_SYSCLKSOURCE_PLLCLK, RCC_SYSCLK_DIV1,
       RCC_HCLK_DIV2, RCC_HCLK_DIV1, RCC_PERIPHCLK_ADC, RCC_ADCPCLK2_DIV4, RCC_ADCPCLK2_DIV6, RCC_ADCPCLK2_DIV8,
       RCC_PLL_MUL12 };

int sim_idle(void);  // one turn of a waiting loop: the simulation advances by one control period; returns 1
#ifdef __cplusplus
}
#endif
