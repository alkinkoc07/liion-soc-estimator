/* coulomb_count.h — charge integration for SoC (pure C, host-testable).
 *
 * Sign convention: current > 0 = charging (into pack), < 0 = discharging.
 * Charge is tracked in ampere-seconds and clamped to [0, capacity].
 *
 * No Pico SDK dependencies.
 */
#ifndef SOC_COULOMB_COUNT_H
#define SOC_COULOMB_COUNT_H

typedef struct {
    float capacity_as;   /* usable capacity, ampere-seconds */
    double charge_as;    /* accumulated charge, 0 .. capacity_as. A float is too
                          * coarse here: at 100 Hz a small current adds less than
                          * half a rounding step per sample. */
    float eff_charge;    /* coulombic efficiency applied when charging (<= 1) */
    float eff_discharge; /* efficiency applied when discharging (usually 1) */
    float deadband_a;    /* |I| below this contributes no charge */
} coulomb_t;

/* capacity_ah > 0; soc0_frac is clamped to [0,1]. */
void coulomb_init(coulomb_t *c, float capacity_ah, float soc0_frac);

/* Force the internal charge state to a known SoC fraction (e.g. from OCV). */
void coulomb_set_soc(coulomb_t *c, float soc_frac);

/* Integrate one step. dt_s <= 0 is ignored. Returns the updated SoC fraction. */
float coulomb_update(coulomb_t *c, float current_a, float dt_s);

/* Current SoC fraction [0,1]. */
float coulomb_soc(const coulomb_t *c);

/* Charge throughput helpers (useful for cycle counting / diagnostics). */
float coulomb_charge_as(const coulomb_t *c);

#endif /* SOC_COULOMB_COUNT_H */
