#include "mpu_driver.h"

/** @brief Spin-count limit for each blocking wait (DMA TC, SPI BSY). Must exceed the longest transfer time. */
#ifndef MPU_TIMEOUT
#define MPU_TIMEOUT 100000U
#endif

#define MPU_TRY_WRITE(reg, val) \
    do { if (!mpu_write_reg(pSPIHandle, pDMA_TX, pDMA_RX, (reg), (val))) { return 0; } } while (0)

/**
 * @brief  Waits for a blocking transfer to finish: TX TC (optional), RX TC, then SPI BSY clear.
 * @details Each wait has its own MPU_TIMEOUT spin limit. On timeout both DMA streams are
 *          aborted and chip select is released.
 * @param  pSPIHandle Pointer to the SPI peripheral handle structure.
 * @param  pDMA_TX    Pointer to the TX DMA stream handle structure.
 * @param  pDMA_RX    Pointer to the RX DMA stream handle structure.
 * @param  wait_tx    Nonzero to also wait for the TX stream's TC event.
 * @retval 1 Transfer finished.
 * @retval 0 A wait timed out; the transfer was torn down and CS is high.
 */
static uint8_t mpu_wait_done(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX, uint8_t wait_tx)
{
    uint32_t timeout;

    if (wait_tx) {
        timeout = MPU_TIMEOUT;
        while (dma_take_event(pDMA_TX, DMA_FLAG_TC) != DMA_FLAG_TC) {
            if (--timeout == 0) { goto fail; }
        }
    }
    timeout = MPU_TIMEOUT;
    while (dma_take_event(pDMA_RX, DMA_FLAG_TC) != DMA_FLAG_TC) {
        if (--timeout == 0) { goto fail; }
    }
    timeout = MPU_TIMEOUT;
    while (pSPIHandle->pSPIx->SR & (1U << 7)) {
        if (--timeout == 0) { goto fail; }
    }
    return 1;

fail:
    SPI_DMA_Abort(pSPIHandle, pDMA_TX, pDMA_RX);
    MPU_CS_HIGH();
    return 0;
}

/**
 * @brief  Initiates and completes a non-blocking DMA burst read of MPU6500 sensor registers.
 * @note   Designed to be polled repeatedly inside the main loop. Starts a 15-byte SPI DMA
 *         transfer (1 address byte + 14 sensor bytes) when both DMA streams are idle, and
 *         pushes the 14 received data bytes into the ring buffer upon RX transfer completion.
 *         If the SPI BSY flag does not clear within MPU_TIMEOUT spins after completion, the
 *         transfer is aborted, CS is released and the next call starts a fresh burst.
 * @param  pSPIHandle Pointer to the SPI peripheral handle structure.
 * @param  pDMA_TX    Pointer to the TX DMA stream handle structure.
 * @param  pDMA_RX    Pointer to the RX DMA stream handle structure.
 * @param  buffer     Pointer to the destination ring buffer for the 14 sensor bytes.
 * @retval uint8_t    1 if a 14-byte burst read completed and was written to @p buffer;
 *                    0 if the transfer is still in progress, failed to start or timed out.
 */
uint8_t mpu_read_data(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX, ring_buffer* buffer)
{
    static uint8_t tx_buf[15] = { MPU_ACCEL_XOUT_H | 0x80 };
    static uint8_t rx_buf[15] = {0};
    static uint8_t busy = 0;

    if (!busy) {
        if (pDMA_RX->busy_flag == DMA_BUSY || pDMA_TX->busy_flag == DMA_BUSY) {
            return 0;
        }

        MPU_CS_LOW();

        if (SPI_RX_DMA(pDMA_RX, pSPIHandle, rx_buf, NULL, 15) != SPI_OK) {
            MPU_CS_HIGH();
            return 0;
        }
        if (SPI_TX_DMA(pDMA_TX, pSPIHandle, tx_buf, 15) != SPI_OK) {
            SPI_DMA_Abort(pSPIHandle, pDMA_TX, pDMA_RX);
            MPU_CS_HIGH();
            return 0;
        }

        busy = 1;
        return 0;
    }

    if (dma_take_event(pDMA_RX, DMA_FLAG_TC) == DMA_FLAG_TC) {
        dma_take_event(pDMA_TX, DMA_FLAG_TC);

        uint32_t timeout = MPU_TIMEOUT;
        while (pSPIHandle->pSPIx->SR & (1U << 7)) {
            if (--timeout == 0) {
                SPI_DMA_Abort(pSPIHandle, pDMA_TX, pDMA_RX);
                MPU_CS_HIGH();
                busy = 0;
                return 0;
            }
        }
        MPU_CS_HIGH();

        for (uint8_t i = 1; i < 15; i++) {
            write_buffer(buffer, &rx_buf[i]);
        }

        busy = 0;
        return 1;
    }

    return 0;
}

/**
 * @brief  Read a single register from the MPU-6500 over SPI using DMA.
 *
 * @details Asserts chip select, then runs a 2-byte full-duplex transfer:
 *          byte 0 is the register address with the read bit (bit 7) set,
 *          byte 1 is a dummy byte (0xFF) that clocks out the register value.
 *          The RX DMA stream is armed before the TX stream so no incoming
 *          byte is missed. The function blocks until both DMA transfers
 *          complete and the SPI peripheral is no longer busy, and then
 *          releases chip select.
 *
 * @param[in]  pSPIHandle  Pointer to the SPI handle connected to the MPU-6500.
 * @param[in]  pDMA_TX     Pointer to the DMA handle used for SPI transmit.
 * @param[in]  pDMA_RX     Pointer to the DMA handle used for SPI receive.
 * @param[in]  reg         Register address to read (see @ref MPU_General_Reg).
 * @param[out] reg_val     Pointer that receives the register value (rx_buf[1]).
 *
 * @retval 1  Success, @p reg_val was written.
 * @retval 0  A DMA/SPI setup call failed or a wait timed out; @p reg_val is unchanged.
 *
 * @note  Blocking: busy-waits on the DMA transfer-complete events and the
 *        SPI BSY flag (SR bit 7), each limited to MPU_TIMEOUT spins.
 * @note  CS is controlled via MPU_CS_LOW() / MPU_CS_HIGH().
 */
uint8_t mpu_read_reg(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX, MPU_General_Reg reg, uint8_t* reg_val)
{
    uint8_t tx_buf[2] = { (uint8_t)reg | 0x80, 0xFF };
    uint8_t rx_buf[2] = { 0 };

    if (reg_val == NULL) {
        return 0;
    }

    MPU_CS_LOW();

    if (SPI_RX_DMA(pDMA_RX, pSPIHandle, rx_buf, NULL, 2) != SPI_OK) {
        MPU_CS_HIGH();
        return 0;
    }

    if (SPI_TX_DMA(pDMA_TX, pSPIHandle, tx_buf, 2) != SPI_OK) {
        SPI_DMA_Abort(pSPIHandle, pDMA_TX, pDMA_RX);
        MPU_CS_HIGH();
        return 0;
    }

    if (!mpu_wait_done(pSPIHandle, pDMA_TX, pDMA_RX, 1)) {
        return 0;
    }

    MPU_CS_HIGH();

    *reg_val = rx_buf[1];
    return 1;
}

/**
 * @brief  Reads the WHO_AM_I identification register from the MPU6500 via SPI DMA.
 * @note   Performs a blocking 2-byte full-duplex DMA transfer (1 read command byte +
 *         1 dummy byte) and waits for both DMA streams and the SPI busy flag to clear
 *         before deasserting Chip Select.
 * @param  pSPIHandle Pointer to the SPI peripheral handle structure.
 * @param  pDMA_TX    Pointer to the TX DMA stream handle structure.
 * @param  pDMA_RX    Pointer to the RX DMA stream handle structure.
 * @retval uint8_t    Device ID read from the WHO_AM_I register (expected 0x70 for MPU6500),
 *                    or 0 if the DMA transfer failed to start or timed out.
 */
uint8_t mpu_who_am_i(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX)
{
    uint8_t id = 0;
    if (!mpu_read_reg(pSPIHandle, pDMA_TX, pDMA_RX, WHO_AM_I, &id)) {
        return 0;
    }
    return id;
}

/**
 * @brief  Writes a single byte to an MPU6500 register using blocking SPI DMA.
 * @param  pSPIHandle Pointer to the SPI peripheral handle structure.
 * @param  pDMA_TX    Pointer to the TX DMA stream handle structure.
 * @param  pDMA_RX    Pointer to the RX DMA stream handle structure.
 * @param  reg        Target register address (bit 7 is masked off).
 * @param  value      Data byte to write into the register.
 * @retval uint8_t    1 on success, 0 if parameters are invalid, DMA failed to start or a wait timed out.
 */
uint8_t mpu_write_reg(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX, const uint8_t reg, const uint8_t value)
{
    if (pSPIHandle == NULL || pDMA_TX == NULL || pDMA_RX == NULL) {
        return 0;
    }

    uint8_t tx_buf[2] = { (uint8_t)(reg & ~(1U << 7)), value };
    uint8_t rx_buf[2] = {0};

    MPU_CS_LOW();

    uint8_t rx_state = SPI_RX_DMA(pDMA_RX, pSPIHandle, rx_buf, NULL, 2) ;
    if (rx_state!=SPI_OK){
    	if(rx_state == SPI_BUSY){
    		return 0;
    	}
        MPU_CS_HIGH();
        return 0;
    }

    if (SPI_TX_DMA(pDMA_TX, pSPIHandle, tx_buf, 2) != SPI_OK) {
        SPI_DMA_Abort(pSPIHandle, pDMA_TX, pDMA_RX);
        MPU_CS_HIGH();
        return 0;
    }

    if (!mpu_wait_done(pSPIHandle, pDMA_TX, pDMA_RX, 1)) {
        return 0;
    }

    MPU_CS_HIGH();
    return 1;
}

/**
 * @brief  Reads one 14-byte sample (accel, temperature, gyro) and adds it to a running sum.
 * @details Performs a 15-byte full-duplex burst starting at ACCEL_XOUT_H. rx_buf[0] is the
 *          dummy byte received during the address byte. Accel X/Y/Z are at rx_buf[1..6],
 *          temperature at rx_buf[7..8] (ignored), gyro X/Y/Z at rx_buf[9..14].
 * @param  pSPIHandle Pointer to the SPI peripheral handle structure.
 * @param  pDMA_TX    Pointer to the TX DMA stream handle structure.
 * @param  pDMA_RX    Pointer to the RX DMA stream handle structure.
 * @param  sum        Array of 6 accumulators: ax, ay, az, gx, gy, gz. Must be zeroed by the caller.
 * @retval uint8_t    1 on success, 0 if @p sum is NULL, a DMA/SPI setup call failed or a wait timed out.
 * @note   Blocking, each wait limited to MPU_TIMEOUT spins. Uses static buffers, so it is not reentrant.
 */
uint8_t compute_total_bias(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX, int32_t* sum)
{
    static uint8_t tx_buf[15] = { MPU_ACCEL_XOUT_H | 0x80 };
    static uint8_t rx_buf[15];

    if (sum == NULL) {
        return 0;
    }

    MPU_CS_LOW();

    if (SPI_RX_DMA(pDMA_RX, pSPIHandle, rx_buf, NULL, 15) != SPI_OK) {
        MPU_CS_HIGH();
        return 0;
    }

    if (SPI_TX_DMA(pDMA_TX, pSPIHandle, tx_buf, 15) != SPI_OK) {
        SPI_DMA_Abort(pSPIHandle, pDMA_TX, pDMA_RX);
        MPU_CS_HIGH();
        return 0;
    }

    if (!mpu_wait_done(pSPIHandle, pDMA_TX, pDMA_RX, 0)) {
        return 0;
    }

    MPU_CS_HIGH();

    for (int i = 0; i < 6; i++) {
        int idx = (i < 3) ? (1 + 2 * i) : (9 + 2 * (i - 3));
        int16_t v = (int16_t)(((uint16_t)rx_buf[idx] << 8) | rx_buf[idx + 1]);
        sum[i] += v;
    }

    return 1;
}

/**
 * @brief  Averages 2000 samples, builds the gyro offset burst and computes the accel offsets.
 * @details Takes 2000 readings 1 ms apart. The negated average of each gyro axis is stored as a
 *          big-endian int16 in @p offset[1..6]; @p offset[0] must already hold MPU_X_OFFS_USR.
 *          For accel, X and Y are measured against 0 g and Z against +1 g. The negated error
 *          is converted to accel offset register units: 15-bit value with 0.98 mg steps,
 *          fixed +-16 g scale, which is 2048 per g in the 16-bit register word, so
 *          word = counts * FS_g / 16. The result is clamped to int16 and bit 0 (reserved) is cleared.
 * @param  pSPIHandle    Pointer to the SPI peripheral handle structure.
 * @param  pDMA_TX       Pointer to the TX DMA stream handle structure.
 * @param  pDMA_RX       Pointer to the RX DMA stream handle structure.
 * @param  offset        7-byte buffer: address byte followed by 6 offset bytes (X H/L, Y H/L, Z H/L).
 * @param  accel_fs_g    Configured accel full-scale in g (2, 4, 8 or 16).
 * @param  accel_offset  Output: 3 absolute accel offset words (X, Y, Z) ready to write.
 * @retval uint8_t       1 on success, 0 if a pointer is NULL, @p accel_fs_g is 0 or a sample read failed.
 * @note   The board must be stationary and flat with Z up during the measurement.
 * @note   The offset registers must be zero while measuring, see mpu_clear_offsets().
 * @note   The gyro offset registers use the +-1000 dps scale; the gyro value is not rescaled here.
 */
uint8_t compute_DC_bias(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX, uint8_t* offset, uint16_t accel_fs_g, int16_t* accel_offset)
{
    int32_t total_DC[6] = {0};
    const int number_of_readings = 2000;

    if (offset == NULL || accel_offset == NULL || accel_fs_g == 0) {
        return 0;
    }

    for (int i = 0; i < number_of_readings; i++) {
        if (!compute_total_bias(pSPIHandle, pDMA_TX, pDMA_RX, total_DC)) {
            return 0;
        }
        delay_ms(1);
    }

    int16_t x_offset = -total_DC[3] / number_of_readings;
    offset[1] = (uint8_t)((uint16_t)x_offset >> 8);
    offset[2] = (uint8_t)((uint16_t)x_offset & 0xFFU);

    int16_t y_offset = -total_DC[4] / number_of_readings;
    offset[3] = (uint8_t)((uint16_t)y_offset >> 8);
    offset[4] = (uint8_t)((uint16_t)y_offset & 0xFFU);

    int16_t z_offset = -total_DC[5] / number_of_readings;
    offset[5] = (uint8_t)((uint16_t)z_offset >> 8);
    offset[6] = (uint8_t)((uint16_t)z_offset & 0xFFU);

    int32_t one_g = 32768 / (int32_t)accel_fs_g;

    int32_t x_err = total_DC[0] / number_of_readings;
    int32_t y_err = total_DC[1] / number_of_readings;
    int32_t z_err = total_DC[2] / number_of_readings - one_g;

    int32_t x_word = -(x_err * (int32_t)accel_fs_g) / 16;
    int32_t y_word = -(y_err * (int32_t)accel_fs_g) / 16;
    int32_t z_word = -(z_err * (int32_t)accel_fs_g) / 16;

    if (x_word > 32767)  { x_word = 32767; }
    if (x_word < -32768) { x_word = -32768; }
    if (y_word > 32767)  { y_word = 32767; }
    if (y_word < -32768) { y_word = -32768; }
    if (z_word > 32767)  { z_word = 32767; }
    if (z_word < -32768) { z_word = -32768; }

    accel_offset[0] = (int16_t)x_word;
    accel_offset[1] = (int16_t)y_word;
    accel_offset[2] = (int16_t)z_word;

    return 1;
}

/**
 * @brief  Overwrites one accel offset register pair with an absolute value.
 * @details The pair holds a 15-bit signed value in bits [15:1] (0.98 mg steps, +-16 g in all
 *          full-scale modes). @p offset is already in register-word units, so the high byte is
 *          written as is and bit 0 (reserved) of the low byte is written as 0.
 * @param  pSPIHandle Pointer to the SPI peripheral handle structure.
 * @param  pDMA_TX    Pointer to the TX DMA stream handle structure.
 * @param  pDMA_RX    Pointer to the RX DMA stream handle structure.
 * @param  reg_h      High-byte register of the pair (MPU_XA/YA/ZA_OFFSET_H); low byte is reg_h + 1.
 * @param  offset     Absolute offset in register-word units.
 * @retval uint8_t    1 on success, 0 if a write failed.
 */
static uint8_t mpu_set_accel_offset(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX, MPU_General_Reg reg_h, int16_t offset)
{
    uint8_t high = (uint8_t)(((uint16_t)offset) >> 8);
    uint8_t low = (uint8_t)(((uint16_t)offset) & 0xFEU);

    if (!mpu_write_reg(pSPIHandle, pDMA_TX, pDMA_RX, (uint8_t)reg_h, high)) {
        return 0;
    }
    return mpu_write_reg(pSPIHandle, pDMA_TX, pDMA_RX, (uint8_t)(reg_h + 1), low);
}

/**
 * @brief  Writes zero to all gyro and accel offset registers.
 * @details Called before calibration so the 2000 samples are measured raw. This is what makes
 *          overwriting the offset registers afterwards correct.
 * @param  pSPIHandle Pointer to the SPI peripheral handle structure.
 * @param  pDMA_TX    Pointer to the TX DMA stream handle structure.
 * @param  pDMA_RX    Pointer to the RX DMA stream handle structure.
 * @retval uint8_t    1 on success, 0 if a write failed.
 */
static uint8_t mpu_clear_offsets(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX)
{
    for (uint8_t i = 0; i < 6; i++) {
        if (!mpu_write_reg(pSPIHandle, pDMA_TX, pDMA_RX, (uint8_t)(MPU_X_OFFS_USR + i), 0)) {
            return 0;
        }
    }

    if (!mpu_set_accel_offset(pSPIHandle, pDMA_TX, pDMA_RX, MPU_XA_OFFSET_H, 0)) {
        return 0;
    }
    if (!mpu_set_accel_offset(pSPIHandle, pDMA_TX, pDMA_RX, MPU_YA_OFFSET_H, 0)) {
        return 0;
    }
    return mpu_set_accel_offset(pSPIHandle, pDMA_TX, pDMA_RX, MPU_ZA_OFFSET_H, 0);
}

/**
 * @brief Configures the MPU inertial measurement unit registers over SPI using DMA.
 *
 * Initializes power management, clock source, sample rate, digital low-pass filters,
 * full-scale ranges, FIFO routing, Wake-on-Motion settings, and interrupt behavior
 * in sequence based on the provided configuration structure. It then clears the offset
 * registers, calibrates the gyro and accel DC bias, and overwrites the offset registers
 * with the result.
 *
 * @param[in,out] pSPIHandle Pointer to the SPI peripheral handle structure.
 * @param[in,out] pDMA_TX    Pointer to the TX DMA stream/channel handle used for SPI writes.
 * @param[in,out] pDMA_RX    Pointer to the RX DMA stream/channel handle used for SPI reads.
 * @param[in]     config     Pointer to a populated @ref MPU_Config_t structure containing
 *                           the desired sensor configuration parameters.
 *
 * @retval 1  Configuration, calibration and offset writes completed successfully.
 * @retval 0  @p config is NULL, or a register write, calibration or offset write failed
 *            or timed out.
 *
 * @note The board must be stationary and flat with Z up during the roughly 2 s calibration.
 * @note Ensure @p pSPIHandle, @p pDMA_TX and @p pDMA_RX are initialized prior to calling
 *       this function.
 */
uint8_t mpu_config(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX, const MPU_Config_t* config)
{
    if (config == NULL) {
        return 0;
    }

    uint8_t reg_val = 0;

    reg_val = MPU_SET_FIELD(config->clksel, MPU_PWR1_CLKSEL) |
              (config->pwr1_flags & ~MPU_PWR1_CLKSEL_Msk);
    MPU_TRY_WRITE(MPU_PWR_MGMT_1, reg_val);

    reg_val = MPU_SET_FIELD(config->lp_wake_ctrl, MPU_PWR2_LP_WAKE_CTRL) |
              (config->pwr2_flags & ~MPU_PWR2_LP_WAKE_CTRL_Msk);
    MPU_TRY_WRITE(MPU_PWR_MGMT_2, reg_val);

    MPU_TRY_WRITE(MPU_USER_CONTROL, config->user_ctrl);
    MPU_TRY_WRITE(MPU_SMPLRT_DIV, config->smplrt_div);

    reg_val = MPU_SET_FIELD(config->dlpf_cfg, MPU_CONFIG_DLPF_CFG) |
              MPU_SET_FIELD(config->ext_sync_set, MPU_CONFIG_EXT_SYNC_SET) |
              MPU_SET_FIELD(config->fifo_mode, MPU_CONFIG_FIFO_MODE);
    MPU_TRY_WRITE(MPU_REG_CONFIG, reg_val);

    reg_val = MPU_SET_FIELD(config->gyro_fchoice_b, MPU_GYRO_FCHOICE_B) |
              MPU_SET_FIELD(config->gyro_fs_sel, MPU_GYRO_FS_SEL);
    MPU_TRY_WRITE(MPU_REG_GYRO_CONFIG, reg_val);

    reg_val = MPU_SET_FIELD(config->accel_fs_sel, MPU_ACCEL_FS_SEL);
    MPU_TRY_WRITE(MPU_REG_ACCEL_CONFIG, reg_val);

    reg_val = MPU_SET_FIELD(config->accel_dlpf_cfg, MPU_ACCEL2_A_DLPF_CFG) |
              MPU_SET_FIELD(config->accel_fchoice_b, MPU_ACCEL2_FCHOICE_B);
    MPU_TRY_WRITE(MPU_REG_ACCEL_CONFIG2, reg_val);

    reg_val = MPU_SET_FIELD(config->lposc_clksel, MPU_LP_ODR_LPOSC_CLKSEL);
    MPU_TRY_WRITE(MPU_REG_LP_ACCEL_ODR, reg_val);

    MPU_TRY_WRITE(MPU_REG_WOM_THR, config->wom_threshold);
    MPU_TRY_WRITE(MPU_REG_FIFO_EN, config->fifo_en);
    MPU_TRY_WRITE(MPU_ACCEL_INTEL_CTRL, config->accel_int_ctrl);
    MPU_TRY_WRITE(MPU_INT_PIN_CFG, config->int_pin_cfg);
    MPU_TRY_WRITE(MPU_INT_ENABLE, config->int_enable);

    if (!mpu_clear_offsets(pSPIHandle, pDMA_TX, pDMA_RX)) {
        return 0;
    }

    delay_ms(50);

    uint8_t gyro_offset[7] = { MPU_X_OFFS_USR, 0, 0, 0, 0, 0, 0 };
    int16_t accel_offset[3] = {0};
    uint16_t accel_fs_g = (uint16_t)(2U << config->accel_fs_sel);

    if (!compute_DC_bias(pSPIHandle, pDMA_TX, pDMA_RX, gyro_offset, accel_fs_g, accel_offset)) {
        return 0;
    }

    uint8_t rx_buf[7] = {0};
    MPU_CS_LOW();

    if (SPI_RX_DMA(pDMA_RX, pSPIHandle, rx_buf, NULL, 7) != SPI_OK) {
        MPU_CS_HIGH();
        return 0;
    }

    if (SPI_TX_DMA(pDMA_TX, pSPIHandle, gyro_offset, 7) != SPI_OK) {
        SPI_DMA_Abort(pSPIHandle, pDMA_TX, pDMA_RX);
        MPU_CS_HIGH();
        return 0;
    }

    if (!mpu_wait_done(pSPIHandle, pDMA_TX, pDMA_RX, 1)) {
        return 0;
    }

    MPU_CS_HIGH();

    if (!mpu_set_accel_offset(pSPIHandle, pDMA_TX, pDMA_RX, MPU_XA_OFFSET_H, accel_offset[0])) {
        return 0;
    }
    if (!mpu_set_accel_offset(pSPIHandle, pDMA_TX, pDMA_RX, MPU_YA_OFFSET_H, accel_offset[1])) {
        return 0;
    }
    return mpu_set_accel_offset(pSPIHandle, pDMA_TX, pDMA_RX, MPU_ZA_OFFSET_H, accel_offset[2]);
}

/**
 * @brief  Read-modify-write of a bit field in an MPU register.
 * @param  pSPIHandle Pointer to the SPI peripheral handle structure.
 * @param  pDMA_TX    Pointer to the TX DMA stream handle structure.
 * @param  pDMA_RX    Pointer to the RX DMA stream handle structure.
 * @param  reg        Register to modify.
 * @param  mask       Field mask, unshifted (e.g. 0x0F for a 4-bit field).
 * @param  position   Bit position of the field's least significant bit.
 * @param  value      New field value, unshifted. Bits outside @p mask are discarded.
 * @retval uint8_t    1 on success, 0 if the read or write failed.
 */
uint8_t mpu_modify_reg(SPI_Handle_t* pSPIHandle, DMA_Handle_t* pDMA_TX, DMA_Handle_t* pDMA_RX, MPU_General_Reg reg, uint8_t mask, uint8_t position, uint8_t value)
{
    uint8_t reg_val = 0;

    if (mpu_read_reg(pSPIHandle, pDMA_TX, pDMA_RX, reg, &reg_val) == 0) {
        return 0;
    }

    reg_val &= (uint8_t)~(mask << position);
    reg_val |= (uint8_t)((value & mask) << position);

    return mpu_write_reg(pSPIHandle, pDMA_TX, pDMA_RX, reg, reg_val);
}

/**
 * @brief  Unpacks one 14-byte MPU6500 frame from the byte ring into an IMU_Sample_t
 *         and pushes it onto the IMU sample ring.
 * @details Frame layout, all big-endian: bytes 0-5 accel X/Y/Z, bytes 6-7 temperature,
 *          bytes 8-13 gyro X/Y/Z. Bytes are only consumed when a full frame is available.
 * @param  data_buffer  Byte ring filled by mpu_read_data().
 * @param  dest         IMU sample ring that receives the unpacked sample.
 * @retval 1  One sample was pushed.
 * @retval 0  Fewer than 14 bytes were available, or the IMU ring was full.
 */
uint8_t process_sample(ring_buffer* data_buffer, imu_buffer* dest)
{
    uint8_t raw[14];
    IMU_Sample_t sample;

    if (((data_buffer->head - data_buffer->tail) & 63) < 14) {
        return 0;
    }

    for (uint8_t i = 0; i < 14; i++) {
        read_buffer(data_buffer, &raw[i]);
    }

    sample.ax   = (int16_t)((raw[0]  << 8) | raw[1]);
    sample.ay   = (int16_t)((raw[2]  << 8) | raw[3]);
    sample.az   = (int16_t)((raw[4]  << 8) | raw[5]);
    sample.gx   = (int16_t)((raw[8]  << 8) | raw[9]);
    sample.gy   = (int16_t)((raw[10] << 8) | raw[11]);
    sample.gz   = (int16_t)((raw[12] << 8) | raw[13]);

    sw_push(&g_window,&sample);
    g_flag = sw_over_thresh(&g_window);
    return write_imu_buffer(dest, &sample);
}
