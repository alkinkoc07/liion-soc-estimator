/* Host build of firmware/src/ocv.c — no Pico SDK required.
 * Mirrors tests/test_ocv_interp.py.
 */
#include <math.h>
#include <stdio.h>

#include "../../firmware/src/ocv.c"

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
    printf("test_ocv_interp (host build of firmware/src/ocv.c)\n");

    const size_t n = ocv_table_size();
    CHECK(n >= 4, "table has points");

    /* strictly increasing both columns */
    for (size_t i = 1; i < n; i++) {
        CHECK(ocv_table_soc(i) > ocv_table_soc(i - 1), "soc column increasing");
        CHECK(ocv_table_ocv(i) > ocv_table_ocv(i - 1), "ocv column increasing");
    }

    /* table points reproduce exactly, both directions */
    for (size_t i = 0; i < n; i++) {
        CHECK_NEAR(ocv_from_soc(ocv_table_soc(i)), ocv_table_ocv(i), 1e-5, "ocv_from_soc at node");
        CHECK_NEAR(soc_from_ocv(ocv_table_ocv(i)), ocv_table_soc(i), 1e-5, "soc_from_ocv at node");
    }

    /* linear midpoint between (0.50,3.800) and (0.60,3.880) */
    CHECK_NEAR(ocv_from_soc(0.55f), (3.800f + 3.880f) / 2.0f, 1e-5, "linear interp soc->ocv");
    CHECK_NEAR(soc_from_ocv((3.800f + 3.880f) / 2.0f), 0.55f, 1e-5, "linear interp ocv->soc");

    /* clamps */
    CHECK_NEAR(ocv_from_soc(-1.0f), ocv_table_ocv(0), 1e-6, "clamp low soc");
    CHECK_NEAR(ocv_from_soc(2.0f), ocv_table_ocv(n - 1), 1e-6, "clamp high soc");
    CHECK_NEAR(soc_from_ocv(0.0f), ocv_table_soc(0), 1e-6, "clamp low ocv");
    CHECK_NEAR(soc_from_ocv(9.9f), ocv_table_soc(n - 1), 1e-6, "clamp high ocv");

    /* round-trip */
    const float pts[] = {0.03f, 0.17f, 0.42f, 0.669f, 0.81f, 0.955f};
    for (int i = 0; i < 6; i++) {
        CHECK_NEAR(soc_from_ocv(ocv_from_soc(pts[i])), pts[i], 1e-4, "round-trip soc->ocv->soc");
    }

    /* monotonic sweep */
    float prev = -1.0f;
    for (float x = 0.0f; x <= 1.0f; x += 0.001f) {
        float v = ocv_from_soc(x);
        CHECK(v >= prev - 1e-6f, "monotonic sweep");
        prev = v;
    }

    /* sensitivity: positive inside, zero outside, matches local slope */
    CHECK(soc_ocv_sensitivity(3.75f) > 0.0f, "sensitivity positive inside");
    CHECK(soc_ocv_sensitivity(ocv_table_ocv(0) - 0.1f) == 0.0f, "sensitivity zero below");
    CHECK(soc_ocv_sensitivity(ocv_table_ocv(n - 1) + 0.1f) == 0.0f, "sensitivity zero above");
    CHECK_NEAR(soc_ocv_sensitivity(3.76f), 0.1f / 0.07f, 1e-4, "sensitivity == local slope");

    printf("%d/%d checks passed\n", g_total - g_fail, g_total);
    return g_fail == 0 ? 0 : 1;
}
