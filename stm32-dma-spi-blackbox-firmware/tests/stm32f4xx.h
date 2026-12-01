/**
 * @file   stm32f4xx.h  (FAKE, host-side tests only)
 * @brief  Stand-in for the CMSIS device header so the real driver sources compile on a PC.
 *
 * Every peripheral base (SPI1, DMA1, RCC, GPIOA, ...) is a pointer to a struct in ordinary
 * RAM, defined in fake_hw.c. Driver code reads and writes "registers" normally, and tests
 * can set and inspect them. Nothing here changes by itself: a test has to play the hardware
 * (set flags, clear EN, ...).
 *
 * Layouts follow the STM32F411 CMSIS headers, trimmed to the fields the drivers use.
 */
#ifndef FAKE_STM32F4XX_H
#define FAKE_STM32F4XX_H

#include <stdint.h>
#include <stddef.h>

#define __IO volatile

/* ------------------------------------------------------------------ */
/* Generic types (same as the real header)                            */
/* ------------------------------------------------------------------ */
typedef enum { RESET = 0, SET = !RESET } FlagStatus;
typedef enum { DISABLE = 0, ENABLE = !DISABLE } FunctionalState;

/* ------------------------------------------------------------------ */
/* Register structs                                                   */
/* ------------------------------------------------------------------ */
typedef struct {
    __IO uint32_t CR1;
    __IO uint32_t CR2;
    __IO uint32_t SR;
    __IO uint32_t DR;
    __IO uint32_t CRCPR;
    __IO uint32_t RXCRCR;
    __IO uint32_t TXCRCR;
    __IO uint32_t I2SCFGR;
    __IO uint32_t I2SPR;
} SPI_TypeDef;

typedef struct {
    __IO uint32_t CR;
    __IO uint32_t NDTR;
    __IO uint32_t PAR;
    __IO uint32_t M0AR;
    __IO uint32_t M1AR;
    __IO uint32_t FCR;
} DMA_Stream_TypeDef;

typedef struct {
    __IO uint32_t LISR;
    __IO uint32_t HISR;
    __IO uint32_t LIFCR;
    __IO uint32_t HIFCR;
} DMA_TypeDef;

typedef struct {
    __IO uint32_t CR;
    __IO uint32_t PLLCFGR;
    __IO uint32_t CFGR;
    __IO uint32_t CIR;
    __IO uint32_t AHB1RSTR;
    __IO uint32_t AHB2RSTR;
    __IO uint32_t AHB3RSTR;
    uint32_t      RESERVED0;
    __IO uint32_t APB1RSTR;
    __IO uint32_t APB2RSTR;
    uint32_t      RESERVED1[2];
    __IO uint32_t AHB1ENR;
    __IO uint32_t AHB2ENR;
    __IO uint32_t AHB3ENR;
    uint32_t      RESERVED2;
    __IO uint32_t APB1ENR;
    __IO uint32_t APB2ENR;
} RCC_TypeDef;

typedef struct {
    __IO uint32_t MODER;
    __IO uint32_t OTYPER;
    __IO uint32_t OSPEEDR;
    __IO uint32_t PUPDR;
    __IO uint32_t IDR;
    __IO uint32_t ODR;
    __IO uint32_t BSRR;
    __IO uint32_t LCKR;
    __IO uint32_t AFR[2];
} GPIO_TypeDef;

/* ------------------------------------------------------------------ */
/* Peripheral instances (defined in fake_hw.c)                        */
/* ------------------------------------------------------------------ */
extern SPI_TypeDef        fake_spi[5];          /* index 0 = SPI1 ... index 4 = SPI5 */
extern DMA_TypeDef        fake_dma[2];          /* index 0 = DMA1, index 1 = DMA2    */
extern DMA_Stream_TypeDef fake_dma1_stream[8];
extern DMA_Stream_TypeDef fake_dma2_stream[8];
extern RCC_TypeDef        fake_rcc;
extern GPIO_TypeDef       fake_gpio[8];         /* A..H (index 0..7) */

#define SPI1 (&fake_spi[0])
#define SPI2 (&fake_spi[1])
#define SPI3 (&fake_spi[2])
#define SPI4 (&fake_spi[3])
#define SPI5 (&fake_spi[4])

#define DMA1 (&fake_dma[0])
#define DMA2 (&fake_dma[1])

#define DMA1_Stream0 (&fake_dma1_stream[0])
#define DMA1_Stream1 (&fake_dma1_stream[1])
#define DMA1_Stream2 (&fake_dma1_stream[2])
#define DMA1_Stream3 (&fake_dma1_stream[3])
#define DMA1_Stream4 (&fake_dma1_stream[4])
#define DMA1_Stream5 (&fake_dma1_stream[5])
#define DMA1_Stream6 (&fake_dma1_stream[6])
#define DMA1_Stream7 (&fake_dma1_stream[7])

#define DMA2_Stream0 (&fake_dma2_stream[0])
#define DMA2_Stream1 (&fake_dma2_stream[1])
#define DMA2_Stream2 (&fake_dma2_stream[2])
#define DMA2_Stream3 (&fake_dma2_stream[3])
#define DMA2_Stream4 (&fake_dma2_stream[4])
#define DMA2_Stream5 (&fake_dma2_stream[5])
#define DMA2_Stream6 (&fake_dma2_stream[6])
#define DMA2_Stream7 (&fake_dma2_stream[7])

#define RCC (&fake_rcc)

#define GPIOA (&fake_gpio[0])
#define GPIOB (&fake_gpio[1])
#define GPIOC (&fake_gpio[2])
#define GPIOD (&fake_gpio[3])
#define GPIOE (&fake_gpio[4])
#define GPIOH (&fake_gpio[7])

/* ------------------------------------------------------------------ */
/* Interrupt numbers (STM32F411 values)                               */
/* ------------------------------------------------------------------ */
typedef enum {
    SysTick_IRQn        = -1,
    DMA1_Stream0_IRQn   = 11,
    DMA1_Stream1_IRQn   = 12,
    DMA1_Stream2_IRQn   = 13,
    DMA1_Stream3_IRQn   = 14,
    DMA1_Stream4_IRQn   = 15,
    DMA1_Stream5_IRQn   = 16,
    DMA1_Stream6_IRQn   = 17,
    SPI1_IRQn           = 35,
    SPI2_IRQn           = 36,
    DMA1_Stream7_IRQn   = 47,
    SPI3_IRQn           = 51,
    DMA2_Stream0_IRQn   = 56,
    DMA2_Stream1_IRQn   = 57,
    DMA2_Stream2_IRQn   = 58,
    DMA2_Stream3_IRQn   = 59,
    DMA2_Stream4_IRQn   = 60,
    DMA2_Stream5_IRQn   = 68,
    DMA2_Stream6_IRQn   = 69,
    DMA2_Stream7_IRQn   = 70,
    SPI4_IRQn           = 84,
    SPI5_IRQn           = 85
} IRQn_Type;

/* NVIC: calls are recorded so tests can check them */
#define FAKE_NVIC_LINES 96
extern uint8_t fake_nvic_enabled[FAKE_NVIC_LINES];
extern uint8_t fake_nvic_priority[FAKE_NVIC_LINES];
void NVIC_EnableIRQ(IRQn_Type irq);
void NVIC_DisableIRQ(IRQn_Type irq);
void NVIC_SetPriority(IRQn_Type irq, uint32_t priority);

/* ------------------------------------------------------------------ */
/* Core intrinsics                                                    */
/* ------------------------------------------------------------------ */
extern volatile uint32_t fake_primask;

static inline uint32_t __get_PRIMASK(void)        { return fake_primask; }
static inline void     __set_PRIMASK(uint32_t v)  { fake_primask = v; }
static inline void     __disable_irq(void)        { fake_primask = 1U; }
static inline void     __enable_irq(void)         { fake_primask = 0U; }

#define __DSB() ((void)0)
#define __ISB() ((void)0)
#define __NOP() ((void)0)

/* SysTick: records the reload value, never fires on its own */
extern uint32_t SystemCoreClock;
extern uint32_t fake_systick_reload;
static inline uint32_t SysTick_Config(uint32_t ticks) { fake_systick_reload = ticks; return 0U; }
static inline void     SystemCoreClockUpdate(void)    {}

/* ------------------------------------------------------------------ */
/* Test helper                                                        */
/* ------------------------------------------------------------------ */
/** Zero every fake peripheral, clear PRIMASK and the NVIC records, reset SystemCoreClock to 16 MHz. */
void fake_hw_reset(void);

#endif /* FAKE_STM32F4XX_H */
