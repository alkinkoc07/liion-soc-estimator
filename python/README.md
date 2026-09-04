# `python/` — reference model & analysis tools

Pure-Python mirrors of the firmware estimator plus scripts to generate,
replay, and score synthetic logs. Everything here is a design/analysis aid —
it is not hardware-in-the-loop.

## Files

| File | Role |
|------|------|
| `ocv_table.py` | mirror of `firmware/src/ocv.c` (table + interpolation) |
| `soc_model.py` | mirror of `firmware/src/coulomb_count.c` + `soc_estimator.c` |
| `faults_model.py` | mirror of `firmware/src/faults.c` |
| `generate_synthetic_log.py` | builds the `data/sim_*.csv` logs (labelled simulated) |
| `replay_log.py` | replays a CSV through the estimator; writes `docs/img/*.png` |
| `compare_soc.py` | prints max / RMS SoC error vs the synthetic reference |

The mirrors are what the `pytest` suite in `tests/` exercises, so the Python
and firmware logic are held to the same behaviour.

## Run

```bash
python -m venv .venv && source .venv/bin/activate
pip install -r python/requirements.txt

python python/generate_synthetic_log.py   # (re)build data/sim_*.csv
python python/replay_log.py               # (re)build docs/img/*.png + print error
python python/compare_soc.py              # error table only
```

## Replaying your own capture

`replay_log.py` reads the column spec in [`../data/README.md`](../data/README.md).
A real firmware capture has `soc_ref_pct = -1`; provide a reference column
(from a trusted external coulomb counter) to get error metrics. The replay
injects a small capacity error and current-sense offset by default
(`CAPACITY_ERROR`, `I_SENSE_OFFSET_A`) to show the estimator working — set
them to `1.0` / `0.0` to replay faithfully.
