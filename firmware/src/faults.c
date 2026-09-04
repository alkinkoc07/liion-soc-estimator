#include "faults.h"

float faults_imbalance_v(const fault_inputs_t *in) {
    if (in->n_cells < 2) {
        return 0.0f;
    }
    int n = in->n_cells;
    if (n > SOC_MAX_CELLS) {
        n = SOC_MAX_CELLS;
    }
    float lo = in->cell_v[0];
    float hi = in->cell_v[0];
    for (int i = 1; i < n; i++) {
        if (in->cell_v[i] < lo) {
            lo = in->cell_v[i];
        }
        if (in->cell_v[i] > hi) {
            hi = in->cell_v[i];
        }
    }
    return hi - lo;
}

uint16_t faults_evaluate(const fault_inputs_t *in, const fault_cfg_t *cfg) {
    uint16_t f = FAULT_NONE;

    int n = in->n_cells;
    if (n > SOC_MAX_CELLS) {
        n = SOC_MAX_CELLS;
    }

    for (int i = 0; i < n; i++) {
        const float v = in->cell_v[i];
        if (v < cfg->cell_v_sane_min || v > cfg->cell_v_sane_max) {
            f |= FAULT_SENSOR_RANGE;
            continue; /* an insane reading is not a real OV/UV */
        }
        if (v > cfg->cell_ov_v) {
            f |= FAULT_CELL_OV;
        }
        if (v < cfg->cell_uv_v) {
            f |= FAULT_CELL_UV;
        }
    }

    if (in->pack_temp_c < cfg->temp_sane_min_c || in->pack_temp_c > cfg->temp_sane_max_c) {
        f |= FAULT_SENSOR_RANGE;
    } else {
        if (in->pack_temp_c > cfg->over_temp_c) {
            f |= FAULT_OVER_TEMP;
        }
        if (in->pack_current_a > 0.0f && in->pack_temp_c < cfg->under_temp_charge_c) {
            f |= FAULT_UNDER_TEMP_CHARGE;
        }
    }

    {
        const float mag = (in->pack_current_a < 0.0f) ? -in->pack_current_a : in->pack_current_a;
        if (mag > cfg->current_sane_max_a) {
            f |= FAULT_SENSOR_RANGE;
        }
    }

    if ((f & FAULT_SENSOR_RANGE) == 0 && n >= 2) {
        if (faults_imbalance_v(in) > cfg->imbalance_v) {
            f |= FAULT_IMBALANCE;
        }
    }

    return f;
}

void faults_monitor_init(fault_monitor_t *m) {
    m->latched = FAULT_NONE;
}

uint16_t faults_monitor_update(fault_monitor_t *m, const fault_inputs_t *in,
                               const fault_cfg_t *cfg) {
    m->latched |= faults_evaluate(in, cfg);
    return m->latched;
}

bool faults_monitor_clear(fault_monitor_t *m, const fault_inputs_t *in, const fault_cfg_t *cfg) {
    if (faults_evaluate(in, cfg) != FAULT_NONE) {
        return false;
    }
    m->latched = FAULT_NONE;
    return true;
}
