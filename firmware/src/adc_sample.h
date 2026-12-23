/* adc_sample.h — 100 Hz acquisition of pack voltage, current, per-cell taps
 * and temperature on the RP2040 ADC.
 *
 * Raw counts are converted to engineering units using the scaling constants
 * in config.h (all [[PLACEHOLDER]]). Per-cell taps are read one at a time
 * through an external analog mux (PIN_CELL_MUX_S0..S2),
 * as is the thermistor.
 */
#ifndef SOC_ADC_SAMPLE_H
#define SOC_ADC_SAMPLE_H

#include <stdint.h>

#include "config.h"

typedef struct {
    float pack_v;                    /* full-pack terminal voltage [V] */
    float pack_i;                    /* pack current [A], >0 = charging */
    float cell_v[PACK_SERIES_CELLS]; /* per-cell terminal voltage [V] */
    float temp_c;                    /* pack temperature [C] */
    uint32_t seq;                    /* incrementing sample counter */
} adc_reading_t;

/* Initialise the ADC, the mux select GPIOs and the round-robin channel set. */
void adc_sample_init(void);

/* Take one full reading. Busy-waits for the mux, about 1 ms in total, so it is
 * safe to call from a timer callback. */
void adc_sample_read(adc_reading_t *out);

/* Low-level helpers, exposed for calibration and bring-up. */
float adc_counts_to_volts(uint16_t counts);
float adc_pack_voltage_from_counts(uint16_t counts);
float adc_pack_current_from_counts(uint16_t counts);
float adc_thermistor_c_from_counts(uint16_t counts);

#endif /* SOC_ADC_SAMPLE_H */
