/* main.c — Li-ion 4S1P State-of-Charge estimator entry point.
 *
 * Scheduling
 *   core 0 : 100 Hz repeating timer -> sample_tick()   (ADC -> filter -> estimate -> faults)
 *   core 0 : main loop              -> UART command parse + telemetry TX
 *
 * Host command set (newline-terminated, 8N1 @ UART_BAUD):
 *   ?         print a one-line status report
 *   O         force an OCV bootstrap now (only if the pack is resting)
 *   Z<pct>    seed SoC to <pct> percent
 *   C         clear latched faults (only if no fault is currently present)
 *
 * SAFETY: this is monitoring only, not a battery protection system. Read
 * docs/safety.md. Nothing here has been validated on hardware by the author.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pico/stdlib.h"

#include "adc_sample.h"
#include "config.h"
#include "faults.h"
#include "filter.h"
#include "ocv.h"
#include "soc_estimator.h"
#include "telemetry.h"

#define DT_S           (1.0f / (float) SAMPLE_RATE_HZ)
#define TELEM_DECIMATE (SAMPLE_RATE_HZ / TELEM_RATE_HZ)

static repeating_timer_t s_timer;

static soc_estimator_t s_est;
static fault_monitor_t s_faults;
static const fault_cfg_t s_fcfg = {
    .cell_ov_v = CELL_OV_V,
    .cell_uv_v = CELL_UV_V,
    .imbalance_v = CELL_IMBALANCE_V,
    .over_temp_c = PACK_OVER_TEMP_C,
    .under_temp_charge_c = PACK_UNDER_TEMP_CHARGE_C,
    .cell_v_sane_min = CELL_V_SANE_MIN,
    .cell_v_sane_max = CELL_V_SANE_MAX,
    .temp_sane_min_c = TEMP_SANE_MIN_C,
    .temp_sane_max_c = TEMP_SANE_MAX_C,
    .current_sane_max_a = PACK_I_SANE_MAX_A,
};

static ema_t s_v_ema, s_i_ema, s_t_ema;
static med3_t s_v_med, s_i_med;

/* published for the foreground loop */
static volatile telem_row_t s_row;
static volatile bool s_row_pending;
static volatile uint16_t s_last_flags;
static volatile float s_last_soc_pct;

static uint32_t s_tick;
static bool s_bootstrapped;

static bool sample_tick(repeating_timer_t *t) {
    (void) t;

    adc_reading_t r;
    adc_sample_read(&r);

    const float v = ema_update(&s_v_ema, med3_update(&s_v_med, r.pack_v));
    const float i = ema_update(&s_i_ema, med3_update(&s_i_med, r.pack_i));
    const float temp = ema_update(&s_t_ema, r.temp_c);

    /* One-shot OCV bootstrap once filters have settled and the pack is at rest. */
    if (!s_bootstrapped && s_tick > (SAMPLE_RATE_HZ / 2u)) {
        if (soc_est_bootstrap_from_ocv(&s_est, v, i)) {
            s_bootstrapped = true;
        }
    }

    const float soc = soc_est_update(&s_est, v, i, DT_S);

    fault_inputs_t fin = {0};
    fin.n_cells = PACK_SERIES_CELLS;
    for (int c = 0; c < PACK_SERIES_CELLS; c++) {
        fin.cell_v[c] = r.cell_v[c];
    }
    fin.pack_temp_c = temp;
    fin.pack_current_a = i;
    const uint16_t flags = faults_monitor_update(&s_faults, &fin, &s_fcfg);

    s_last_flags = flags;
    s_last_soc_pct = soc * 100.0f;

    if ((s_tick++ % TELEM_DECIMATE) == 0) {
        telem_row_t row = {0};
        row.t_s = (float) to_ms_since_boot(get_absolute_time()) / 1000.0f;
        row.pack_v = v;
        row.pack_i = i;
        for (int c = 0; c < PACK_SERIES_CELLS; c++) {
            row.cell_v[c] = r.cell_v[c];
        }
        row.temp_c = temp;
        row.soc_est_pct = soc * 100.0f;
        row.flags = flags;
        s_row = row;
        s_row_pending = true;
    }
    return true;
}

static void handle_command(const char *cmd) {
    switch (cmd[0]) {
    case '?': {
        printf("# soc=%.1f%% flags=0x%02X corrections=%d rested=%.0fs\r\n", (double) s_last_soc_pct,
               (unsigned) s_last_flags, s_est.corrections, (double) s_est.rested_for_s);
        break;
    }
    case 'O':
    case 'o':
        /* best-effort: only seeds if resting */
        s_bootstrapped = false;
        break;
    case 'Z':
    case 'z': {
        float pct = strtof(cmd + 1, NULL);
        if (pct >= 0.0f && pct <= 100.0f) {
            soc_est_seed(&s_est, pct / 100.0f);
        }
        break;
    }
    case 'C':
    case 'c':
        /* The tick re-latches immediately if a fault is still present, so it
         * is safe to just reset here; a live fault reappears on the next tick. */
        faults_monitor_init(&s_faults);
        break;
    default:
        break;
    }
}

int main(void) {
    stdio_init_all(); /* USB CDC for '?'; telemetry uses the hardware UART */

    adc_sample_init();
    telemetry_init();

    ema_init(&s_v_ema, 0.30f);
    ema_init(&s_i_ema, 0.30f);
    ema_init(&s_t_ema, 0.05f);
    med3_init(&s_v_med);
    med3_init(&s_i_med);

    soc_est_init(&s_est, PACK_CAPACITY_AH, PACK_SERIES_CELLS, SOC_INIT_FRAC);
    soc_est_set_efficiency(&s_est, CC_EFF_CHARGE, CC_EFF_DISCHARGE);
    soc_est_set_deadband(&s_est, I_DEADBAND_A);
    soc_est_set_rest(&s_est, OCV_REST_CURRENT_A, OCV_REST_TIME_S);
    soc_est_set_rest_filter(&s_est, OCV_REST_FILT_TAU_S);
    soc_est_set_correct_tau(&s_est, OCV_CORRECT_TAU_S);

    faults_monitor_init(&s_faults);

    add_repeating_timer_us(-(int64_t) (1000000 / SAMPLE_RATE_HZ), sample_tick, NULL, &s_timer);

    char cmd[40];
    while (true) {
        if (telemetry_poll_command(cmd, sizeof(cmd)) > 0) {
            handle_command(cmd);
        }
        if (s_row_pending) {
            telem_row_t row = s_row;
            s_row_pending = false;
            telemetry_write(&row);
        }
        telemetry_pump();
        tight_loop_contents();
    }
}
