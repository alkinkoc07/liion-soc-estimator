#include "soc_estimator.h"

#include <math.h>

#include "ocv.h"

static float clampf(float v, float lo, float hi) {
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

/* Fraction of the way a first-order lag moves in one step of dt_s. */
static float lag_fraction(float dt_s, float tau_s) {
    return (tau_s > 0.0f) ? -expm1f(-dt_s / tau_s) : 1.0f;
}

void soc_est_init(soc_estimator_t *e, float capacity_ah, int series_cells, float soc0_frac) {
    coulomb_init(&e->cc, capacity_ah, soc0_frac);
    e->series_cells = (series_cells > 0) ? series_cells : 1;
    e->rest_current_a = 0.10f;
    e->rest_time_s = 300.0f;
    e->rest_filt_tau_s = 19.5f;
    e->correct_tau_s = 19.5f;
    e->min_sensitivity = 12.0f; /* 1/V; ~ flat-region slope of the generic curve */
    e->i_rest_filt = 0.0f;
    e->rested_for_s = 0.0f;
    e->soc = clampf(soc0_frac, 0.0f, 1.0f);
    e->last_ocv_soc = e->soc;
    e->corrections = 0;
    e->primed = false;
}

void soc_est_set_efficiency(soc_estimator_t *e, float eff_charge, float eff_discharge) {
    e->cc.eff_charge = clampf(eff_charge, 0.0f, 1.0f);
    e->cc.eff_discharge = clampf(eff_discharge, 0.0f, 1.0f);
}

void soc_est_set_deadband(soc_estimator_t *e, float amps) {
    e->cc.deadband_a = (amps > 0.0f) ? amps : 0.0f;
}

void soc_est_set_rest(soc_estimator_t *e, float rest_current_a, float rest_time_s) {
    e->rest_current_a = (rest_current_a > 0.0f) ? rest_current_a : 0.0f;
    e->rest_time_s = (rest_time_s > 0.0f) ? rest_time_s : 0.0f;
}

void soc_est_set_correct_tau(soc_estimator_t *e, float tau_s) {
    e->correct_tau_s = (tau_s > 0.0f) ? tau_s : 0.0f;
}

void soc_est_seed(soc_estimator_t *e, float soc_frac) {
    const float s = clampf(soc_frac, 0.0f, 1.0f);
    e->soc = s;
    coulomb_set_soc(&e->cc, s);
    e->rested_for_s = 0.0f;
}

void soc_est_set_rest_filter(soc_estimator_t *e, float tau_s) {
    e->rest_filt_tau_s = (tau_s > 0.0f) ? tau_s : 0.0f;
}

bool soc_est_bootstrap_from_ocv(soc_estimator_t *e, float v_pack, float i_pack) {
    const float mag = (i_pack < 0.0f) ? -i_pack : i_pack;
    if (mag > e->rest_current_a) {
        return false;
    }
    const float cell_ocv = v_pack / (float) e->series_cells;
    soc_est_seed(e, soc_from_ocv(cell_ocv));
    return true;
}

float soc_est_update(soc_estimator_t *e, float v_pack, float i_pack, float dt_s) {
    if (dt_s <= 0.0f) {
        return e->soc;
    }

    /* 1) Coulomb counting is always the primary integrator. */
    const float cc_soc = coulomb_update(&e->cc, i_pack, dt_s);
    e->soc = cc_soc;

    /* 2) Track how long the pack has been near rest, gating on a filtered
     *    |I| so a single noisy current sample does not reset the timer. */
    const float mag = (i_pack < 0.0f) ? -i_pack : i_pack;
    if (!e->primed) {
        e->i_rest_filt = mag;
        e->primed = true;
    } else {
        e->i_rest_filt += lag_fraction(dt_s, e->rest_filt_tau_s) * (mag - e->i_rest_filt);
    }
    if (e->i_rest_filt <= e->rest_current_a && mag <= (2.0f * e->rest_current_a)) {
        e->rested_for_s += dt_s;
    } else {
        e->rested_for_s = 0.0f;
    }

    /* 3) If rested long enough, correct toward the OCV-table SoC. */
    if (e->rested_for_s >= e->rest_time_s && e->rest_time_s > 0.0f) {
        const float cell_ocv = v_pack / (float) e->series_cells;
        const float sens = soc_ocv_sensitivity(cell_ocv); /* dSoC/dOCV [1/V] */
        e->last_ocv_soc = soc_from_ocv(cell_ocv);

        /* Only trust OCV where the curve is steep enough. */
        if (sens > 0.0f && sens <= e->min_sensitivity) {
            const float gain = lag_fraction(dt_s, e->correct_tau_s);
            const float corrected = e->soc + gain * (e->last_ocv_soc - e->soc);
            e->soc = clampf(corrected, 0.0f, 1.0f);
            coulomb_set_soc(&e->cc, e->soc);
            e->corrections++;
        }
    }

    return e->soc;
}

float soc_est_soc(const soc_estimator_t *e) {
    return e->soc;
}
