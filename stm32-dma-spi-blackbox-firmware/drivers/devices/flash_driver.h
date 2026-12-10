#ifndef DEVICES_FLASH_DRIVER_H_
#define DEVICES_FLASH_DRIVER_H_
#include <stdint.h>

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

typedef enum {
	READ_UNIQUE_ID           = 0x4B,
	PAGE_PROGRAM             = 0x02,
	SECTOR_ERASE_4KB         = 0x20,
	BLOCK_ERASE_32KB         = 0x52,
	BLOCK_ERASE_64KB         = 0xD8,
	READ_DATA                = 0x03,
	FAST_READ                = 0x0B,
	READ_SFDP_REGISTER       = 0x5A,
	ERASE_SECURITY_REGISTER  = 0x44,
	PROGRAM_SECURITY_REGISTER = 0x42,
	READ_SECURITY_REGISTER   = 0x48,
	INDIVIDUAL_BLOCK_LOCK    = 0x36,
	INDIVIDUAL_BLOCK_UNLOCK  = 0x39,
	READ_BLOCK_LOCK          = 0x3D
} Instruction_table_2;

#define
uint8_t flash_write(void);//takes in page program
uint8_t flash_validate_page(void);//CRC Check
uint32_t	flash_locate_empty(void);//binary search of page headers
uint8_t flash_recovery(void);//Recovery Sequence
uint8_t flash_erase(void);//Erase
uint8_t flash_read(void);
uint8_t flash_reset(void);
uint8_t flash_get_status(void);//Read Status Register
uint8_t flash_modify_status(void);//Modify Status Register
uint8_t flash_get_id(void);
/* Logic To Note
 * To handle not overwritng crash data i will use CPU to check IMU Samples fo rconsistent abnormality then put SPI into lock state.Actually maybe set a lock flag on the ring bufer so there are no more writes to handle bcklogging
 * Also will probably need to impement a sliding window integration over the IMU samples to dteremine if its just turbulence or an at=ctual crash
 */
#endif /* DEVICES_FLASH_DRIVER_H_ */

#endif /* DEVICES_FLASH_DRIVER_H_ */
