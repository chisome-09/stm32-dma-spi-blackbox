/**
 * @file   fake_hw.c  (FAKE, host-side tests only)
 * @brief  Storage for the fake peripherals declared in stm32f4xx.h.
 */
#include <string.h>
#include "stm32f4xx.h"

SPI_TypeDef        fake_spi[5];
DMA_TypeDef        fake_dma[2];
DMA_Stream_TypeDef fake_dma1_stream[8];
DMA_Stream_TypeDef fake_dma2_stream[8];
RCC_TypeDef        fake_rcc;
GPIO_TypeDef       fake_gpio[8];

volatile uint32_t  fake_primask = 0U;
uint32_t           SystemCoreClock = 16000000U;
uint32_t           fake_systick_reload = 0U;

uint8_t fake_nvic_enabled[FAKE_NVIC_LINES];
uint8_t fake_nvic_priority[FAKE_NVIC_LINES];

void NVIC_EnableIRQ(IRQn_Type irq) {
    if (irq >= 0 && irq < FAKE_NVIC_LINES) {
        fake_nvic_enabled[irq] = 1U;
    }
}

void NVIC_DisableIRQ(IRQn_Type irq) {
    if (irq >= 0 && irq < FAKE_NVIC_LINES) {
        fake_nvic_enabled[irq] = 0U;
    }
}

void NVIC_SetPriority(IRQn_Type irq, uint32_t priority) {
    if (irq >= 0 && irq < FAKE_NVIC_LINES) {
        fake_nvic_priority[irq] = (uint8_t)priority;
    }
}

void fake_hw_reset(void) {
    memset((void*)fake_spi,         0, sizeof fake_spi);
    memset((void*)fake_dma,         0, sizeof fake_dma);
    memset((void*)fake_dma1_stream, 0, sizeof fake_dma1_stream);
    memset((void*)fake_dma2_stream, 0, sizeof fake_dma2_stream);
    memset((void*)&fake_rcc,        0, sizeof fake_rcc);
    memset((void*)fake_gpio,        0, sizeof fake_gpio);
    memset(fake_nvic_enabled,       0, sizeof fake_nvic_enabled);
    memset(fake_nvic_priority,      0, sizeof fake_nvic_priority);
    fake_primask        = 0U;
    SystemCoreClock     = 16000000U;
    fake_systick_reload = 0U;
}
