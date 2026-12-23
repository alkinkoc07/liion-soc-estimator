/* Host build of firmware/src/coulomb_count.c — no Pico SDK required.
 * Mirrors tests/test_coulomb_count.py.
 */
#include <math.h>
#include <stdio.h>

#include "../../firmware/src/coulomb_count.c"

static int g_fail = 0;
static int g_total = 0;

#define CHECK(cond, msg)                                                                           \
    do {                                                                                           \
        g_total++;                                                                                 \
        if (!(cond)) {                                                                             \
            g_fail++;                                                                              \
            printf("  FAIL: %s  (%s:%d)\n", (msg), __FILE__, __LINE__);                            \
        }                                                                                          \
    } while (0)

#define CHECK_NEAR(a, b, tol, msg) CHECK(fabs((double) (a) - (double) (b)) <= (tol), msg)

int main(void) {
    printf("test_coulomb_count (host build of firmware/src/coulomb_count.c)\n");

    /* Ah -> As conversion and initial SoC */
    coulomb_t c;
    coulomb_init(&c, 2.5f, 0.4f);
    CHECK_NEAR(c.capacity_as, 2.5f * 3600.0f, 1e-3, "capacity Ah->As");
    CHECK_NEAR(coulomb_soc(&c), 0.4f, 1e-6, "initial SoC");

    /* Sign convention: +I charges, -I discharges */
    coulomb_init(&c, 1.0f, 0.5f);
    coulomb_update(&c, +1.0f, 360.0f);
    CHECK_NEAR(coulomb_soc(&c), 0.6f, 1e-5, "+1A*360s into 1Ah -> +0.1 SoC");
    coulomb_update(&c, -1.0f, 360.0f);
    CHECK_NEAR(coulomb_soc(&c), 0.5f, 1e-5, "-1A*360s -> back to 0.5");

    /* Clamp at 0 and 1 */
    coulomb_init(&c, 1.0f, 1.0f);
    coulomb_update(&c, -2.0f, 3600.0f);
    CHECK(coulomb_soc(&c) == 0.0f, "discharge clamps at 0");
    coulomb_update(&c, -2.0f, 100.0f);
    CHECK(coulomb_soc(&c) == 0.0f, "stays clamped at 0");
    coulomb_init(&c, 1.0f, 0.9f);
    coulomb_update(&c, +5.0f, 3600.0f);
    CHECK(coulomb_soc(&c) == 1.0f, "charge clamps at 1");

    /* Coulombic efficiency on charge only */
    coulomb_init(&c, 1.0f, 0.0f);
    c.eff_charge = 0.9f;
    coulomb_update(&c, +1.0f, 3600.0f);
    CHECK_NEAR(coulomb_soc(&c), 0.9f, 1e-5, "90% efficiency on charge");
    coulomb_init(&c, 1.0f, 1.0f);
    c.eff_charge = 0.9f;
    coulomb_update(&c, -1.0f, 3600.0f);
    CHECK_NEAR(coulomb_soc(&c), 0.0f, 1e-5, "100% efficiency on discharge");

    /* Deadband */
    coulomb_init(&c, 1.0f, 0.5f);
    c.deadband_a = 0.05f;
    for (int i = 0; i < 100000; i++) {
        coulomb_update(&c, 0.03f, 1.0f);
    }
    CHECK_NEAR(coulomb_soc(&c), 0.5f, 1e-6, "current below deadband is ignored");

    /* 100 Hz steps: a small current on a nearly full pack must still add up.
     * With a float accumulator this lost all of the charge. */
    coulomb_init(&c, 2.5f, 0.95f);
    for (int i = 0; i < 360000; i++) {
        coulomb_update(&c, -0.04f, 0.01f);
    }
    CHECK_NEAR(coulomb_soc(&c), 0.95f - 0.04f / 2.5f, 1e-4, "40 mA for 1 h at 100 Hz");

    /* Non-positive dt ignored */
    coulomb_init(&c, 1.0f, 0.5f);
    coulomb_update(&c, 10.0f, 0.0f);
    coulomb_update(&c, 10.0f, -1.0f);
    CHECK_NEAR(coulomb_soc(&c), 0.5f, 1e-9, "dt <= 0 ignored");

    /* set_soc override + clamp */
    coulomb_init(&c, 2.5f, 0.2f);
    coulomb_set_soc(&c, 0.75f);
    CHECK_NEAR(coulomb_soc(&c), 0.75f, 1e-6, "set_soc");
    coulomb_set_soc(&c, 2.0f);
    CHECK(coulomb_soc(&c) == 1.0f, "set_soc clamps");

    printf("%d/%d checks passed\n", g_total - g_fail, g_total);
    return g_fail == 0 ? 0 : 1;
}
