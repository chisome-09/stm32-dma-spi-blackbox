#ifndef LOG_PACKET_H
#define LOG_PACKET_H
#include <stdint.h>
#include <assert.h>


//IMU Sample
typedef struct __attribute__((packed)) {
    uint64_t dt_ms;
    int16_t ax,ay,az;
    int16_t gx,gy,gz;
} IMU_Sample_t;			/*12 bytes*/


typedef struct __attribute__((packed, aligned(4))) {
    uint64_t seq_num;
    uint16_t magic;
    uint8_t  no_of_valid_readings;
    uint8_t  reserved;
    IMU_Sample_t IMU_Samples[20];
    uint32_t crc32;
} Log_Page_t;		/*256 bytes*/

// Compile-time check so the build fails immediately if the size ever drifts
static_assert(sizeof(Log_Page_t) == FLASH_PAGE_SIZE, "Log_Page_t must be exactly 256 bytes!");
			/*256 bytes*/
#endif

//8 bytes of wasted space
