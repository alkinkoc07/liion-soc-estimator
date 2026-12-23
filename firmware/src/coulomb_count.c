#include "coulomb_count.h"

static float clampf(float v, float lo, float hi) {
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

void coulomb_init(coulomb_t *c, float capacity_ah, float soc0_frac) {
    const float cap_ah = (capacity_ah > 0.0f) ? capacity_ah : 1.0f;
    c->capacity_as = cap_ah * 3600.0f;
    c->eff_charge = 1.0f;
    c->eff_discharge = 1.0f;
    c->deadband_a = 0.0f;
    coulomb_set_soc(c, soc0_frac);
}

void coulomb_set_soc(coulomb_t *c, float soc_frac) {
    c->charge_as = (double) clampf(soc_frac, 0.0f, 1.0f) * (double) c->capacity_as;
}

float coulomb_update(coulomb_t *c, float current_a, float dt_s) {
    if (dt_s <= 0.0f) {
        return coulomb_soc(c);
    }

    float i = current_a;
    if (i > -c->deadband_a && i < c->deadband_a) {
        i = 0.0f;
    }

    const float eff = (i >= 0.0f) ? c->eff_charge : c->eff_discharge;
    c->charge_as += (double) i * (double) eff * (double) dt_s;
    if (c->charge_as < 0.0) {
        c->charge_as = 0.0;
    } else if (c->charge_as > (double) c->capacity_as) {
        c->charge_as = (double) c->capacity_as;
    }

    return coulomb_soc(c);
}

float coulomb_soc(const coulomb_t *c) {
    if (c->capacity_as <= 0.0f) {
        return 0.0f;
    }
    return (float) (c->charge_as / (double) c->capacity_as);
}

float coulomb_charge_as(const coulomb_t *c) {
    return (float) c->charge_as;
}
