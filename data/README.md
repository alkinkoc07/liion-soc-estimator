# `data/` — SIMULATED battery logs

> **Every file here is synthetic**, produced by
> `python/generate_synthetic_log.py` from a simple cell model driven by a
> known current profile. **No hardware was involved.** The `soc_ref_pct`
> column is synthetic ground truth and would **not** exist in a real capture.

Regenerate:

```bash
python python/generate_synthetic_log.py
```

## Column spec

Matches the firmware UART telemetry (`firmware/src/telemetry.c`), plus the
synthetic-only `soc_ref_pct`. Files begin with `#` comment lines, then a
header row, then data rows.

| Column | Unit | Notes |
|--------|------|-------|
| `t_s` | s | seconds since log start |
| `pack_v` | V | full-pack terminal voltage (noisy) |
| `pack_i` | A | pack current, **+ = charging**, − = discharging (noisy) |
| `cell1_v`…`cell4_v` | V | per-cell terminal voltages (noisy; a fixed synthetic imbalance is baked in) |
| `temp_c` | °C | pack temperature (simple self-heating model + noise) |
| `soc_est_pct` | % | estimator output at generation time (mirror of firmware) |
| `soc_ref_pct` | % | **synthetic ground truth**; firmware emits `-1` here |
| `flags` | bits | fault bitfield (`firmware/src/faults.h`); `0` in these logs |

Row period is 1 s (the firmware samples at 100 Hz and logs at 10 Hz; these
files are decimated for size).

## Files

| File | Scenario |
|------|----------|
| `sim_discharge_1C.csv` | rest → 1C discharge to ~5 % → 10 min rest |
| `sim_charge_cccv.csv` | rest → C/2 CC-CV charge → rest |
| `sim_cycle_mixed.csv` | several partial discharge/charge segments with rests between (the OCV correction engages repeatedly) |

## Model caveats

* `V_cell = OCV(SoC) + I·R_internal` with a fixed `R_internal` — no
  diffusion/relaxation dynamics, so "rest" voltage equals OCV instantly
  (real cells relax over minutes/hours).
* Fixed per-cell SoC offsets model imbalance; kept below the 50 mV fault
  threshold so `flags` stays 0.
* Simple first-order thermal model; not a calibrated thermal design.
