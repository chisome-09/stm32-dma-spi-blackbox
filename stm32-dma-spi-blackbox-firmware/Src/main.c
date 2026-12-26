#include "mpu_driver.h"
#include "flash_driver.h"

int main(){
	//IMU Configuration
	SPI_Handle_t MPU_SPI_Bus ={0};

	MPU_SPI_Bus.Config_Settings.baud_rate = BAUD_3;//1 MHz
	MPU_SPI_Bus.Config_Settings.DFF=BIT_8_DFF;
	MPU_SPI_Bus.Config_Settings.NSS = SOFTWARE_SSM;
	MPU_SPI_Bus.Config_Settings.frame_format = MSB_FIRST;
	MPU_SPI_Bus.Config_Settings.mode = MASTER_MODE;
	MPU_SPI_Bus.Config_Settings.bus_config = two_line_bidi;
	MPU_SPI_Bus.Config_Settings.CPOL = 1;
	MPU_SPI_Bus.Config_Settings.CPHA = CPHA_1;
	MPU_SPI_Bus.pSPIx = SPI1;


	SPI_PeriClockControl(MPU_SPI_Bus.pSPIx,ENABLE);
	SPI_Init(&MPU_SPI_Bus);



DMA_Handle_t mpu_dma_rx = {
    .DMA_Periph = DMA2,
    .DMA_Stream = DMA2_Stream0,
    .DMA_Config = {
        .channel                   = STREAM_CHANNEL_3,
        .stream_number             = 3U,
        .data_transfer_direction   = PERIPH2MEM,
        .priority                  = DMA_VERY_HIGH_PRIORITY, /* RX above TX avoids OVR */
        .data_size                 = BYTE_SIZE,
        .peripheral_size           = BYTE_SIZE,
        .memory_increment_mode     = ENABLE,
        .peripheral_increment_mode = DISABLE,
        .pincos                    = DISABLE,
        .circular_mode             = DISABLE,
        .double_buffer_mode        = DISABLE,
        .current_target            = DMA_M0AR,
        .memory_burst              = DMA_SINGLE_TRANSFER,
        .peripheral_burst          = DMA_SINGLE_TRANSFER,
        .peripheral_flow_controller = DISABLE,
        .direct_mode               = ENABLE,
        .fifo_thres                = 0U,
        .transfer_int              = ENABLE,
        .half_transfer_int         = DISABLE,
        .transfer_err              = ENABLE,
        .direct_mode_err           = ENABLE,
        .fifo_err_int              = DISABLE,
    },
};

DMA_Handle_t mpu_dma_tx = {
    .DMA_Periph = DMA2,
    .DMA_Stream = DMA2_Stream2,
    .DMA_Config = {
        .channel                   = STREAM_CHANNEL_2,
        .stream_number             = 2U,
        .data_transfer_direction   = MEM2PERIPH,
        .priority                  = DMA_HIGH_PRIORITY,
        .data_size                 = BYTE_SIZE,
        .peripheral_size           = BYTE_SIZE,
        .memory_increment_mode     = ENABLE,
        .peripheral_increment_mode = DISABLE,
        .pincos                    = DISABLE,
        .circular_mode             = DISABLE,
        .double_buffer_mode        = DISABLE,
        .current_target            = DMA_M0AR,
        .memory_burst              = DMA_SINGLE_TRANSFER,
        .peripheral_burst          = DMA_SINGLE_TRANSFER,
        .peripheral_flow_controller = DISABLE,
        .direct_mode               = ENABLE,
        .fifo_thres                = 0U,
        .transfer_int              = ENABLE,
        .half_transfer_int         = DISABLE,
        .transfer_err              = ENABLE,
        .direct_mode_err           = ENABLE,
        .fifo_err_int              = DISABLE,
    },
};

dma_init(&mpu_dma_tx);
dma_init(&mpu_dma_rx);

MPU_Config_t mpu_config = MPU_CONFIG_DEFAULT;
while(!mpu_config(&MPU_SPI_Bus,&mpu_dma_tx,&mpu_dma_rx,&mpu_config)){};


	while(1){

	}
}
