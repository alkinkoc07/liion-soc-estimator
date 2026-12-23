# `tests/` — host-side tests

All tests run on a development machine. No target hardware, no Pico SDK.

## Layout

| Path | What | Runner |
|------|------|--------|
| `test_coulomb_count.py` | Ah→As, sign convention, 0/1 clamping, coulombic efficiency, deadband, `dt<=0`, `set_soc` | `pytest` |
| `test_ocv_interp.py` | table monotonicity, node reproduction, linear interp, clamps, round-trip, sensitivity | `pytest` |
| `test_sensor_bounds.py` | out-of-range readings raise `SENSOR_RANGE` (not OV/UV/imbalance) | `pytest` |
| `test_faults.py` | OV/UV/imbalance/over-temp/under-temp-charge, latching monitor, clear semantics | `pytest` |
| `test_estimator_replay.py` | end-to-end replay of the synthetic logs, post-settle error < 2.5 %SoC | `pytest` |
| `host/test_coulomb_count.c` | same coulomb-count assertions, compiled against `firmware/src/coulomb_count.c` | `make` |
| `host/test_ocv_interp.c` | same OCV assertions, compiled against `firmware/src/ocv.c` | `make` |
| `host/test_faults.c` | same fault assertions, compiled against `firmware/src/faults.c` | `make` |
| `host/test_soc_estimator.c` | estimator at 100 Hz vs 1 Hz, filters, tap-to-cell conversion | `make` |
| `host/test_tx_ring.c` | telemetry rows are queued whole or dropped whole | `make` |

The Python mirrors (`python/*_model.py`, `python/ocv_table.py`) and the C
sources are tested against the same expectations, so a divergence fails on
both sides.

## Run

```bash
pip install -r tests/requirements.txt
pytest -q tests/

make -C tests/host          # build + run the compiled-C tests
make -C tests/host clean
```

Both run in CI (`.github/workflows/ci.yml`).
