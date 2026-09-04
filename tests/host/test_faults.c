/* Host build of firmware/src/faults.c — no Pico SDK required.
 * Mirrors tests/test_faults.py and tests/test_sensor_bounds.py.
 */
#include <math.h>
#include <stdio.h>

#include "../../firmware/src/faults.c"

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

static fault_cfg_t cfg(void) {
    fault_cfg_t c = {
        .cell_ov_v = 4.25f,
        .cell_uv_v = 2.80f,
        .imbalance_v = 0.050f,
        .over_temp_c = 60.0f,
        .under_temp_charge_c = 0.0f,
        .cell_v_sane_min = 1.00f,
        .cell_v_sane_max = 5.00f,
        .temp_sane_min_c = -40.0f,
        .temp_sane_max_c = 125.0f,
        .current_sane_max_a = 60.0f,
    };
    return c;
}

static fault_inputs_t in4(float a, float b, float c, float d, float temp, float cur) {
    fault_inputs_t x = {0};
    x.cell_v[0] = a;
    x.cell_v[1] = b;
    x.cell_v[2] = c;
    x.cell_v[3] = d;
    x.n_cells = 4;
    x.pack_temp_c = temp;
    x.pack_current_a = cur;
    return x;
}

int main(void) {
    printf("test_faults (host build of firmware/src/faults.c)\n");
    const fault_cfg_t c = cfg();

    fault_inputs_t nom = in4(3.70f, 3.70f, 3.71f, 3.69f, 25.0f, 0.0f);
    CHECK(faults_evaluate(&nom, &c) == FAULT_NONE, "nominal pack clean");

    CHECK((int) (faults_imbalance_v(&nom) * 1000.0f + 0.5f) == 20, "imbalance = max-min (20 mV)");

    fault_inputs_t ov = in4(3.70f, 4.30f, 3.70f, 3.70f, 25.0f, 0.0f);
    CHECK((faults_evaluate(&ov, &c) & FAULT_CELL_OV) && !(faults_evaluate(&ov, &c) & FAULT_CELL_UV),
          "cell OV");

    fault_inputs_t uv = in4(3.70f, 2.50f, 3.70f, 3.70f, 25.0f, 0.0f);
    CHECK(faults_evaluate(&uv, &c) & FAULT_CELL_UV, "cell UV");

    fault_inputs_t sr_lo = in4(3.70f, 0.20f, 3.70f, 3.70f, 25.0f, 0.0f);
    CHECK((faults_evaluate(&sr_lo, &c) & FAULT_SENSOR_RANGE) &&
              !(faults_evaluate(&sr_lo, &c) & FAULT_CELL_UV),
          "insane low reading -> sensor range, not UV");

    fault_inputs_t sr_hi = in4(3.70f, 3.70f, 9.90f, 3.70f, 25.0f, 0.0f);
    CHECK((faults_evaluate(&sr_hi, &c) & FAULT_SENSOR_RANGE) &&
              !(faults_evaluate(&sr_hi, &c) & FAULT_CELL_OV),
          "insane high reading -> sensor range, not OV");

    fault_inputs_t hot = in4(3.7f, 3.7f, 3.7f, 3.7f, 61.0f, 0.0f);
    CHECK(faults_evaluate(&hot, &c) & FAULT_OVER_TEMP, "over temp");
    fault_inputs_t warm = in4(3.7f, 3.7f, 3.7f, 3.7f, 59.0f, 0.0f);
    CHECK(!(faults_evaluate(&warm, &c) & FAULT_OVER_TEMP), "not over temp at 59 C");

    fault_inputs_t cold_chg = in4(3.7f, 3.7f, 3.7f, 3.7f, -5.0f, +1.0f);
    fault_inputs_t cold_dis = in4(3.7f, 3.7f, 3.7f, 3.7f, -5.0f, -1.0f);
    CHECK(faults_evaluate(&cold_chg, &c) & FAULT_UNDER_TEMP_CHARGE, "cold + charging -> fault");
    CHECK(!(faults_evaluate(&cold_dis, &c) & FAULT_UNDER_TEMP_CHARGE),
          "cold + discharging -> no fault");

    fault_inputs_t imb_under = in4(3.70f, 3.70f, 3.70f, 3.70f + 0.049f, 25.0f, 0.0f);
    fault_inputs_t imb_over = in4(3.70f, 3.70f, 3.70f, 3.70f + 0.060f, 25.0f, 0.0f);
    CHECK(!(faults_evaluate(&imb_under, &c) & FAULT_IMBALANCE), "imbalance just under threshold");
    CHECK(faults_evaluate(&imb_over, &c) & FAULT_IMBALANCE, "imbalance just over threshold");

    fault_inputs_t sr_imb = in4(3.70f, 0.10f, 3.70f, 3.70f, 25.0f, 0.0f);
    CHECK(!(faults_evaluate(&sr_imb, &c) & FAULT_IMBALANCE),
          "sensor-range read suppresses imbalance flag");

    fault_inputs_t oc = in4(3.7f, 3.7f, 3.7f, 3.7f, 25.0f, 250.0f);
    CHECK(faults_evaluate(&oc, &c) & FAULT_SENSOR_RANGE, "current out of sane range");

    /* latching monitor */
    fault_monitor_t m;
    faults_monitor_init(&m);
    CHECK(faults_monitor_update(&m, &nom, &c) == FAULT_NONE, "monitor clean");
    faults_monitor_update(&m, &ov, &c);
    CHECK(m.latched & FAULT_CELL_OV, "monitor latched OV");
    CHECK(faults_monitor_update(&m, &nom, &c) & FAULT_CELL_OV,
          "still latched after condition gone");
    CHECK(faults_monitor_clear(&m, &ov, &c) == false, "clear refused while fault present");
    CHECK(faults_monitor_clear(&m, &nom, &c) == true, "clear succeeds when healthy");
    CHECK(m.latched == FAULT_NONE, "latched cleared");

    printf("%d/%d checks passed\n", g_total - g_fail, g_total);
    return g_fail == 0 ? 0 : 1;
}
