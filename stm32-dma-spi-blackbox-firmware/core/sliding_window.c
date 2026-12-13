#include "sliding_window.h"

void sw_push(sliding_window *w, const IMU_Sample_t *s)
{
    const int16_t v[6] = { s->ax, s->ay, s->az, s->gx, s->gy, s->gz };
    for (uint8_t k = 0; k < 6; k++) {
        w->sum[k] += v[k] - w->win[k][w->idx];
        w->win[k][w->idx] = v[k];
    }
    if (++w->idx == SW_N) w->idx = 0;
    if (w->fill < SW_N)   w->fill++;
}

uint8_t sw_over_thresh(const sliding_window *w)
{
    if (w->fill < SW_N) return 0;

    int32_t sx = w->sum[0], sy = w->sum[1], sz = w->sum[2];

    int64_t m2 = (int64_t)sx * sx + (int64_t)sy * sy + (int64_t)sz * sz;
    return m2 >= (int64_t)CRASH_THRESH * CRASH_THRESH;
}
