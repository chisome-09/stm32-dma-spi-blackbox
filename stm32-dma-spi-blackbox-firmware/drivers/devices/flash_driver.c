uint8_t flash_write_enable(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX)
{
    static uint8_t tx_buf[1] = { WRITE_ENABLE };
    static uint8_t rx_buf[1] = {0};
    static uint8_t busy = 0;

    if (!busy) {
        if (pDMA_RX->busy_flag == DMA_BUSY || pDMA_TX->busy_flag == DMA_BUSY) {
            return 0;
        }

        FLASH_CS_LOW();

        if (SPI_RX_DMA(pDMA_RX, pSPIHandle, rx_buf, NULL, 1) != SPI_OK) {
            FLASH_CS_HIGH();
            return 0;
        }
        if (SPI_TX_DMA(pDMA_TX, pSPIHandle, tx_buf, 1) != SPI_OK) {
            SPI_DMA_Abort(pSPIHandle, pDMA_TX, pDMA_RX);
            FLASH_CS_HIGH();
            return 0;
        }

        busy = 1;
        return 0;
    }

    if (dma_take_event(pDMA_RX, DMA_FLAG_TC) == DMA_FLAG_TC) {
        dma_take_event(pDMA_TX, DMA_FLAG_TC);

        uint32_t timeout = FLASH_TIMEOUT;
        while (pSPIHandle->pSPIx->SR & (1U << 7)) {
            if (--timeout == 0) {
                SPI_DMA_Abort(pSPIHandle, pDMA_TX, pDMA_RX);
                FLASH_CS_HIGH();
                busy = 0;
                return 0;
            }
        }
        FLASH_CS_HIGH();

        busy = 0;
        return 1;
    }

    return 0;
}

uint8_t flash_write(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX,Instruction_Table_1 opcode, const uint8_t* data, uint16_t len)
{
    static uint8_t tx_buf[1 + FLASH_MAX_PAYLOAD];
    static uint8_t rx_buf[1 + FLASH_MAX_PAYLOAD];
    static uint8_t busy = 0;

    if (!busy) {
        if (len > FLASH_MAX_PAYLOAD || (len > 0 && data == NULL)) {
            return 0;
        }
        if (pDMA_RX->busy_flag == DMA_BUSY || pDMA_TX->busy_flag == DMA_BUSY) {
            return 0;
        }

        tx_buf[0] = (uint8_t)opcode;
        for (uint16_t i = 0; i < len; i++) {
            tx_buf[1 + i] = data[i];
        }

        FLASH_CS_LOW();

        if (SPI_RX_DMA(pDMA_RX, pSPIHandle, rx_buf, NULL, 1 + len) != SPI_OK) {
            FLASH_CS_HIGH();
            return 0;
        }
        if (SPI_TX_DMA(pDMA_TX, pSPIHandle, tx_buf, 1 + len) != SPI_OK) {
            SPI_DMA_Abort(pSPIHandle, pDMA_TX, pDMA_RX);
            FLASH_CS_HIGH();
            return 0;
        }

        busy = 1;
        return 0;
    }

    if (dma_take_event(pDMA_RX, DMA_FLAG_TC) == DMA_FLAG_TC) {
        dma_take_event(pDMA_TX, DMA_FLAG_TC);

        uint32_t timeout = FLASH_TIMEOUT;
        while (pSPIHandle->pSPIx->SR & (1U << 7)) {
            if (--timeout == 0) {
                SPI_DMA_Abort(pSPIHandle, pDMA_TX, pDMA_RX);
                FLASH_CS_HIGH();
                busy = 0;
                return 0;
            }
        }
        FLASH_CS_HIGH();

        busy = 0;
        return 1;
    }

    return 0;
}

