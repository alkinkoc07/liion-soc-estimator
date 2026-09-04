#include "ocv.h"

/* ---------------------------------------------------------------------------
 * GENERIC / ILLUSTRATIVE per-cell OCV(SoC) rest curve for a Li-ion cell.
 * Strictly increasing in both columns. NOT from a specific datasheet.
 * Characterise your own cells (docs/ocv-methodology.md) and replace this.
 * ------------------------------------------------------------------------- */
typedef struct {
    float soc;
    float ocv;
} ocv_point_t;

static const ocv_point_t k_table[] = {
    {0.00f, 3.000f}, {0.05f, 3.350f}, {0.10f, 3.500f}, {0.20f, 3.600f},
    {0.30f, 3.670f}, {0.40f, 3.730f}, {0.50f, 3.800f}, {0.60f, 3.880f},
    {0.70f, 3.960f}, {0.80f, 4.050f}, {0.90f, 4.130f}, {1.00f, 4.200f},
};

static const size_t k_n = sizeof(k_table) / sizeof(k_table[0]);

size_t ocv_table_size(void) {
    return k_n;
}

float ocv_table_soc(size_t i) {
    return (i < k_n) ? k_table[i].soc : k_table[k_n - 1].soc;
}

float ocv_table_ocv(size_t i) {
    return (i < k_n) ? k_table[i].ocv : k_table[k_n - 1].ocv;
}

static float lerp(float x0, float y0, float x1, float y1, float x) {
    if (x1 == x0) {
        return y0;
    }
    return y0 + (y1 - y0) * (x - x0) / (x1 - x0);
}

float ocv_from_soc(float soc_frac) {
    if (soc_frac <= k_table[0].soc) {
        return k_table[0].ocv;
    }
    if (soc_frac >= k_table[k_n - 1].soc) {
        return k_table[k_n - 1].ocv;
    }
    for (size_t i = 1; i < k_n; i++) {
        if (soc_frac <= k_table[i].soc) {
            return lerp(k_table[i - 1].soc, k_table[i - 1].ocv, k_table[i].soc, k_table[i].ocv,
                        soc_frac);
        }
    }
    return k_table[k_n - 1].ocv;
}

float soc_from_ocv(float cell_ocv_v) {
    if (cell_ocv_v <= k_table[0].ocv) {
        return k_table[0].soc;
    }
    if (cell_ocv_v >= k_table[k_n - 1].ocv) {
        return k_table[k_n - 1].soc;
    }
    for (size_t i = 1; i < k_n; i++) {
        if (cell_ocv_v <= k_table[i].ocv) {
            return lerp(k_table[i - 1].ocv, k_table[i - 1].soc, k_table[i].ocv, k_table[i].soc,
                        cell_ocv_v);
        }
    }
    return k_table[k_n - 1].soc;
}

float soc_ocv_sensitivity(float cell_ocv_v) {
    if (cell_ocv_v <= k_table[0].ocv || cell_ocv_v >= k_table[k_n - 1].ocv) {
        return 0.0f;
    }
    for (size_t i = 1; i < k_n; i++) {
        if (cell_ocv_v <= k_table[i].ocv) {
            const float d_ocv = k_table[i].ocv - k_table[i - 1].ocv;
            const float d_soc = k_table[i].soc - k_table[i - 1].soc;
            return (d_ocv > 0.0f) ? (d_soc / d_ocv) : 0.0f;
        }
    }
    return 0.0f;
}
