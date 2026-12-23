# `firmware/` — Pico SDK C project

## Build

Requires the [Pico SDK](https://github.com/raspberrypi/pico-sdk) 2.x, an
`arm-none-eabi` toolchain, and CMake.

```bash
export PICO_SDK_PATH=/path/to/pico-sdk
cmake -S firmware -B firmware/build
cmake --build firmware/build -j
# -> firmware/build/soc_estimator.uf2
```

Or let CMake fetch the SDK: add `-DPICO_SDK_FETCH_FROM_GIT=ON`.

## Flash

BOOTSEL (hold, plug USB, copy the `.uf2` to `RPI-RP2`) or
`picotool load firmware/build/soc_estimator.uf2 -fx`.

## Serial

* **Telemetry + commands:** `uart0` on `PIN_UART_TX`/`PIN_UART_RX` (GPIO 0/1
  by default), `UART_BAUD` (115200), 8N1.
* **`?` status:** USB CDC (`stdio`).

Commands (newline-terminated): `?` status · `O` re-arm OCV bootstrap ·
`Z<pct>` seed SoC · `C` clear latched faults.

Telemetry row (header printed once at boot):

```
t_s,pack_v,pack_i,cell1_v,cell2_v,cell3_v,cell4_v,temp_c,soc_est_pct,soc_ref_pct,flags
```

`soc_ref_pct` is always `-1` from the firmware (it exists only in the
synthetic `data/` logs). Column details: [`../data/README.md`](../data/README.md).

## Source layout

| File | |
|------|--|
| `src/config.h` | **all** pack / front-end / threshold placeholders — start here |
| `src/adc_sample.{c,h}` | 100 Hz ADC acquisition + count→unit scaling + cell mux |
| `src/filter.{c,h}` | EMA + median-of-3 (host-tested) |
| `src/coulomb_count.{c,h}` | charge integration, efficiency, clamps (host-tested) |
| `src/ocv.{c,h}` | OCV↔SoC table + interpolation (host-tested, mirrors `python/ocv_table.py`) |
| `src/soc_estimator.{c,h}` | coulomb + rested-OCV fusion (mirrors `python/soc_model.py`) |
| `src/faults.{c,h}` | OV/UV/imbalance/temp/sensor-range + latching monitor (host-tested) |
| `src/cells.h` | cell voltages from cumulative taps (host-tested) |
| `src/tx_ring.h` | telemetry queue (host-tested) |
| `src/telemetry.{c,h}` | CSV framing + command parser |
| `src/main.c` | 100 Hz scheduler, filters, wiring |

## Before connecting a pack

Read [`../docs/safety.md`](../docs/safety.md) and follow
[`../docs/calibration-workflow.md`](../docs/calibration-workflow.md). Nothing
here has been validated on hardware by the author, and this firmware
provides **no pack protection**.
