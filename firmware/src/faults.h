/* faults.h — pack fault detection (pure C, host-testable).
 *
 * Stateless checks plus a latching monitor. Thresholds come from config.h
 * but are passed in explicitly so the logic is testable off-target.
 *
 * This is monitoring only. It is NOT a protection system — a real BMS needs
 * hardware cutoff (contactor / FET driver / fuse) independent of this MCU.
 */
#ifndef SOC_FAULTS_H
#define SOC_FAULTS_H

#include <stdbool.h>
#include <stdint.h>

#define SOC_MAX_CELLS 8

typedef enum {
    FAULT_NONE = 0u,
    FAULT_CELL_OV = 1u << 0,           /* a cell above over-voltage */
    FAULT_CELL_UV = 1u << 1,           /* a cell below under-voltage */
    FAULT_IMBALANCE = 1u << 2,         /* max-min cell voltage over limit */
    FAULT_OVER_TEMP = 1u << 3,         /* pack temperature over limit */
    FAULT_UNDER_TEMP_CHARGE = 1u << 4, /* charging while too cold */
    FAULT_SENSOR_RANGE = 1u << 5,      /* a reading outside physically sane bounds */
} fault_bit_t;

typedef struct {
    float cell_v[SOC_MAX_CELLS];
    int n_cells;
    float pack_temp_c;
    float pack_current_a; /* >0 charging */
} fault_inputs_t;

typedef struct {
    float cell_ov_v;
    float cell_uv_v;
    float imbalance_v;
    float over_temp_c;
    float under_temp_charge_c;
    float cell_v_sane_min;
    float cell_v_sane_max;
    float temp_sane_min_c;
    float temp_sane_max_c;
    float current_sane_max_a;
} fault_cfg_t;

/* Max - min cell voltage across n_cells (0 if n_cells < 2). */
float faults_imbalance_v(const fault_inputs_t *in);

/* Instantaneous fault bitfield (no latching). */
uint16_t faults_evaluate(const fault_inputs_t *in, const fault_cfg_t *cfg);

/* Latching monitor. */
typedef struct {
    uint16_t latched;
} fault_monitor_t;

void faults_monitor_init(fault_monitor_t *m);
uint16_t faults_monitor_update(fault_monitor_t *m, const fault_inputs_t *in,
                               const fault_cfg_t *cfg);
/* Clears latched faults; returns false (and clears nothing) if a fault is
 * still present in the current inputs. */
bool faults_monitor_clear(fault_monitor_t *m, const fault_inputs_t *in, const fault_cfg_t *cfg);

#endif /* SOC_FAULTS_H */
