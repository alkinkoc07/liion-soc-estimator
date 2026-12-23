/* soc_estimator.h — coulomb counting + OCV drift correction (pure C, host-testable).
 *
 * Primary estimate is coulomb counting. When the pack has been near-rest for
 * long enough, the terminal voltage approximates OCV; the estimator then
 * nudges both the fused SoC and the coulomb-counter state toward the
 * OCV-table SoC, with a slow first-order pull. This bounds long-run
 * drift from current-sense offset without letting a noisy mid-SoC OCV
 * reading yank the estimate around.
 *
 * No Pico SDK dependencies.
 */
#ifndef SOC_ESTIMATOR_H
#define SOC_ESTIMATOR_H

#include <stdbool.h>

#include "coulomb_count.h"

typedef struct {
    coulomb_t cc;
    int series_cells;
    float rest_current_a;  /* filtered |I| below this => "resting" */
    float rest_time_s;     /* continuous rest required before OCV is trusted */
    float rest_filt_tau_s; /* time constant of the |I| filter for the rest gate */
    float correct_tau_s;   /* time constant of the pull toward OCV-SoC while resting */
    float min_sensitivity; /* skip OCV correction where dSoC/dOCV exceeds this [1/V] */

    /* state */
    float i_rest_filt; /* EMA of |I| used only for rest detection */
    float rested_for_s;
    float soc;          /* fused estimate, fraction [0,1] */
    float last_ocv_soc; /* most recent OCV-table SoC used (diagnostics) */
    int corrections;    /* count of OCV corrections applied (diagnostics) */
    bool primed;
} soc_estimator_t;

void soc_est_init(soc_estimator_t *e, float capacity_ah, int series_cells, float soc0_frac);

/* Optional overrides (call after init). */
void soc_est_set_efficiency(soc_estimator_t *e, float eff_charge, float eff_discharge);
void soc_est_set_deadband(soc_estimator_t *e, float amps);
void soc_est_set_rest(soc_estimator_t *e, float rest_current_a, float rest_time_s);
/* Time constants in seconds, so behaviour does not depend on the sample rate.
 * Zero means act at once. */
void soc_est_set_rest_filter(soc_estimator_t *e, float tau_s);
void soc_est_set_correct_tau(soc_estimator_t *e, float tau_s);

/* Seed the estimate from a known SoC (e.g. a long rest before first use). */
void soc_est_seed(soc_estimator_t *e, float soc_frac);

/* Startup helper: if |i_pack| is at/below the rest current, seed SoC from the
 * OCV table (models powering on with the pack already resting) and return
 * true. Otherwise leave the estimator untouched and return false. */
bool soc_est_bootstrap_from_ocv(soc_estimator_t *e, float v_pack, float i_pack);

/* One update. v_pack in volts (full pack), i_pack in amps (>0 = charging),
 * dt_s > 0. Returns the fused SoC fraction. */
float soc_est_update(soc_estimator_t *e, float v_pack, float i_pack, float dt_s);

float soc_est_soc(const soc_estimator_t *e);

#endif /* SOC_ESTIMATOR_H */
