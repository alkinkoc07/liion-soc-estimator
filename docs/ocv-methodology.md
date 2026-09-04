# OCV–SoC Lookup Table Methodology

## What the table is

`firmware/src/ocv.c` (and its Python mirror `python/ocv_table.py`) hold a
**generic, illustrative** per-cell open-circuit-voltage vs state-of-charge
rest curve:

| SoC % | 0 | 5 | 10 | 20 | 30 | 40 | 50 | 60 | 70 | 80 | 90 | 100 |
|-------|---|---|----|----|----|----|----|----|----|----|----|-----|
| OCV V |3.00|3.35|3.50|3.60|3.67|3.73|3.80|3.88|3.96|4.05|4.13|4.20|

It is strictly increasing in both columns, interpolated piecewise-linearly
in both directions, and clamped outside the range. **It is not from a
specific cell datasheet.** Replace it with a curve characterised from your
own cells.

## How to characterise your own curve

Two practical methods, in increasing order of effort/accuracy:

### 1. Low-rate (pseudo-OCV) sweep — quick

1. Fully charge the cell (CC-CV to spec), rest 2 h.
2. Discharge at **C/20 or slower** to the discharge cut-off.
3. Log cell voltage and the coulomb count throughout.
4. SoC at each point = `1 − (charge_removed / measured_capacity)`.
5. The V–SoC curve at C/20 approximates OCV (IR drop ≈ `I·R` is small and
   roughly constant). Optionally repeat on charge and average the two to
   cancel most of the IR term and hysteresis.

### 2. Rest-point (true OCV) method — accurate

1. From full, discharge a fixed increment (e.g. 5 % of capacity) at a
   moderate rate.
2. **Rest 1–4 h** (longer near the ends of charge).
3. Record the relaxed terminal voltage — that is the OCV for that SoC.
4. Repeat down to empty. Do the same on charge if you need the hysteresis
   band.

## Turning measurements into the table

* Pick 10–20 SoC points, denser where the curve bends (below ~15 % and above
  ~85 %), sparser on the plateau.
* Ensure **strict monotonicity** in both columns (the code and its tests
  assume it). Average out measurement noise so no segment is flat or
  reversed.
* Put the points into `k_table[]` in `ocv.c` **and** `TABLE` in
  `ocv_table.py`, keeping the two identical. The host test
  `tests/host/test_ocv_interp.c` and `tests/test_ocv_interp.py` will fail if
  they diverge or lose monotonicity.

## The flat-region problem

On the mid-SoC plateau, `dOCV/dSoC` is small, so a few millivolts of voltage
error map to several percent of SoC error. Two mitigations are built in:

1. `soc_ocv_sensitivity()` returns the local `dSoC/dOCV`; the estimator
   **skips** the OCV correction where this exceeds `min_sensitivity`
   (default 12 /V). For this generic curve nothing is that flat, but an LFP
   curve will gate out most of the mid-range — which is the correct
   behaviour.
2. The correction is a slow blend (`OCV_CORRECT_GAIN = 0.05` per sample over
   a multi-minute rest), which averages voltage noise rather than chasing
   it.

## Temperature

This table is single-temperature. For wide-temperature operation, add a
temperature axis (a small 2-D table or a per-point `dOCV/dT`) and a
`capacity(T)` scaling in `coulomb_count.c`.
