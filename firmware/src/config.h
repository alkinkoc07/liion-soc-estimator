/* =====================================================================
 *  liion-soc-estimator — build & hardware configuration
 *
 *  Every value marked  [[PLACEHOLDER]]  MUST be verified against your
 *  physical pack, sensing front-end, and cell chemistry before you trust
 *  a reading. Defaults describe a generic 4S1P Li-ion pack and a generic
 *  resistor-divider + shunt-amplifier front-end.
 *
 *  Nothing in this file has been validated on hardware by the author.
 * ===================================================================== */
#ifndef SOC_CONFIG_H
#define SOC_CONFIG_H

/* ---------------- Pack topology ---------------- */
#define PACK_SERIES_CELLS   4
#define PACK_PARALLEL_CELLS 1
#define PACK_CAPACITY_AH    2.5f /* [[PLACEHOLDER]] rated usable capacity, 1P */
#define CELL_CHEMISTRY_NOTE "generic Li-ion NMC/LCO, ~3.0-4.2 V"

/* ---------------- Sampling ---------------- */
#define SAMPLE_RATE_HZ      100u
#define ADC_RESOLUTION_BITS 12u
#define ADC_VREF_V          3.30f /* [[PLACEHOLDER]] measure the actual RP2040 ADC ref */
#define ADC_FULL_SCALE      ((1u << ADC_RESOLUTION_BITS) - 1u)

/* ---------------- Pin map  [[PLACEHOLDER]] ---------------- */
/* RP2040 ADC channels: GPIO26=ADC0, 27=ADC1, 28=ADC2, 29=ADC3 (VSYS/3 on Pico). */
#define PIN_PACK_V_ADC  26 /* ADC0: divided full-pack voltage */
#define PIN_PACK_I_ADC  27 /* ADC1: current-sense amplifier output */
#define PIN_CELL_V_ADC  28 /* ADC2: one cell tap, selected by the mux below */
#define PIN_THERM_ADC   29 /* ADC3: NTC thermistor divider */
#define PIN_CELL_MUX_S0 10 /* per-cell tap mux select bit 0 */
#define PIN_CELL_MUX_S1 11 /* per-cell tap mux select bit 1 */
#define PIN_LOAD_ENABLE 12 /* optional: drives a load/charge contactor (active-high) */

/* Per-cell voltage sensing needs an external analog mux or a dedicated BMS
 * AFE. This firmware assumes four settle-then-sample reads through the mux. */
#define CELL_MUX_SETTLE_US 200u

/* ---------------- Front-end scaling  [[PLACEHOLDER]] ---------------- */
/* Full-pack divider: V_pack = V_adc * PACK_V_DIVIDER. 16.8 V / 6.0 = 2.8 V. */
#define PACK_V_DIVIDER 6.00f
/* Per-cell divider on the mux output. */
#define CELL_V_DIVIDER 2.00f

/* Current sense: bidirectional shunt + amplifier with a mid-rail offset.
 * I_pack = (V_adc - I_SENSE_OFFSET_V) / (I_SENSE_GAIN * I_SHUNT_OHM).
 * Sign convention: I > 0 = charging (into pack), I < 0 = discharging. */
#define I_SHUNT_OHM      0.002f
#define I_SENSE_GAIN     50.0f
#define I_SENSE_OFFSET_V 1.650f
#define I_DEADBAND_A     0.020f /* ignore |I| below this in coulomb counting */

/* NTC thermistor (Beta model): 10k @ 25 C, 10k series to 3V3. */
#define NTC_R25_OHM    10000.0f
#define NTC_BETA_K     3435.0f
#define NTC_SERIES_OHM 10000.0f
#define NTC_T0_K       298.15f

/* ---------------- Estimator ---------------- */
#define SOC_INIT_FRAC       0.50f /* startup guess if no better info */
#define CC_EFF_CHARGE       0.99f /* [[PLACEHOLDER]] coulombic efficiency, charge */
#define CC_EFF_DISCHARGE    1.00f
#define OCV_REST_CURRENT_A  0.10f  /* filtered |I| below this counts as "resting" */
#define OCV_REST_TIME_S     300.0f /* rest this long before OCV is trusted */
#define OCV_REST_FILT_ALPHA 0.05f  /* EMA on |I| for the rest gate (rejects sense noise) */
#define OCV_CORRECT_GAIN    0.05f  /* blend fraction toward OCV-SoC per correction */

/* Design target — documentation only, NOT measured by the author. */
#define DESIGN_SOC_ERROR_PCT 2.5f

/* ---------------- Fault thresholds  [[PLACEHOLDER]] ---------------- */
#define CELL_OV_V                4.25f
#define CELL_UV_V                2.80f
#define CELL_IMBALANCE_V         0.050f
#define PACK_OVER_TEMP_C         60.0f
#define PACK_UNDER_TEMP_CHARGE_C 0.0f
#define CELL_V_SANE_MIN          1.00f /* outside [min,max] => sensor fault */
#define CELL_V_SANE_MAX          5.00f
#define TEMP_SANE_MIN_C          (-40.0f)
#define TEMP_SANE_MAX_C          125.0f
#define PACK_I_SANE_MAX_A        60.0f

/* ---------------- UART telemetry ---------------- */
#define UART_INSTANCE 0
#define PIN_UART_TX   0
#define PIN_UART_RX   1
#define UART_BAUD     115200u
#define TELEM_RATE_HZ 10u /* log every (SAMPLE_RATE_HZ / TELEM_RATE_HZ)-th sample */

#endif /* SOC_CONFIG_H */
