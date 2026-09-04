#include "filter.h"

static float clamp01(float v) {
    if (v < 0.0f) {
        return 0.0f;
    }
    if (v > 1.0f) {
        return 1.0f;
    }
    return v;
}

void ema_init(ema_t *f, float alpha) {
    f->alpha = clamp01(alpha);
    ema_reset(f);
}

void ema_reset(ema_t *f) {
    f->y = 0.0f;
    f->primed = false;
}

float ema_update(ema_t *f, float x) {
    if (!f->primed) {
        f->y = x;
        f->primed = true;
    } else {
        f->y += f->alpha * (x - f->y);
    }
    return f->y;
}

void med3_init(med3_t *f) {
    f->a = 0.0f;
    f->b = 0.0f;
    f->primed = false;
}

static float median3(float x, float y, float z) {
    if ((x >= y && x <= z) || (x <= y && x >= z)) {
        return x;
    }
    if ((y >= x && y <= z) || (y <= x && y >= z)) {
        return y;
    }
    return z;
}

float med3_update(med3_t *f, float x) {
    float out;
    if (!f->primed) {
        f->a = x;
        f->b = x;
        f->primed = true;
        out = x;
    } else {
        out = median3(f->a, f->b, x);
        f->a = f->b;
        f->b = x;
    }
    return out;
}
