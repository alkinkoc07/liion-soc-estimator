# Calibration Workflow

Order matters: current sign/scale first, then voltage scale, then capacity,
then the OCV table, then the estimator tuning. Each step assumes the earlier
ones are done.

## 0. Bench setup

* Adjustable DC supply / electronic load with its own metering (this is your
  reference).
* A trusted multimeter or a calibrated shunt for current.
* The pack at a known, rested state.

## 1. Current sense — sign and scale

The estimator is meaningless if current is wrong.

1. Apply a known **discharge** current `I_ref` (e.g. 1.0 A). Read the raw
   ADC counts on `PIN_PACK_I_ADC` (add a debug print, or use `?`).
2. Confirm `adc_pack_current_from_counts()` returns **negative** for
   discharge. If not, swap shunt leads or flip the sign in the scaling.
3. Apply a known **charge** current; confirm a positive reading of the right
   magnitude.
4. Trim `I_SENSE_OFFSET_V` so the reading is ~0 at zero current, then trim
   `I_SENSE_GAIN` / `I_SHUNT_OHM` so the magnitude matches `I_ref` across a
   few points. Aim for < 1 % of full scale error and a stable zero.

## 2. Pack & cell voltage scale

1. With the pack resting, compare `adc_pack_voltage_from_counts()` against a
   multimeter on the pack terminals. Trim `PACK_V_DIVIDER`.
2. For each mux position 0–3, compare `cell_v[c]` against the multimeter on
   that cell. Trim that
   tap's entry in `CELL_TAP_DIVIDERS`, starting from cell 1 (and check the mux select mapping —
   position `c` must select cell `c`).
3. Check `ADC_VREF_V` against the actual RP2040 ADC reference; a 1 % ref
   error is a 1 % error on every reading.

## 3. Capacity

1. Fully charge (CC-CV to spec), rest 1–2 h.
2. Discharge at a moderate constant current to the cut-off, integrating
   current (log it, or trust the estimator's coulomb count with a known
   good current scale).
3. `measured_capacity_Ah = ∫I dt / 3600`. Put it in `PACK_CAPACITY_AH`.
4. Optionally repeat at a couple of rates/temperatures and use a
   representative value for your duty cycle.

## 4. OCV table

Characterise and populate the table as in
[ocv-methodology.md](ocv-methodology.md). Update **both** `ocv.c` and
`ocv_table.py`; run the tests.

## 5. Estimator tuning

With everything above trimmed:

| Parameter | Start | Adjust if… |
|-----------|-------|-----------|
| `CC_EFF_CHARGE` | 0.99 | full-charge SoC consistently reads high → lower it |
| `I_DEADBAND_A` | 0.02 | SoC creeps while the pack sits idle → raise toward the observed noise floor |
| `OCV_REST_CURRENT_A` | 0.10 | corrections never fire → raise; corrections fire under light load → lower |
| `OCV_REST_FILT_TAU_S` | 19.5 s | rest timer still resets on noise → raise (longer filter) |
| `OCV_REST_TIME_S` | 300 | corrections use not-yet-relaxed voltage (jumpy) → raise |
| `OCV_CORRECT_TAU_S` | 19.5 s | corrections too slow across a rest → lower; estimate gets noisy → raise |

## 6. Validate against a reference

1. Run a full charge/discharge (and a mixed partial cycle) while logging the
   UART CSV **and** a reference SoC (from your load's coulomb counter with a
   separately trusted current measurement).
2. Add the reference as a `soc_ref_pct` column and run
   `python/replay_log.py` / `python/compare_soc.py` to get max/RMS error.
3. Keep those captures. They become the real "expected results" that replace
   the simulated ones in the README.
