#ifndef SLIDING_WINDOW_H_
#define SLIDING_WINDOW_H_
# include "ring_buffer.h"

#define SW_N               15
#define ACCEL_LSB_PER_G    2048                 //at +/- 16g
#define CRASH_G            6                    //Tunable
#define CRASH_THRESH       ((int32_t)(CRASH_G * ACCEL_LSB_PER_G * SW_N))

typedef struct {
    int16_t win[6][SW_N];
    int32_t sum[6];
    uint8_t idx;
    uint8_t fill;
} sliding_window;

void sw_push(sliding_window *w, const IMU_Sample_t *s);
uint8_t sw_over_thresh(const sliding_window *w);
#endif /* SLIDING_WINDOW_H_ */
