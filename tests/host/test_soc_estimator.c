/* Host build of firmware/src/soc_estimator.c, filter.c and cells.h.
 *
 * The firmware runs at 100 Hz and the synthetic logs at 1 Hz, so these checks
 * make sure the estimator behaves the same at both rates.
 */
#include <math.h>
#include <stdio.h>

#include "../../firmware/src/cells.h"
#include "../../firmware/src/coulomb_count.c"
#include "../../firmware/src/filter.c"
#include "../../firmware/src/ocv.c"
/* clampf is static in both coulomb_count.c and soc_estimator.c */
#define clampf soc_est_clampf
#include "../../firmware/src/soc_estimator.c"
#undef clampf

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

/* Start 10 % high, rest for `rest_s`, and return the SoC. */
static float rest_from_error(float dt_s, float rest_s, int *corrections) {
    soc_estimator_t e;
    soc_est_init(&e, 2.5f, 4, 0.65f);
    const float v_pack = 4.0f * ocv_from_soc(0.55f);
    const int n = (int) (rest_s / dt_s + 0.5f);
    for (int i = 0; i < n; i++) {
        soc_est_update(&e, v_pack, 0.0f, dt_s);
    }
    *corrections = e.corrections;
    return soc_est_soc(&e);
}

/* Seconds after a 2 A discharge stops until rest starts to be counted. */
static float rest_detect_delay(float dt_s) {
    soc_estimator_t e;
    soc_est_init(&e, 2.5f, 4, 0.5f);
    for (int i = 0; i < (int) (200.0f / dt_s); i++) {
        soc_est_update(&e, 14.8f, -2.0f, dt_s);
    }
    int n = 0;
    while (e.rested_for_s <= 0.0f && n < 100000) {
        soc_est_update(&e, 14.8f, 0.0f, dt_s);
        n++;
    }
    return (float) n * dt_s;
}

int main(void) {
    printf("test_soc_estimator (host build of soc_estimator.c, filter.c, cells.h)\n");
    int n1;
    int n100;

    /* No correction before the dwell time, at either rate. */
    CHECK_NEAR(rest_from_error(1.0f, 290.0f, &n1), 0.65f, 1e-5, "1 Hz: no early correction");
    CHECK_NEAR(rest_from_error(0.01f, 290.0f, &n100), 0.65f, 1e-5, "100 Hz: no early correction");
    CHECK(n1 == 0 && n100 == 0, "correction count is zero");

    /* The same slow pull at both rates, not a jump. */
    const float a = rest_from_error(1.0f, 320.0f, &n1);
    const float b = rest_from_error(0.01f, 320.0f, &n100);
    CHECK(a > 0.57f && a < 0.62f, "1 Hz: part-way after 20 s of correction");
    CHECK_NEAR(a, b, 0.004, "100 Hz matches 1 Hz");
    CHECK_NEAR(rest_from_error(0.01f, 600.0f, &n100), 0.55f, 0.001, "100 Hz converges");

    /* Rest detection takes about tau * ln(2.0 / 0.1) = 58 s at both rates. */
    CHECK_NEAR(rest_detect_delay(1.0f), 58.4, 1.5, "1 Hz rest detection delay");
    CHECK_NEAR(rest_detect_delay(0.01f), 58.4, 1.5, "100 Hz rest detection delay");

    /* Filters */
    med3_t m;
    med3_init(&m);
    med3_update(&m, 1.0f);
    med3_update(&m, 1.0f);
    CHECK(med3_update(&m, 50.0f) == 1.0f, "median rejects one spike");
    ema_t f;
    ema_init(&f, 0.5f);
    CHECK(ema_update(&f, 2.0f) == 2.0f, "EMA starts at the first sample");
    CHECK(ema_update(&f, 4.0f) == 3.0f, "EMA step");

    /* Cumulative taps to cell voltages */
    const float taps[4] = {3.7f, 7.5f, 11.1f, 14.9f};
    const float want[4] = {3.7f, 3.8f, 3.6f, 3.8f};
    float cells[4];
    cells_from_taps(taps, cells, 4);
    for (int i = 0; i < 4; i++) {
        CHECK_NEAR(cells[i], want[i], 1e-5, "cell = tap - tap below");
    }

    printf("%d/%d checks passed\n", g_total - g_fail, g_total);
    return g_fail == 0 ? 0 : 1;
}
