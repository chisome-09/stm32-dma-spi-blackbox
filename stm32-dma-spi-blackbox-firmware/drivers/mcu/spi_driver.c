#include "spi_driver.h"
#include "dma.h"

/** @brief Spin-count limit for the blocking SPI_TX / SPI_RX waits. Must exceed the longest frame time at the slowest baud. */
#ifndef SPI_TIMEOUT
#define SPI_TIMEOUT 100000U
#endif

/**
 * @brief  Enables the peripheral clock for the given SPI instance.
 * @param  pSPIx: Base address of the SPI peripheral (SPI1..SPI5).
 * @param  state: ENABLE or DISABLE. Currently unused; the clock is always enabled.
 * @retval None. Returns without action if pSPIx is not a valid SPI instance.
 */
void SPI_PeriClockControl(SPI_TypeDef *pSPIx, uint8_t state){
	if(pSPIx == SPI1){
		RCC->APB2ENR |= (1U<<12);
	}
	else if(pSPIx == SPI4){
		RCC->APB2ENR |= (1U<<13);
	}
	else if(pSPIx == SPI5){
		RCC->APB2ENR |= (1U<<20);
	}
	else if(pSPIx == SPI2){
		RCC->APB1ENR |= (1U<<14);
	}
	else if(pSPIx == SPI3){
		RCC->APB1ENR |= (1U<<15);
	}
	else{
		return;
	}
}

/**
 * @brief  Initializes the SPI peripheral registers according to the specified configuration.
 * @param  SPI_Handler: Pointer to an SPI_Handle_t structure containing the SPI base address
 *                      and configuration settings.
 * @retval None
 */
void SPI_Init(SPI_Handle_t *SPI_Handler){
	// 1. Disable SPI peripheral before modifying CR1 settings
	SPI_Handler->pSPIx->CR1 &= ~(1U << 6);

	uint32_t tempreg = SPI_Handler->pSPIx->CR1;
	tempreg &= ~((1U<<15)|(1U<<14)|(1U<<11)|(1U<<10)|(1U<<9)|(1U<<8)|(1U<<7)|(1U<<6)|(63U));

	// 2. Bus Configuration
	if(SPI_Handler->Config_Settings.bus_config == FULL_DUPLEX){
		tempreg &= ~(1U<<15);
		tempreg &= ~(1U<<10);
	}
	else if(SPI_Handler->Config_Settings.bus_config == UNIDI_RX){
		tempreg &= ~(1U<<15);
		tempreg |= (1U<<10);
	}
	else if(SPI_Handler->Config_Settings.bus_config == BIDI_RX){
		tempreg |= (1U<<15);
		tempreg &= ~(1U<<14);
	}
	else if(SPI_Handler->Config_Settings.bus_config == BIDI_TX){
		tempreg |= (1U<<15);
		tempreg |= (1U<<14);
	}

	// 3. NSS (Slave Select) Management
	if(SPI_Handler->Config_Settings.NSS == SOFTWARE_SSM){
		if(SPI_Handler->Config_Settings.mode == MASTER_MODE){
			tempreg |= (1U<<9) | (1U<<8); // Set SSM and SSI to prevent MODF fault
		}
		else{
			tempreg |= (1U<<9);           // Set SSM
			tempreg &= ~(1U<<8);          // Clear SSI (slave selected)
		}
	}
	else if(SPI_Handler->Config_Settings.NSS == HARDWARE_SSM){
		tempreg &= ~(1U<<9);              // Clear SSM for hardware NSS control
		if(SPI_Handler->Config_Settings.mode == MASTER_MODE){
			SPI_Handler->pSPIx->CR2 |= (1U<<2); // Enable SSOE in CR2 for master output
		}
	}

	// 4. Data Frame, Bit Order, Baud Rate, Mode, and Clock Phase/Polarity
	tempreg |= ((uint32_t)SPI_Handler->Config_Settings.DFF << 11);
	tempreg |= ((uint32_t)SPI_Handler->Config_Settings.frame_format << 7);
	tempreg |= ((uint32_t)SPI_Handler->Config_Settings.baud_rate << 3);
	tempreg |= ((uint32_t)SPI_Handler->Config_Settings.mode << 2);
	tempreg |= ((uint32_t)SPI_Handler->Config_Settings.CPOL << 1);
	tempreg |= ((uint32_t)SPI_Handler->Config_Settings.CPHA);

	// 5. Write configuration to CR1 and re-enable SPI
	SPI_Handler->pSPIx->CR1 = tempreg;
	SPI_Handler->pSPIx->CR1 |= (1U << 6);
}

/**
 * @brief  Blocking transmit. Waits for TXE before each write, with a spin limit.
 *         After the last write it waits for TXE=1 and BSY=0 so the final frame has
 *         left the wire, then clears the echoed RX byte / overrun.
 * @param  pSPIx:     Base address of the SPI peripheral.
 * @param  pTxBuffer: Pointer to the data to send.
 * @param  len:       Number of bytes to send (must be even in 16-bit frame mode).
 * @retval SPI_OK  All bytes were sent and the bus is idle.
 * @retval SPI_ERR TXE or BSY did not settle within SPI_TIMEOUT iterations.
 */
uint8_t SPI_TX(SPI_TypeDef *pSPIx, uint8_t *pTxBuffer, uint32_t len){
	while(len>0){
		uint32_t timeout = SPI_TIMEOUT;
		while(!(pSPIx->SR & SPI_TXE)){
			if(--timeout == 0){
				return SPI_ERR;
			}
		}
		if(pSPIx->CR1 & (1U<<11)){
			pSPIx->DR = *(uint16_t*)pTxBuffer;
			len-=2;
			pTxBuffer+=2;
		}
		else{
			pSPIx->DR = *pTxBuffer;
			len-=1;
			pTxBuffer+=1;
		}
	}
	uint32_t timeout = SPI_TIMEOUT;
	while(!(pSPIx->SR & SPI_TXE) || (pSPIx->SR & (1U<<7))){
		if(--timeout == 0){
			return SPI_ERR;
		}
	}
	(void)pSPIx->DR;
	(void)pSPIx->SR;
	return SPI_OK;
}

/**
 * @brief  Blocking receive. Waits for RXNE before each read, with a spin limit.
 * @param  pSPIx:     Base address of the SPI peripheral.
 * @param  pRxBuffer: Pointer to the buffer that receives the data.
 * @param  len:       Number of bytes to read (must be even in 16-bit frame mode).
 * @retval SPI_OK  All bytes were read.
 * @retval SPI_ERR RXNE did not become set within SPI_TIMEOUT iterations.
 */
uint8_t SPI_RX(SPI_TypeDef* pSPIx,uint8_t *pRxBuffer,uint32_t len){
	while(len>0){
		uint32_t spin = SPI_TIMEOUT;
		while(!((pSPIx->SR)&(1U<<0))){
			if(--spin == 0){
				return SPI_ERR;
			}
		}
		if(pSPIx->CR1 & (1U<<11)){
			*((uint16_t*)pRxBuffer)=pSPIx->DR ;
			len-=2;
			pRxBuffer+=2;
		}
		else{
			*pRxBuffer=(uint8_t)pSPIx->DR ;
			len-=1;
			pRxBuffer+=1;
		}
	}
	return SPI_OK;
}

/**
 * @brief  Enables or disables an SPI interrupt line in the NVIC.
 * @param  pSPIx:          Unused.
 * @param  IRQNumber:      IRQ number of the interrupt (cast to IRQn_Type).
 * @param  PriorityNumber: NVIC priority. Applied only when state is ENABLE.
 * @param  state:          ENABLE or DISABLE.
 * @retval None
 */
void SPI_IRQConfig(SPI_TypeDef *pSPIx,uint8_t IRQNumber,uint8_t PriorityNumber,uint8_t state){
	if(state == ENABLE){
		NVIC_SetPriority((IRQn_Type) IRQNumber,PriorityNumber);
		NVIC_EnableIRQ((IRQn_Type) IRQNumber);
	}
	else{
		NVIC_DisableIRQ((IRQn_Type) IRQNumber);
	}
}

/**
 * @brief  Interrupt-driven receive step. Call from the SPI ISR.
 *         Reads one frame if RXNEIE is on, RXNE is set and RxLen is nonzero. When
 *         RxLen reaches 0 it disables the RXNE interrupt and sets RxState to SPI_READY.
 * @param  pSPIHandle: Pointer to the SPI handle holding pSPIx, pRxBuffer and RxLen.
 * @retval None
 */
void SPI_RX_IT(SPI_Handle_t *pSPIHandle) {
    if (!(pSPIHandle->pSPIx->CR2 & (1U << 6)) || !(pSPIHandle->pSPIx->SR & (1U << 0)) || pSPIHandle->RxLen == 0) {
        return;
    }

    if (pSPIHandle->pSPIx->CR1 & (1U << 11)) {
        *((uint16_t*)pSPIHandle->pRxBuffer) = (uint16_t)pSPIHandle->pSPIx->DR;
        pSPIHandle->RxLen -= 2;
        pSPIHandle->pRxBuffer += 2;
    } else {
        *(pSPIHandle->pRxBuffer) = (uint8_t)pSPIHandle->pSPIx->DR;
        pSPIHandle->RxLen -= 1;
        pSPIHandle->pRxBuffer += 1;
    }

    if (pSPIHandle->RxLen == 0) {
        pSPIHandle->pSPIx->CR2 &= ~(1U << 6);
        pSPIHandle->RxState = SPI_READY;
    }
}

/**
 * @brief  Starts an interrupt-driven transmit by loading the handle and enabling TXEIE.
 * @param  pSPIHandle: Pointer to the SPI handle.
 * @param  tx_buffer:  Pointer to the data to send. Must stay valid until the transfer ends.
 * @param  len:        Number of bytes to send (1..255).
 * @retval SPI_OK   Transfer started.
 * @retval SPI_ERR  len was 0; nothing was changed.
 * @retval SPI_BUSY A previous transmit is still in progress; nothing was changed.
 */
uint8_t SPI_TX_IT(SPI_Handle_t* pSPIHandle,uint8_t* tx_buffer,uint8_t len){
	if(len == 0){
		return SPI_ERR;
	}
	uint32_t primask = __get_PRIMASK();
	__disable_irq();
	if(pSPIHandle->TxState == SPI_BUSY){
		__set_PRIMASK(primask);
		return SPI_BUSY;
	}
	pSPIHandle->pTxBuffer = tx_buffer;
	pSPIHandle->TxState = SPI_BUSY;
	pSPIHandle->TxLen = len;
	pSPIHandle->pSPIx->CR2 |= (1U << 7);
	__set_PRIMASK(primask);
	return SPI_OK;
}

/**
 * @brief  Interrupt-driven transmit step. Call from the SPI ISR.
 *         Writes one frame if TXEIE is on, TXE is set and TxLen is nonzero. When TxLen
 *         reaches 0 it disables the TXE interrupt and sets TxState to SPI_READY.
 *         SPI_READY means the handle is free, not that the last frame has left the wire:
 *         check TXE=1 and BSY=0 before raising chip select.
 * @param  pSPIHandle: Pointer to the SPI handle holding pSPIx, pTxBuffer, TxLen and TxState.
 * @retval None
 */
void SPI_TX_IT_ISR(SPI_Handle_t *pSPIHandle) {
    if (!(pSPIHandle->pSPIx->CR2 & (1U << 7)) || !(pSPIHandle->pSPIx->SR & (1U << 1)) || pSPIHandle->TxLen == 0) {
        return;
    }
    if (pSPIHandle->pSPIx->CR1 & (1U << 11)) {
        pSPIHandle->pSPIx->DR = *((uint16_t*)pSPIHandle->pTxBuffer);
        pSPIHandle->TxLen -= 2;
        pSPIHandle->pTxBuffer += 2;
    } else {
        pSPIHandle->pSPIx->DR = *(pSPIHandle->pTxBuffer);
        pSPIHandle->TxLen -= 1;
        pSPIHandle->pTxBuffer += 1;
    }

    if (pSPIHandle->TxLen == 0) {
        pSPIHandle->pSPIx->CR2 &= ~(1U << 7);
        pSPIHandle->TxState = SPI_READY;
    }
}

/**
 * @brief  Starts a DMA transmit over SPI and enables the SPI TX DMA request (TXDMAEN).
 * @param  DMA_Handler: Pointer to the TX DMA handle.
 * @param  pSPIHandle:  Pointer to the SPI handle.
 * @param  tx_buffer:   Pointer to the data to send. Must stay valid until the transfer ends.
 * @param  len:         Number of bytes to send (1..255, must be even in 16-bit frame mode).
 * @retval SPI_OK   Transfer started.
 * @retval SPI_ERR  len was 0; nothing was changed.
 * @retval SPI_BUSY A previous transmit is still in progress, or dma_transmit() refused to start.
 *                  TxState is left at SPI_READY in the second case.
 */
uint8_t SPI_TX_DMA(DMA_Handle_t* DMA_Handler,SPI_Handle_t* pSPIHandle,uint8_t* tx_buffer,uint8_t len){
	if(len == 0){
		return SPI_ERR;
	}
	uint32_t primask = __get_PRIMASK();
	__disable_irq();
	if(pSPIHandle->TxState == SPI_BUSY){
		__set_PRIMASK(primask);
		return SPI_BUSY;
	}
	pSPIHandle->TxState = SPI_BUSY;
	__set_PRIMASK(primask);
	pSPIHandle->pTxBuffer = tx_buffer;
	pSPIHandle->TxLen = len;
	uint16_t items = (pSPIHandle->pSPIx->CR1 & (1U << 11)) ? (len / 2) : len;
	if(dma_transmit(DMA_Handler,items,(const void*)&pSPIHandle->pSPIx->DR,pSPIHandle->pTxBuffer,NULL) != DMA_OK){
		pSPIHandle->TxState = SPI_READY;
		return SPI_BUSY;
	}
	pSPIHandle->pSPIx->CR2 |= (1U << 1);
	return SPI_OK;
}

/**
 * @brief  Tears down an SPI+DMA transfer on both streams and resets the SPI handle.
 * @details Disables the SPI TX/RX DMA requests (CR2 bits 1 and 0), aborts both DMA
 *          streams, flushes DR/SR so a stale byte or overrun can't reach the next
 *          device on the bus, zeroes the lengths and sets both states to SPI_READY.
 *          If a stream does not stop, the handle is left BUSY and SPI_ERR is returned.
 *          Does not touch chip select, since the SPI layer does not know which pin it is.
 * @param  pSPIHandle: Pointer to the SPI handle.
 * @param  tx:         Pointer to the TX DMA handle, or NULL to skip it.
 * @param  rx:         Pointer to the RX DMA handle, or NULL to skip it.
 * @retval SPI_OK  Both streams stopped.
 * @retval SPI_ERR A stream did not clear its EN bit within the spin limit.
 */
uint8_t SPI_DMA_Abort(SPI_Handle_t* pSPIHandle, DMA_Handle_t* tx, DMA_Handle_t* rx){
	uint8_t ok = 1;

	pSPIHandle->pSPIx->CR2 &= ~((1U << 0) | (1U << 1));
	if(tx != NULL){ ok &= dma_abort(tx); }
	if(rx != NULL){ ok &= dma_abort(rx); }

	if(!ok){
		return SPI_ERR;
	}
	(void)pSPIHandle->pSPIx->DR;
	(void)pSPIHandle->pSPIx->SR;
	pSPIHandle->TxLen = 0;
	pSPIHandle->RxLen = 0;
	pSPIHandle->TxState = SPI_READY;
	pSPIHandle->RxState = SPI_READY;
	return SPI_OK;
}

/**
 * @brief  TX DMA stream interrupt body. Call from the TX stream's IRQ handler.
 *         On a DMA transfer or direct-mode error both streams and the SPI handle are
 *         torn down via SPI_DMA_Abort(). On a normal one-shot completion it disables
 *         TXDMAEN and releases TxState.
 * @param  DMA_Handler: Pointer to the TX DMA handle.
 * @param  rx_peer:     Pointer to the RX DMA handle of the same SPI, or NULL if there is none.
 * @param  pSPIHandle:  Pointer to the SPI handle.
 * @retval None
 */
void SPI_TX_DMA_ISR(DMA_Handle_t* DMA_Handler, DMA_Handle_t* rx_peer, SPI_Handle_t* pSPIHandle){
	uint8_t flags = dma_irq_handler(DMA_Handler);
	if(!flags){
		return;
	}

	if(flags & (DMA_FLAG_TE | DMA_FLAG_DME)){
		SPI_DMA_Abort(pSPIHandle, DMA_Handler, rx_peer);
		return;
	}

	if((flags & DMA_FLAG_TC) && !(DMA_Handler->DMA_Config.circular_mode)){
		pSPIHandle->pSPIx->CR2 &= ~(1U << 1);
		pSPIHandle->TxLen = 0;
		pSPIHandle->TxState = SPI_READY;
	}
}

/**
 * @brief  Starts a DMA receive over SPI and enables the SPI RX DMA request (RXDMAEN).
 * @details Flushes any stale byte from DR (and clears a pending overrun) before arming
 *          the stream, so a leftover byte cannot shift the received frame by one.
 * @param  DMA_Handler:  Pointer to the RX DMA handle.
 * @param  pSPIHandle:   Pointer to the SPI handle.
 * @param  rx_buffer:    Pointer to the receive buffer (memory 0).
 * @param  rx_buffer_1:  Pointer to the second buffer for double-buffer mode, or NULL.
 * @param  len:          Number of bytes to receive (1..255, must be even in 16-bit frame mode).
 * @retval SPI_OK   Transfer started.
 * @retval SPI_BUSY A previous receive is still in progress.
 * @retval SPI_ERR  len was 0, or dma_transmit() refused to start. RxState is left at SPI_READY.
 */
uint8_t SPI_RX_DMA(DMA_Handle_t* DMA_Handler,SPI_Handle_t* pSPIHandle,uint8_t* rx_buffer,uint8_t* rx_buffer_1,uint8_t len){
	if(len == 0){
		return SPI_ERR;
	}
	uint32_t primask = __get_PRIMASK();
	__disable_irq();
	if(pSPIHandle->RxState == SPI_BUSY){
		__set_PRIMASK(primask);
		return SPI_BUSY;
	}
	pSPIHandle->RxState = SPI_BUSY;
	__set_PRIMASK(primask);
	pSPIHandle->pRxBuffer = rx_buffer;
	pSPIHandle->RxLen = len;
	pSPIHandle->pRxBuffer_1 = rx_buffer_1;

	(void)pSPIHandle->pSPIx->DR;
	(void)pSPIHandle->pSPIx->SR;

	uint16_t items = (pSPIHandle->pSPIx->CR1 & (1U << 11)) ? (len / 2) : len;
	if(dma_transmit(DMA_Handler,items,(const void*)&pSPIHandle->pSPIx->DR,pSPIHandle->pRxBuffer,pSPIHandle->pRxBuffer_1) != DMA_OK){
		pSPIHandle->RxState = SPI_READY;
		return SPI_ERR;
	}
	pSPIHandle->pSPIx->CR2 |= (1U << 0);
	return SPI_OK;
}

/**
 * @brief  RX DMA stream interrupt body. Call from the RX stream's IRQ handler.
 *         On a DMA transfer or direct-mode error both streams and the SPI handle are
 *         torn down via SPI_DMA_Abort(). On a normal one-shot completion it disables
 *         RXDMAEN and releases RxState.
 * @param  DMA_Handler: Pointer to the RX DMA handle.
 * @param  tx_peer:     Pointer to the TX DMA handle of the same SPI, or NULL if there is none.
 * @param  pSPIHandle:  Pointer to the SPI handle.
 * @retval None
 */
void SPI_RX_DMA_ISR(DMA_Handle_t* DMA_Handler, DMA_Handle_t* tx_peer, SPI_Handle_t* pSPIHandle){
	uint8_t flags = dma_irq_handler(DMA_Handler);
	if(!flags){
		return;
	}

	if(flags & (DMA_FLAG_TE | DMA_FLAG_DME)){
		SPI_DMA_Abort(pSPIHandle, tx_peer, DMA_Handler);
		return;
	}

	if((flags & DMA_FLAG_TC) && !(DMA_Handler->DMA_Config.circular_mode)){
		pSPIHandle->pSPIx->CR2 &= ~(1U << 0);
		pSPIHandle->RxLen = 0;
		pSPIHandle->RxState = SPI_READY;
	}
}
