# Estimator Design

## Goal

Estimate pack state-of-charge (SoC) for a 4S1P Li-ion pack within a
**2.5 %SoC** design target over charge/discharge cycling, using only pack
voltage, pack current, per-cell voltages, and temperature sampled on the
RP2040 ADC at 100 Hz.

## Why a hybrid (coulomb counting + OCV)

| Method | Strength | Weakness |
|--------|----------|----------|
| Coulomb counting | accurate *rate of change*; works under load | integrates current-sense **offset** and capacity error → unbounded drift |
| OCV lookup | absolute, drift-free | only valid **at rest** (relaxed); very sensitive to voltage error where the OCV curve is flat |

The estimator uses coulomb counting as the primary integrator and uses OCV,
only when the pack has been resting, to periodically re-anchor it.

## Signal chain (per 100 Hz sample)

```
ADC ─▶ median-of-3 (spike reject) ─▶ EMA ─▶ pack_v, pack_i, temp
                                          │
                    ┌─────────────────────┼───────────────────────┐
                    ▼                     ▼                       ▼
             coulomb_count.c        soc_estimator.c            faults.c
             dQ = I·η·dt            rest gate + OCV correct    OV/UV/imbalance/
             SoC = Q / Qcap                                    temp/sensor-range
```

## Coulomb counting (`coulomb_count.c`)

* Charge tracked in ampere-seconds, `SoC = charge_as / capacity_as`, clamped
  to `[0, 1]`. The total is a double: at 100 Hz a float would round away small
  currents.
* Sign convention: `I > 0` charging, `I < 0` discharging.
* Coulombic efficiency `η` (< 1) is applied on charge only
  (`CC_EFF_CHARGE`, default 0.99); discharge uses `CC_EFF_DISCHARGE` (1.0).
* A current deadband (`I_DEADBAND_A`, default 20 mA) zeroes sub-threshold
  readings so sensor noise near rest does not integrate.

## OCV correction (`soc_estimator.c`)

1. **Rest detection.** `|I|` is passed through an EMA (`OCV_REST_FILT_TAU_S`,
   ≈20 s time constant) so a single noisy current sample cannot reset
   the rest timer. The pack is "resting" when the *filtered* `|I|` is below
   `OCV_REST_CURRENT_A` (default 100 mA) and the raw `|I|` is below twice
   that.
2. **Dwell.** Rest must persist for `OCV_REST_TIME_S` (default 300 s) so the
   cell voltage has substantially relaxed toward OCV.
3. **Sensitivity gate.** From the table slope, compute `dSoC/dOCV`. If it
   exceeds `min_sensitivity` (default 12 /V — i.e. the curve is too flat to
   trust here, as in the mid-SoC plateau of LFP), skip the correction.
4. **Blend.** `soc ← soc + gain·(soc_ocv − soc)` where `gain` is set by the
   time constant `OCV_CORRECT_TAU_S` (default 19.5 s) while the conditions hold, and the
   coulomb-counter state is snapped to the new `soc`. Over a multi-minute
   rest this is a slow, noise-averaging pull, not a jump.

## Startup

`soc_est_bootstrap_from_ocv()` seeds SoC directly from the OCV table on the
first sample if the pack is at rest (models a BMS powered on after the pack
has been sitting). Otherwise the estimator starts from `SOC_INIT_FRAC`
(0.50) and relies on the first rest to converge.

## What this design does **not** do

* No Kalman/observer filter, no RC equivalent-circuit model — the OCV
  correction is a complementary-filter-style blend, chosen for transparency
  and testability over ultimate accuracy.
* Pack-level OCV uses `v_pack / series_cells`; it assumes the cells are
  reasonably balanced. Large imbalance degrades the OCV correction (and
  raises `FAULT_IMBALANCE`).
* No temperature compensation of the OCV curve or of capacity. Add a
  temperature axis to `ocv.c` and a `capacity(T)` term for wide-temperature
  use.
* No hysteresis modelling (charge vs discharge OCV differ slightly for some
  chemistries).

## Simulated performance

`python/replay_log.py` replays the synthetic `data/` logs through this
estimator with a deliberately imperfect capacity (−2 %) and an injected
+20 mA current-sense offset. Post-settle `|error|` stays within the 2.5 %SoC
band on all three logs (mixed cycle: ~0.4 % max; single uninterrupted CC
segments drift toward ~2 % before the next rest correction). **These are
simulated results on synthetic data, not bench measurements.**
