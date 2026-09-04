/* filter.h — small signal-conditioning filters (pure C, host-testable). */
#ifndef SOC_FILTER_H
#define SOC_FILTER_H

#include <stdbool.h>

/* First-order exponential moving average. */
typedef struct {
    float alpha; /* 0..1; 1 = passthrough */
    float y;
    bool primed;
} ema_t;

void ema_init(ema_t *f, float alpha);
void ema_reset(ema_t *f);
float ema_update(ema_t *f, float x);

/* Median-of-3 spike rejector (keeps the last two samples). */
typedef struct {
    float a, b;
    bool primed;
} med3_t;

void med3_init(med3_t *f);
float med3_update(med3_t *f, float x);

#endif /* SOC_FILTER_H */
