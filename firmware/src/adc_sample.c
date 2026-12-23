#include "adc_sample.h"

#include <math.h>

#include "cells.h"

#include "hardware/adc.h"
#include "hardware/gpio.h"
#include "pico/stdlib.h"

/* Map an ADC GPIO (26..29) to its ADC input channel (0..3). */
static uint adc_input_for_gpio(uint gpio) {
    return gpio - 26u;
}

float adc_counts_to_volts(uint16_t counts) {
    return ((float) counts / (float) ADC_FULL_SCALE) * ADC_VREF_V;
}

float adc_pack_voltage_from_counts(uint16_t counts) {
    return adc_counts_to_volts(counts) * PACK_V_DIVIDER;
}

float adc_pack_current_from_counts(uint16_t counts) {
    const float v = adc_counts_to_volts(counts);
    return (v - I_SENSE_OFFSET_V) / (I_SENSE_GAIN * I_SHUNT_OHM);
}

static const float k_tap_divider[PACK_SERIES_CELLS] = CELL_TAP_DIVIDERS;

float adc_thermistor_c_from_counts(uint16_t counts) {
    /* Divider: 3V3 -- NTC_SERIES_OHM -- node(ADC) -- NTC -- GND.
     * v_node = VREF * Rntc / (Rseries + Rntc)  =>  Rntc = Rseries * v / (VREF - v) */
    const float v = adc_counts_to_volts(counts);
    if (v <= 0.0f || v >= ADC_VREF_V) {
        return NAN; /* open / shorted sensor */
    }
    const float r_ntc = NTC_SERIES_OHM * v / (ADC_VREF_V - v);
    /* Beta equation: 1/T = 1/T0 + (1/Beta) ln(R/R25) */
    const float inv_t = 1.0f / NTC_T0_K + (1.0f / NTC_BETA_K) * logf(r_ntc / NTC_R25_OHM);
    return (1.0f / inv_t) - 273.15f;
}

static void mux_select(uint channel /* 0..7 */) {
    gpio_put(PIN_CELL_MUX_S0, (channel & 0x1u) != 0u);
    gpio_put(PIN_CELL_MUX_S1, (channel & 0x2u) != 0u);
    gpio_put(PIN_CELL_MUX_S2, (channel & 0x4u) != 0u);
    /* Runs inside a timer callback, where sleep_us() is not allowed. */
    busy_wait_us_32(CELL_MUX_SETTLE_US);
}

static uint16_t read_channel(uint gpio) {
    adc_select_input(adc_input_for_gpio(gpio));
    return adc_read();
}

void adc_sample_init(void) {
    adc_init();
    adc_gpio_init(PIN_PACK_V_ADC);
    adc_gpio_init(PIN_PACK_I_ADC);
    adc_gpio_init(PIN_CELL_V_ADC);

    gpio_init(PIN_CELL_MUX_S0);
    gpio_init(PIN_CELL_MUX_S1);
    gpio_init(PIN_CELL_MUX_S2);
    gpio_set_dir(PIN_CELL_MUX_S0, GPIO_OUT);
    gpio_set_dir(PIN_CELL_MUX_S1, GPIO_OUT);
    gpio_set_dir(PIN_CELL_MUX_S2, GPIO_OUT);
    mux_select(0);
}

void adc_sample_read(adc_reading_t *out) {
    static uint32_t seq;

    out->pack_v = adc_pack_voltage_from_counts(read_channel(PIN_PACK_V_ADC));
    out->pack_i = adc_pack_current_from_counts(read_channel(PIN_PACK_I_ADC));

    float tap_v[PACK_SERIES_CELLS];
    for (uint c = 0; c < (uint) PACK_SERIES_CELLS; c++) {
        mux_select(c);
        tap_v[c] = adc_counts_to_volts(read_channel(PIN_CELL_V_ADC)) * k_tap_divider[c];
    }
    cells_from_taps(tap_v, out->cell_v, PACK_SERIES_CELLS);

    mux_select(MUX_CH_THERM);
    out->temp_c = adc_thermistor_c_from_counts(read_channel(PIN_CELL_V_ADC));
    out->seq = seq++;
}
