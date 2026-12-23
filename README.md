# liion-soc-estimator

State-of-charge estimator for a 4S1P Li-ion pack. RP2040 firmware in C, plus a Python
toolchain for analysis. The estimator is coulomb counting anchored by a rested
open-circuit-voltage correction, with cell-imbalance and over-temperature fault
monitoring. The Python side replays telemetry, plots the estimate, and supports
calibration.

[![CI](https://github.com/alkinkoc07/liion-soc-estimator/actions/workflows/ci.yml/badge.svg)](https://github.com/alkinkoc07/liion-soc-estimator/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-informational.svg)](LICENSE)

> **Status: reference design, bench-validation pending.**
> CI builds the firmware against Pico SDK 2.1.0 and runs the host tests, but I have
> not yet run it against a physical pack. Pin assignments, front-end scaling, pack
> capacity, the OCV table, and fault thresholds are placeholders marked
> `[[PLACEHOLDER]]` in `firmware/src/config.h`. Every plot and log here comes from
> simulation, and the performance figures are design targets.

> **This is not a BMS.** It estimates and monitors. It does not disconnect the pack,
> limit current, or balance cells, and it provides no protection. A real pack needs
> independent hardware protection. See [`docs/safety.md`](docs/safety.md).

## Why a hybrid estimator

Coulomb counting tracks the rate of change well and works under load, but it
integrates current-sense offset and capacity error into unbounded drift. OCV lookup
is absolute and drift-free, but only valid at rest and very sensitive to voltage
error on the flat middle of the curve. This estimator uses coulomb counting as the
primary integrator and uses OCV, only after a rest, to re-anchor it.

## What it does

- **Coulomb counting** with coulombic efficiency (applied on charge only) and a
  current deadband, tracked in ampere-seconds and clamped to [0, 1].
- **Rested-OCV correction** gated three ways: a filtered-current rest test (a single
  noisy current sample can't reset the rest timer), a dwell time so the terminal
  voltage has relaxed, and a sensitivity gate that skips the correction where the
  OCV curve is too flat to trust. When all three hold, the estimate is blended
  toward the table SoC with a time constant of about 20 s and the coulomb counter is
  snapped to match.
- **Startup bootstrap** from OCV if the pack is resting at power-on.
- **100 Hz acquisition** of pack voltage, pack current, four cell taps and NTC
  temperature (both through an external 8:1 mux), with median-of-3 plus EMA conditioning.
- **Fault monitoring**, all latching: per-cell over/under-voltage, pack imbalance,
  over-temperature, charging-while-cold, and a physically-insane-reading check that
  takes priority and suppresses the OV/UV/imbalance it would otherwise cause.
- **CSV telemetry over UART** in the format shared with the Python tools and the
  `data/` logs, with a short command protocol.
- **Python reference toolchain**: ports of the firmware estimator, OCV table, and
  fault logic; a synthetic-log generator; a replay/plot tool; and an error-scoring
  tool.

## Repository layout

```
firmware/   Pico SDK C: adc, filter, coulomb count, OCV, estimator, faults, telemetry, main
python/     firmware-mirrored estimator/OCV/fault models + log generator + replay + compare
data/       Simulated 4S charge/discharge/mixed-cycle logs
docs/       Estimator design, pack assumptions, OCV methodology, calibration, fault thresholds, safety
tests/      Host pytest + compiled-C tests for coulomb count, OCV interp, sensor bounds, faults
.github/    CI: python lint+tests+analysis smoke, host C tests, clang-format, firmware build
```

## Hardware

| Item | Notes |
|------|-------|
| Raspberry Pi Pico / Pico H (RP2040) | uses 3 ADC inputs (GPIO 26-28) |
| 4S1P Li-ion pack | capacity and chemistry go in `config.h`; the OCV table is generic |
| Pack voltage divider | scales ~16.8 V below the ADC reference; `PACK_V_DIVIDER` |
| Bidirectional current sense | shunt + amplifier with a mid-rail offset, into ADC1 |
| Per-cell sensing | a BMS AFE, or a divider per tap plus an 8:1 analog mux on `PIN_CELL_MUX_S0..S2` |
| NTC thermistor + series resistor | Beta model, into mux input 4 (ADC3 is not on the Pico header) |
| 3.3 V USB-serial adapter | telemetry + commands on `uart0` (GPIO 0/1 by default) |
| Independent pack protection | fuse, OV/UV/OCP, contactor or FETs, a proper charger; out of scope here |

Assumptions and scaling: [`docs/pack-assumptions.md`](docs/pack-assumptions.md).

## Safety

Lithium-ion packs fail dangerously. This firmware provides no protection and has not
been tested on hardware. Read [`docs/safety.md`](docs/safety.md) and bring up the ADC
scaling on a low-voltage mock divider before connecting a pack.

## Build and flash

```bash
export PICO_SDK_PATH=/path/to/pico-sdk        # SDK 2.x
cmake -S firmware -B firmware/build
cmake --build firmware/build -j
# -> firmware/build/soc_estimator.uf2  (BOOTSEL copy, or picotool)
```

Detail: [`firmware/README.md`](firmware/README.md).

## Analysis

```bash
python -m venv .venv && source .venv/bin/activate
pip install -r python/requirements.txt
python python/generate_synthetic_log.py   # (re)build data/sim_*.csv
python python/replay_log.py               # (re)build docs/img/*.png, print the error table
python python/compare_soc.py              # error table only
```

## Serial format

`uart0`, 115200 8N1 by default. Header emitted once at boot, then one row per logged
sample (10 Hz):

```
t_s,pack_v,pack_i,cell1_v,cell2_v,cell3_v,cell4_v,temp_c,soc_est_pct,soc_ref_pct,flags
```

`pack_i` is positive when charging. `soc_ref_pct` is `-1` from the firmware; it only
carries ground truth in the synthetic `data/` logs. `flags` is the fault bitfield
from `faults.h`. Full spec: [`data/README.md`](data/README.md).

Commands (newline-terminated): `?` status, `O` re-arm the OCV bootstrap, `Z<pct>`
seed SoC, `C` clear latched faults.

## Simulated results

SoC tracking on the mixed partial cycle, pack V/I on a 1C discharge, and the
estimation error for all three logs against the synthetic ground truth. The estimator
is given a -2% capacity error and a +20 mA current-sense offset so the correction has
something to do:

![SoC tracking](docs/img/soc_tracking.png)
![Pack voltage and current](docs/img/voltage_current.png)
![SoC estimation error](docs/img/soc_error.png)

| Log (simulated) | post-settle max error | RMS error |
|-----------------|-----------------------|-----------|
| 1C discharge -> rest | ~1.5 %SoC | ~1.0 |
| C/2 CC-CV charge -> rest | ~2.0 %SoC | ~1.2 |
| mixed partial cycle | ~0.4 %SoC | ~0.2 |

Design target: under 2.5 %SoC over cycling. These numbers come from
`python/replay_log.py` on synthetic data, not a bench, and move if the injected error
terms or the model change.

## Tests

```bash
pip install -r tests/requirements.txt
pytest -q tests/            # coulomb math, OCV interp, sensor bounds, faults, end-to-end replay
make -C tests/host CC=cc    # compiled against firmware/src: the checks above, plus
                            # 100 Hz vs 1 Hz behaviour and the telemetry queue
```

## Limitations

- Not yet run on hardware; no bench measurements are included.
- Not a BMS: no protection, no balancing, no current limiting.
- The OCV table is generic and illustrative, single-temperature, no hysteresis. LFP
  packs need a flatter curve and get far fewer usable OCV corrections.
- Pack-level OCV correction assumes balanced cells (`v_pack / 4`); large imbalance
  degrades it.
- No equivalent-circuit or Kalman model; the OCV correction is a
  complementary-filter-style blend, chosen for transparency.
- Per-cell reads bypass the EMA used for pack V/I, so noisy taps can chatter the
  imbalance flag.
- The synthetic logs use the same OCV table as the estimator, so they do not show the
  error a real cell's curve would add.
- Cell voltages are differences between cumulative taps, so divider tolerance on the
  upper taps adds directly to the imbalance reading. Calibrate each tap.
- The synthetic cell model relaxes to OCV instantly (no diffusion dynamics), so
  simulated rest behaviour is optimistic.

## Taking this to hardware

1. **Front-end.** Set `PIN_*`, `PACK_V_DIVIDER`, `CELL_TAP_DIVIDERS`, `I_SHUNT_OHM`,
   `I_SENSE_GAIN`, `I_SENSE_OFFSET_V`, `ADC_VREF_V`, and the NTC constants in
   [`firmware/src/config.h`](firmware/src/config.h).
2. **Verify the current sign** (charge positive) and the per-cell mux mapping before
   trusting any output. See
   [`docs/calibration-workflow.md`](docs/calibration-workflow.md).
3. **Capacity.** Measure it and set `PACK_CAPACITY_AH`.
4. **OCV table.** Characterise your cells
   ([`docs/ocv-methodology.md`](docs/ocv-methodology.md)) and update both
   `firmware/src/ocv.c` and `python/ocv_table.py` (keep them identical; the tests
   check monotonicity).
5. **Fault thresholds.** Set them from the cell datasheet and pack design
   ([`docs/fault-thresholds.md`](docs/fault-thresholds.md)), with margin to the
   hardware protection trips.
6. **Validate.** Log a real charge/discharge with a trusted reference SoC, add it as
   `soc_ref_pct`, and run `python/replay_log.py` / `python/compare_soc.py`. Commit
   those captures under `data/` (dropping the `sim_` prefix), swap the plots into
   this README, and replace design-target wording with measured values next to their
   captures.
7. Update the status note at the top once results are real.

## License

MIT. See [LICENSE](LICENSE).

---

**Summary.** A battery-management-oriented state-of-charge estimation workflow for a
4S Li-ion pack. The design combines coulomb counting with open-circuit-voltage
correction to limit drift, with monitoring for cell imbalance and temperature faults.
Python analysis tools replay telemetry, visualise estimator behaviour, and support
calibration and future bench validation. Full write-up in
[`CASE_STUDY.md`](CASE_STUDY.md).
