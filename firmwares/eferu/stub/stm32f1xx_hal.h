// Minimal stand-in for the STM32F1 HAL: just what the EFeru sources (bldc.c, util.c, main.c, the generated controller)
// touch. Registers are plain variables, read and written by harness.cpp.
#pragma once
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct { volatile uint32_t IDR, ODR; } GPIO_TypeDef;
typedef struct { volatile uint32_t CCR1, CCR2, CCR3, BDTR, CNT, RCR; } TIM_TypeDef;
typedef struct { volatile uint32_t ISR, IFCR; } DMA_TypeDef;
extern GPIO_TypeDef sim_gpioa, sim_gpiob, sim_gpioc;
extern TIM_TypeDef sim_tim1, sim_tim8;
extern DMA_TypeDef sim_dma1;
#define GPIOA (&sim_gpioa)
#define GPIOB (&sim_gpiob)
#define GPIOC (&sim_gpioc)
#define TIM1 (&sim_tim1)
#define TIM8 (&sim_tim8)
#define DMA1 (&sim_dma1)
#define TIM_BDTR_MOE 0x8000u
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

typedef struct { int x; } TIM_HandleTypeDef, ADC_HandleTypeDef, I2C_HandleTypeDef;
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
       RCC_HCLK_DIV2, RCC_HCLK_DIV1, RCC_PERIPHCLK_ADC, RCC_ADCPCLK2_DIV4 };

int sim_idle(void);  // one turn of a waiting loop: the simulation advances by one control period; returns 1
#ifdef __cplusplus
}
#endif
