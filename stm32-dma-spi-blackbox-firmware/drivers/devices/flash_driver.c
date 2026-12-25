/**
 * @file    flash_driver.c
 * @brief   Non-blocking W25Q128 driver. Call each function repeatedly with the
 *          same arguments until it returns 1. Run one operation at a time.
 */
#include <assert.h>
#include <stddef.h>
#include <string.h>
#include "flash_driver.h"

#define FLASH_DMA_POLL_LIMIT  1000000U

_Static_assert(sizeof(Log_Page_t) == FLASH_PAGE_SIZE, "Log_Page_t must be one page");
_Static_assert(FLASH_MAX_PAYLOAD >= 3 + FLASH_PAGE_SIZE, "need address + full page");

/**
 * @brief  Pack a 24-bit address, MSB first.
 * @param  out   3-byte destination.
 * @param  addr  Flash address.
 */
static void flash_pack_addr(uint8_t* out, uint32_t addr)
{
    out[0] = (uint8_t)(addr >> 16);
    out[1] = (uint8_t)(addr >> 8);
    out[2] = (uint8_t)addr;
}

/**
 * @brief  Set the write enable latch (needed before each erase or program).
 * @return 1 when complete, 0 if in progress or not started.
 */
uint8_t flash_write_enable(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX)
{
    static uint8_t tx_buf[1] = { WRITE_ENABLE };
    static uint8_t rx_buf[1] = {0};
    static uint8_t busy = 0;
    static uint32_t polls = 0;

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
        polls = 0;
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
    } else if (++polls >= FLASH_DMA_POLL_LIMIT) {
        SPI_DMA_Abort(pSPIHandle, pDMA_TX, pDMA_RX);
        FLASH_CS_HIGH();
        busy = 0;
    }

    return 0;
}

/**
 * @brief  Send an opcode followed by a payload.
 * @param  opcode  Instruction byte.
 * @param  data    Payload, copied when the transfer starts. NULL if len is 0.
 * @param  len     Payload length, up to FLASH_MAX_PAYLOAD.
 * @param  rx_out  Receives len reply bytes on completion, or NULL.
 * @return 1 when complete, 0 if in progress, not started or invalid.
 */
uint8_t flash_write(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX,
                    uint8_t opcode, const uint8_t* data, int16_t len,uint8_t* rx_out )
{
    static uint8_t tx_buf[1 + FLASH_MAX_PAYLOAD];
    static uint8_t rx_buf[1 + FLASH_MAX_PAYLOAD];
    static uint8_t busy = 0;
    static uint32_t polls = 0;

    if (!busy) {
        if (len < 0 || len > FLASH_MAX_PAYLOAD || (len > 0 && data == NULL)) {
            return 0;
        }
        if (pDMA_RX->busy_flag == DMA_BUSY || pDMA_TX->busy_flag == DMA_BUSY) {
            return 0;
        }

        tx_buf[0] = opcode;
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
        polls = 0;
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

        if (rx_out != NULL) {
            memcpy(rx_out, &rx_buf[1], len);
        }
        busy = 0;
        return 1;
    } else if (++polls >= FLASH_DMA_POLL_LIMIT) {
        SPI_DMA_Abort(pSPIHandle, pDMA_TX, pDMA_RX);
        FLASH_CS_HIGH();
        busy = 0;
    }

    return 0;
}

/**
 * @brief  Start a 4 KB sector erase. Follow with flash_wait_ready().
 * @param  address  Any address in the sector.
 * @return 1 when the command has been sent, else 0.
 */
uint8_t flash_sector_erase(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX,
                           uint32_t address)
{
    uint8_t addr[3];
    flash_pack_addr(addr, address);
    return flash_write(pSPIHandle, pDMA_TX, pDMA_RX, SECTOR_ERASE_4KB, addr, 3, NULL);
}

/**
 * @brief  Poll status register 1 for the end of an erase or program.
 * @return 1 when the flash is ready, else 0.
 */
uint8_t flash_wait_ready(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX)
{
    static uint8_t tx_buf[2] = { READ_STATUS_REG_1, 0x00 };
    static uint8_t rx_buf[2];
    static uint8_t busy = 0;
    static uint32_t polls = 0;

    if (!busy) {
        if (pDMA_RX->busy_flag == DMA_BUSY || pDMA_TX->busy_flag == DMA_BUSY) {
            return 0;
        }

        FLASH_CS_LOW();

        if (SPI_RX_DMA(pDMA_RX, pSPIHandle, rx_buf, NULL, 2) != SPI_OK) {
            FLASH_CS_HIGH();
            return 0;
        }
        if (SPI_TX_DMA(pDMA_TX, pSPIHandle, tx_buf, 2) != SPI_OK) {
            SPI_DMA_Abort(pSPIHandle, pDMA_TX, pDMA_RX);
            FLASH_CS_HIGH();
            return 0;
        }

        busy = 1;
        polls = 0;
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
        return (rx_buf[1] & 0x01U) == 0;   /* SR1 BUSY bit */
    } else if (++polls >= FLASH_DMA_POLL_LIMIT) {
        SPI_DMA_Abort(pSPIHandle, pDMA_TX, pDMA_RX);
        FLASH_CS_HIGH();
        busy = 0;
    }

    return 0;
}

/**
 * @brief  Read one page. Call repeatedly until nonzero.
 * @param  out      Destination page, valid only when this returns 1.
 * @param  address  Flash address of the page.
 * @return 0 in progress, 1 done, other values are errors from flash_write.
 */
uint8_t flash_read_page(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX,
                        Log_Page_t* out, uint32_t address)
{
    static uint8_t cmd[3 + FLASH_PAGE_SIZE];   /* address + dummy bytes */
    static uint8_t in[3 + FLASH_PAGE_SIZE];

    flash_pack_addr(cmd, address);
    int8_t r = flash_write(pSPIHandle, pDMA_TX, pDMA_RX, READ_DATA, cmd, sizeof(cmd), in);
    if (r != 1) {
        return r;
    }
    memcpy(out, &in[3], FLASH_PAGE_SIZE);      /* skip bytes clocked in with address */
    return 1;
}

/**
 * @brief  Pull a log page from the buffer, write it and verify it.
 *         A page that fails is retried at the next address.
 * @param  buffer   Source of log pages.
 * @param  address  Page-aligned; advanced after every finished attempt.
 * @return 0 idle or in progress, 1 verified, 2 failed.
 */
uint8_t flash_page_program(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX,
                           flash_buffer* buffer, uint32_t* address)
{
    static enum { WREN_ERASE, ERASE, WAIT_ERASE, WREN_PROG, PROG, WAIT_PROG, VERIFY } state = WREN_ERASE;
    static uint8_t buf[3 + FLASH_PAGE_SIZE];
    static Log_Page_t check;
    static Log_Page_t page;
    static uint8_t have_page = 0;
    int8_t done = 0;

    if (buffer == NULL || address == NULL || (*address & 0xFFU)) {
        return 2;
    }
    if (!have_page) {
        if (!read_flash_buffer(buffer, &page)) {
            return 0;                /* nothing to write */
        }
        have_page = 1;
    }
    uint32_t start_address = *address % FLASH_SIZE;

    /* erase only when entering a new sector */
    if (state == WREN_ERASE && (start_address % FLASH_SECTOR_SIZE)) {
        state = WREN_PROG;
    }

    switch (state) {
    case WREN_ERASE:
    case WREN_PROG:
        done = flash_write_enable(pSPIHandle, pDMA_TX, pDMA_RX);
        break;

    case ERASE:
        done = flash_sector_erase(pSPIHandle, pDMA_TX, pDMA_RX, start_address);
        break;

    case WAIT_ERASE:
    case WAIT_PROG:
        done = flash_wait_ready(pSPIHandle, pDMA_TX, pDMA_RX);
        break;

    case PROG:
        flash_pack_addr(buf, start_address);
        memcpy(&buf[3], &page, FLASH_PAGE_SIZE);
        done = flash_write(pSPIHandle, pDMA_TX, pDMA_RX, PAGE_PROGRAM, buf, sizeof(buf), NULL);
        break;

    case VERIFY:
        done = flash_read_page(pSPIHandle, pDMA_TX, pDMA_RX, &check, start_address);
        break;
    }

    if (done == 0) {
        return 0;
    }
    if (done == 1 && state != VERIFY) {
        state++;
        return 0;
    }

    uint8_t ok = (done == 1) && (memcmp(&check, &page, FLASH_PAGE_SIZE) == 0);
    if (ok) {
        have_page = 0;
    }

    uint32_t step = (state <= WAIT_ERASE) ? FLASH_SECTOR_SIZE : FLASH_PAGE_SIZE;

    state = WREN_ERASE;
    *address = (start_address + step) % FLASH_SIZE;
    return ok ? 1 : 2;
}

/**
 * @brief  Read the 3-byte JEDEC ID. Call repeatedly until it returns 1.
 * @param  id  [0] manufacturer, [1] memory type, [2] capacity.
 * @return 1 when id is valid, else 0.
 */
uint8_t flash_get_id(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX,
                     uint8_t id[3])
{
    static const uint8_t dummy[3] = {0};
    return flash_write(pSPIHandle, pDMA_TX, pDMA_RX, JEDEC_ID, dummy, 3, id);
}

/**
 * @brief  Check whether a page is fully erased.
 * @param  page  Page contents read from flash.
 * @return 1 if every byte is 0xFF, else 0.
 */
static uint8_t page_is_blank(const Log_Page_t* page){
	const uint8_t* p = (const uint8_t*)page;
	for(uint32_t i = 0; i < FLASH_PAGE_SIZE; i++){
		if(p[i] != 0xFF) return 0;
	}
	return 1;
}

/**
 * @brief  Find where logging should resume after a reset. Blocks until done.
 * @param  pSPIHandle     SPI handle for the flash.
 * @param  pDMA_TX        TX DMA handle.
 * @param  pDMA_RX        RX DMA handle.
 * @param  buffer         Unused.
 * @param  start_address  Receives the resume address, only on success.
 * @param  next_seq       Receives the next sequence number, only on success.
 * @return 1 on success, 0 on timeout.
 */
uint8_t flash_recovery(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX,
        flash_buffer* buffer, uint32_t* start_address, uint32_t* next_seq){
	const uint32_t num_pages = FLASH_SIZE / FLASH_PAGE_SIZE;
	const uint32_t per_sector = FLASH_SECTOR_SIZE / FLASH_PAGE_SIZE;
	uint32_t lo = 0;
	uint32_t hi = num_pages;

	uint32_t ready_timeout = FLASH_TIMEOUT * 100;
	while(!flash_wait_ready(pSPIHandle,pDMA_TX, pDMA_RX)){
		if(--ready_timeout == 0) return 0;
	}

	Log_Page_t first;
	uint32_t i = 0;
	while(1){
		uint32_t timeout = FLASH_TIMEOUT * 100;
		while(flash_read_page(pSPIHandle,pDMA_TX, pDMA_RX,&first, FLASH_START_ADDR + i*FLASH_PAGE_SIZE) != 1){
			if(--timeout == 0) return 0;
		}
		if(compute_crc(&first,63) == first.crc32){ lo = i + 1; break; }
		if(page_is_blank(&first)){ lo = hi = i; break; }
		if(++i == per_sector){ hi = 0; break; }
	}

	while(lo<hi){
		uint32_t mid = (hi-lo)/2 + lo;
		uint32_t probe = mid;

		Log_Page_t out;
		uint32_t crc;
		while(1){
			uint32_t mid_addr = FLASH_START_ADDR + (probe*FLASH_PAGE_SIZE);
			uint32_t timeout = FLASH_TIMEOUT * 100;
			while(flash_read_page(pSPIHandle,pDMA_TX, pDMA_RX,&out, mid_addr) != 1){
				if(--timeout == 0) return 0;
			}
			crc = compute_crc(&out,63);
			if(crc == out.crc32 || page_is_blank(&out) || probe + 1 >= hi) break;
			probe++;
		}
		if(crc == out.crc32 && out.seq_num >= first.seq_num){
			lo = probe + 1;
		} else {
			hi = mid;
		}
	}

	while(lo % per_sector){
		Log_Page_t out;
		uint32_t timeout = FLASH_TIMEOUT * 100;
		while(flash_read_page(pSPIHandle,pDMA_TX, pDMA_RX,&out, FLASH_START_ADDR + (lo % num_pages)*FLASH_PAGE_SIZE) != 1){
			if(--timeout == 0) return 0;
		}
		if(page_is_blank(&out)) break;
		lo++;
	}

	uint32_t seq = 0;
	for(uint32_t back = 1; back <= 2 * per_sector; back++){
		Log_Page_t out;
		uint32_t page = (lo + num_pages - back) % num_pages;
		uint32_t timeout = FLASH_TIMEOUT * 100;
		while(flash_read_page(pSPIHandle,pDMA_TX, pDMA_RX,&out, FLASH_START_ADDR + page*FLASH_PAGE_SIZE) != 1){
			if(--timeout == 0) return 0;
		}
		if(compute_crc(&out,63) == out.crc32){ seq = out.seq_num + 1; break; }
	}

	*next_seq = seq;
	*start_address = FLASH_START_ADDR + ((lo % num_pages)*FLASH_PAGE_SIZE);
	return 1;
}
