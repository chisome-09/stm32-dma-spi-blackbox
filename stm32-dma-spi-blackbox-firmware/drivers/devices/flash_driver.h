/**
 * @file    flash_driver.h
 * @brief   Non-blocking W25Q128 SPI NOR flash driver using DMA.
 */
#ifndef DEVICES_FLASH_DRIVER_H_
#define DEVICES_FLASH_DRIVER_H_

#include <stdint.h>
#include "spi_driver.h"
#include "dma.h"
#include "log_packet.h"
#include "ring_buffer.h"

#define FLASH_PAGE_SIZE    256U
#define FLASH_SECTOR_SIZE  4096U
#define FLASH_SIZE         0x1000000U   /* 16 MB */
#define FLASH_MAX_PAYLOAD  (3U + FLASH_PAGE_SIZE)   /* address + one page = 259 */
#define FLASH_TIMEOUT      100000U
#define FLASH_START_ADDR 0x000000U
#define FLASH_SEQ_NUM	8U/* loop iterations, not ms */


/** @brief Opcodes, table 1. */
typedef enum {
    WRITE_ENABLE             = 0x06,
    VOLATILE_SR_WRITE_ENABLE = 0x50,
    WRITE_DISABLE            = 0x04,
    READ_STATUS_REG_1        = 0x05,
    WRITE_STATUS_REG_1       = 0x01,
    READ_STATUS_REG_2        = 0x35,
    WRITE_STATUS_REG_2       = 0x31,
    READ_STATUS_REG_3        = 0x15,
    WRITE_STATUS_REG_3       = 0x11,
    CHIP_ERASE               = 0xC7,
    ERASE_PROGRAM_SUSPEND    = 0x75,
    ERASE_PROGRAM_RESUME     = 0x7A,
    POWER_DOWN               = 0xB9,
    RELEASE_POWER_DOWN_ID    = 0xAB,
    MANUFACTURER_DEVICE_ID   = 0x90,
    JEDEC_ID                 = 0x9F,
    GLOBAL_BLOCK_LOCK        = 0x7E,
    GLOBAL_BLOCK_UNLOCK      = 0x98,
    ENTER_QPI_MODE           = 0x38,
    ENABLE_RESET             = 0x66,
    RESET_DEVICE             = 0x99
} Instruction_table_1;

/** @brief Opcodes, table 2. */
typedef enum {
    READ_UNIQUE_ID            = 0x4B,
    PAGE_PROGRAM              = 0x02,
    SECTOR_ERASE_4KB          = 0x20,
    BLOCK_ERASE_32KB          = 0x52,
    BLOCK_ERASE_64KB          = 0xD8,
    READ_DATA                 = 0x03,
    FAST_READ                 = 0x0B,
    READ_SFDP_REGISTER        = 0x5A,
    ERASE_SECURITY_REGISTER   = 0x44,
    PROGRAM_SECURITY_REGISTER = 0x42,
    READ_SECURITY_REGISTER    = 0x48,
    INDIVIDUAL_BLOCK_LOCK     = 0x36,
    INDIVIDUAL_BLOCK_UNLOCK   = 0x39,
    READ_BLOCK_LOCK           = 0x3D
} Instruction_table_2;

uint8_t flash_write_enable(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX);

uint8_t flash_write(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX,
                    uint8_t opcode, const uint8_t* data, int16_t len, uint8_t* rx_out);

uint8_t flash_sector_erase(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX,
                           uint32_t address);

uint8_t flash_wait_ready(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX);

uint8_t flash_read_page(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX,
                        Log_Page_t* out, uint32_t address);

uint8_t flash_page_program(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX,
                           flash_buffer* buffer, uint32_t* address);

uint8_t flash_get_id(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX,
                     uint8_t id[3]);

uint8_t flash_recovery(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX,
                       flash_buffer* buffer, uint32_t* start_address, uint32_t* next_seq);
#endif /* DEVICES_FLASH_DRIVER_H_ */
