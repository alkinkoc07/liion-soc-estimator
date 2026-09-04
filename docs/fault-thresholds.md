# Fault Thresholds

Defined in [`firmware/src/config.h`](../firmware/src/config.h), evaluated in
`firmware/src/faults.c`. All are **placeholders** — set them from your cell
datasheet and pack design.

> **Monitoring only.** These checks raise flags in telemetry and latch in
> `fault_monitor_t`. They do **not** open a contactor or disable a FET. A
> real BMS needs hardware protection (independent OV/UV/OC comparators, a
> fuse, a contactor or protection FETs) that does not depend on this MCU or
> its firmware.

## Checks

| Flag | Condition | Default | Notes |
|------|-----------|---------|-------|
| `FAULT_CELL_OV` | any cell `> CELL_OV_V` | 4.25 V | set below your absolute max; trips before the charger's own limit |
| `FAULT_CELL_UV` | any cell `< CELL_UV_V` | 2.80 V | set above the datasheet floor to leave recovery margin |
| `FAULT_IMBALANCE` | `max(cell_v) − min(cell_v) > CELL_IMBALANCE_V` | 50 mV | only evaluated when no `SENSOR_RANGE` fault is active |
| `FAULT_OVER_TEMP` | `pack_temp_c > PACK_OVER_TEMP_C` | 60 °C | charge and discharge |
| `FAULT_UNDER_TEMP_CHARGE` | `pack_temp_c < PACK_UNDER_TEMP_CHARGE_C` **and** `I > 0` | 0 °C | charging below freezing plates lithium |
| `FAULT_SENSOR_RANGE` | a reading outside a physically sane window | see below | takes priority; suppresses OV/UV/imbalance derived from that reading |

## Sanity windows (`FAULT_SENSOR_RANGE`)

| Reading | Sane range | Config |
|---------|-----------|--------|
| cell voltage | 1.00 – 5.00 V | `CELL_V_SANE_MIN` / `CELL_V_SANE_MAX` |
| pack temperature | −40 – 125 °C | `TEMP_SANE_MIN_C` / `TEMP_SANE_MAX_C` |
| pack current magnitude | ≤ 60 A | `PACK_I_SANE_MAX_A` |

A reading outside its window is treated as a **sensor / wiring fault**, not
as a real over/under condition — e.g. a 0.2 V "cell" is an open mux input,
not a cell at 0.2 V, so it raises `FAULT_SENSOR_RANGE` and is not counted as
undervoltage. When any sensor-range fault is active, the imbalance check is
skipped (its inputs are untrusted).

## Latching and clearing

* `faults_monitor_update()` OR-accumulates new faults into `latched`.
* `faults_monitor_clear()` (and the firmware `C` command) only clears if the
  **current** inputs evaluate clean; a still-present fault re-latches on the
  next tick.
* There is no auto-clear and no per-fault timing/hysteresis — add debounce
  (N consecutive trips) if your sensing is noisy.

## Tuning notes

* Add margin between a monitoring threshold and the corresponding hardware
  protection trip so this layer flags the condition *before* the hardware
  acts.
* If cell taps are noisy, `CELL_IMBALANCE_V` at 50 mV will chatter — filter
  the per-cell reads (they currently bypass the EMA that pack V/I use) or
  add debounce.
* `PACK_OVER_TEMP_C` should reflect the sensor's placement (surface vs core
  temperature differ under load).
