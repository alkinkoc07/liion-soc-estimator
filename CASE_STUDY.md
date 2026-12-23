# Case study: Li-ion pack state-of-charge estimator

## Problem

"How full is the pack?" is harder than it looks. The two standard methods each fail
on their own:

- **Coulomb counting** (integrate current) tracks the rate of change well and works
  under load, but it integrates every error, including a few milliamps of
  current-sense offset or a small capacity mismatch, into unbounded drift.
- **Open-circuit voltage** (look SoC up from a rested voltage curve) is absolute and
  drift-free, but only valid after the pack has relaxed, and very noise-sensitive on
  the flat middle of the curve.

I wanted a transparent, testable estimator for a 4S1P Li-ion pack on a Raspberry Pi
Pico that fuses the two to stay within a 2.5 %SoC design target across
charge/discharge cycling, plus the fault monitoring (cell imbalance, temperature) and
the offline tooling a bench bring-up would need.

## Role

Sole designer and implementer: estimator design, firmware, the Python reference model
and analysis scripts, the host test suite, and documentation. The pack protection
electronics, charger, contactor/FET drive, and enclosure are out of scope; the repo
is upfront that it is not a BMS.

## Approach

**Acquisition.** 100 Hz sampling of pack voltage, pack current, four cell taps and
an NTC thermistor (sequenced through an external analog mux). Pack V/I/T each go
through a median-of-3 spike rejector and a first-order EMA.

**Coulomb counting.** Charge is integrated in double-precision ampere-seconds and normalised by
capacity, clamped to [0, 1]. Coulombic efficiency (under 1) is applied on charge
only; a current deadband stops sensor noise from integrating while the pack sits
idle. The sign convention is fixed and documented: current positive means charging.

**OCV correction.** Coulomb counting is always the primary integrator. OCV is used
only to re-anchor it, and only when it is safe to:

1. `|I|` goes through its own EMA (about a 20 s time constant) so a single noisy
   current sample cannot reset the "resting" timer. An earlier version reset on
   almost every sample and the correction never fired.
2. Rest must persist for a dwell time (default 300 s) so the terminal voltage has
   relaxed toward OCV.
3. A sensitivity gate: from the table slope, `dSoC/dOCV` is computed and the
   correction is skipped where the curve is too flat to trust (the LFP mid-plateau
   case).
4. When all three hold, the estimate is pulled toward the table SoC with a
   time constant of about 20 s and the coulomb counter is snapped to match, a slow
   noise-averaging pull over a multi-minute rest rather than a jump.

**Startup.** If the pack is resting at power-on, SoC is seeded from OCV directly.

**Faults.** Stateless threshold checks (per-cell OV/UV, imbalance, over-temp,
charge-while-cold) plus a physically-insane-reading check that takes priority and
suppresses the OV/UV/imbalance it would otherwise produce. A 0.2 V "cell" is an open
mux input, not a discharged cell. A latching monitor accumulates faults; clearing
only succeeds if the current inputs are clean.

**Reference model.** `python/` holds ports of the coulomb counter, OCV table,
estimator, and fault logic. One `pytest` assertion set drives both the ports and the
recompiled C.

## Architecture

```
100 Hz timer -> adc_sample.c -> filter.c (med3 + EMA) -+-> coulomb_count.c --+
                                                       |                     +-> soc_estimator.c -> SoC
                                                       |   ocv.c (LUT) ------+   (rest gate + blend)
                                                       +-> faults.c -> latching monitor -> flags
main loop -> telemetry.c  (CSV out @ 10 Hz, line commands in)
```

The pure-C, SDK-free modules (`coulomb_count`, `ocv`, `soc_estimator`, `filter`,
`faults`) are compiled both into the firmware and into the host tests. Detail:
[`docs/estimator-design.md`](docs/estimator-design.md).

## Validation

No bench data yet, so validation is layered, and each layer states its limits:

1. **Host unit tests.** Coulomb math (Ah to As, sign convention, 0/1 clamping,
   coulombic efficiency on charge only, deadband, non-positive `dt`); OCV
   interpolation (monotonicity, exact node reproduction, linearity, end clamps,
   soc->ocv->soc round-trip, slope-matched sensitivity); sensor-range suppression of
   derived faults; every fault path and the latching/clear semantics. Run once on
   the Python ports and once compiled against the C.
2. **End-to-end replay.** `tests/test_estimator_replay.py` runs the three synthetic
   logs through the estimator with an injected -2% capacity error and +20 mA sense
   offset and asserts post-settle error under 2.5 %SoC.
3. **Analysis plots.** `python/replay_log.py` shows the estimate tracking the
   synthetic ground truth, the drift during long uninterrupted CC segments, and the
   snap-back at each rest correction.
4. **CI.** All of the above plus `ruff`, `clang-format`, and a firmware build against
   a pinned Pico SDK with the `.uf2` uploaded as an artifact.

Still required on hardware: current sign/scale and per-cell mux mapping verification;
a measured capacity; a characterised OCV curve for the actual cells (the built-in
table is generic); cell-voltage relaxation behaviour (the synthetic model relaxes
instantly, which flatters the OCV step); fault thresholds checked against real
transients; and temperature effects on OCV and capacity.

## Key decisions

| Decision | Why | Trade-off |
|----------|-----|-----------|
| Coulomb-primary, OCV only to re-anchor | coulomb counting is the only thing that works under load; OCV is the only thing that is absolute | drifts between rests; a continuously-cycled pack gets fewer corrections |
| Filtered-current rest gate | raw `|I|` plus noise reset the rest timer constantly and the correction never engaged | about 20 s lag detecting the start/end of a rest, negligible against the 300 s dwell |
| Sensitivity gate on `dSoC/dOCV` | stops millivolt voltage noise becoming percent SoC error on a flat curve | rarely triggers for a steep NMC curve; it is there for LFP |
| Slow blend, not a jump | averages voltage noise across the rest; no visible step | a very short rest barely corrects |
| Insane reading beats OV/UV/imbalance | an open or failed sensor should not look like a dead or overcharged cell | a genuinely extreme reading is reported as a sensor fault first |
| Complementary-filter blend, not a Kalman/ECM | transparent, few parameters, unit-testable line for line | leaves accuracy on the table versus a tuned observer |
| Ship a generic OCV table, clearly labelled | the repo is runnable and testable as-is | must be replaced per chemistry before real use |
| Firmware-mirrored Python plus shared tests | "validated in simulation" is credible; divergence fails both sides | two files to keep in step (enforced by the tests) |

## Lessons learned

- The rest detector decided everything. The estimator logic was fine; it just never
  ran because current-sense noise kept resetting the resting timer. Filtering `|I|`
  for that gate, a two-line change, took worst-case simulated error from about 9
  %SoC to about 2%.
- Error accounting changes the headline number. With a pessimistic 3% capacity error
  and 30 mA offset, a single uninterrupted CC-CV charge peaked over target before
  the end-of-charge rest. Moving to post-calibration-realistic values (2% and
  20 mA) brought it inside 2.5%, and the README now states which assumptions produce
  which number rather than quoting one figure.
- The logs run at 1 Hz and the firmware at 100 Hz, and two bugs hid in that gap. Filter
  settings given per sample ran 100 times too fast, and a float charge total was too
  coarse to register a small current each 10 ms. Settings are now time constants, and
  the C tests run the estimator at both rates.
- A synthetic log that relaxes to OCV instantly is too kind. The plots look good
  partly because the model has no diffusion dynamics; the docs call this out as the
  main way simulation flatters the OCV step.
- Sensor sanity is a real fault class. Half the value of the fault module is
  refusing to read an open mux input as a 0.2 V cell. Encoding that precedence, and
  testing it, mattered more than tightening the OV/UV numbers.

## Next step

A bench bring-up: verified current sign/scale and mux mapping, a measured capacity, a
characterised per-cell OCV curve in both `ocv.c` and `ocv_table.py`, real
charge/discharge captures with a trusted reference SoC committed under `data/`, and
every design target in the docs replaced by a measured value next to its capture.
The steps are in the README under "Taking this to hardware".
