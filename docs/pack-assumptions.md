# 4S Pack Assumptions

All values are **placeholders** in
[`firmware/src/config.h`](../firmware/src/config.h). They describe a generic
small Li-ion pack and a generic analog front-end, not a specific build.

## Topology

| Property | Assumed | Config macro |
|----------|---------|--------------|
| Series cells | 4 | `PACK_SERIES_CELLS` |
| Parallel cells | 1 | `PACK_PARALLEL_CELLS` |
| Chemistry | generic Li-ion NMC/LCO, ~3.0–4.2 V/cell | `CELL_CHEMISTRY_NOTE` |
| Rated usable capacity | 2.5 Ah | `PACK_CAPACITY_AH` |
| Nominal pack voltage | ~14.4 V (3.6 V/cell) | — |
| Full / empty pack voltage | ~16.8 V / ~12.0 V | from the OCV table |

If your chemistry is **LFP**, the OCV curve is far flatter in the mid-SoC
region; raise `min_sensitivity` handling in `soc_estimator.c` and expect OCV
corrections to only engage near the top and bottom of charge.

## Sensing front-end (assumed)

| Quantity | Method | Key constants |
|----------|--------|---------------|
| Full-pack voltage | resistor divider into ADC0 | `PACK_V_DIVIDER = 6.0` (16.8 V → 2.8 V) |
| Pack current | bidirectional shunt + amplifier into ADC1, mid-rail offset | `I_SHUNT_OHM = 2 mΩ`, `I_SENSE_GAIN = 50`, `I_SENSE_OFFSET_V = 1.65` |
| Per-cell voltage | one ADC2 input, 4 taps with a divider each, sequenced through an external 8:1 analog mux; cell = tap − tap below | `CELL_TAP_DIVIDERS`, `PIN_CELL_MUX_S0..S2`, `CELL_MUX_SETTLE_US = 200` |
| Temperature | 10 k NTC + 10 k series into mux input 4, Beta model | `NTC_R25_OHM`, `NTC_BETA_K = 3435`, `NTC_SERIES_OHM` |
| ADC reference | assumed 3.30 V | `ADC_VREF_V` — **measure yours** |

### Why an external mux for per-cell voltages

A standard Pico brings out three ADC inputs, and the RP2040 has no differential front-end. Measuring four
series cell taps (which sit at 3.6 V, 7.2 V, 10.8 V, 14.4 V) needs either a
dedicated BMS analog-front-end IC or a resistor-divider-per-tap feeding an
analog mux. This firmware assumes the latter and reads the four taps
one-at-a-time with a settle delay. A real design should prefer a proper AFE
(e.g. a stacked cell monitor) for accuracy and isolation.

## Current sign convention

`I > 0` = charging (current **into** the pack). `I < 0` = discharging.
Everything downstream (coulomb counting, fault "charging while cold")
depends on this being wired and scaled correctly — verify it first
(see [calibration-workflow.md](calibration-workflow.md)).

## Operating assumptions

* Room-temperature operation (no OCV/capacity temperature compensation).
* Cells begin reasonably balanced; imbalance beyond `CELL_IMBALANCE_V`
  (50 mV) raises a fault and degrades the pack-level OCV correction.
* Rests of at least a few minutes occur often enough for the OCV correction
  to re-anchor the estimate (true for most real usage; a pack in continuous
  deep cycling will drift more between corrections).
