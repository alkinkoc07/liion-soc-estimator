"""Generate SYNTHETIC 4S1P Li-ion charge/discharge logs.

Everything this writes is simulated. A simple cell model
(V_cell = OCV(soc) + I * R_internal, I>0 = charge) is driven by a known
current profile over a known capacity, so a ground-truth SoC (`soc_ref_pct`)
is available for validating the estimator. Measurement noise is added to the
logged voltages/current/temperature.

Output: data/sim_discharge_1C.csv, data/sim_charge_cccv.csv,
        data/sim_cycle_mixed.csv   (see data/README.md for the column spec)
"""

from __future__ import annotations

import argparse
import csv
import math
import os

import numpy as np

from ocv_table import ocv_from_soc
from soc_model import SocEstimator

# --- true pack / cell parameters (SYNTHETIC) --------------------------------
TRUE_CAPACITY_AH = 2.50
SERIES = 4
R_INT_CELL = 0.080  # ohm per cell, internal resistance (synthetic)
CELL_SOC_OFFSET = [-0.010, 0.006, 0.000, 0.009]  # fixed imbalance, SoC units
T_AMBIENT_C = 25.0
T_TAU_S = 900.0  # thermal time constant
T_HEAT_K = 0.9  # deg C per (A^2) steady-state rise scale
DT = 1.0  # log row period [s]
RNG_SEED = 20240501

V_NOISE_V = 0.004
I_NOISE_A = 0.020
T_NOISE_C = 0.10
I_SENSE_OFFSET_A = 0.020  # unmodelled current-sense offset seen by the estimator

COLUMNS = [
    "t_s",
    "pack_v",
    "pack_i",
    "cell1_v",
    "cell2_v",
    "cell3_v",
    "cell4_v",
    "temp_c",
    "soc_est_pct",
    "soc_ref_pct",
    "flags",
]


def _cell_voltage(soc_cell: float, current_a: float) -> float:
    # current_a is pack current; 1P so cell current == pack current.
    return ocv_from_soc(_clamp01(soc_cell)) + current_a * R_INT_CELL


def _clamp01(x: float) -> float:
    return 0.0 if x < 0.0 else 1.0 if x > 1.0 else x


class Segment:
    """A piece of a profile. mode in {'rest','cc','cccv'}."""

    def __init__(
        self,
        mode: str,
        seconds: float,
        current_a: float = 0.0,
        cv_pack_v: float | None = None,
        cutoff_a: float | None = None,
        stop_soc: tuple[str, float] | None = None,
    ):
        self.mode = mode
        self.seconds = seconds
        self.current_a = current_a
        self.cv_pack_v = cv_pack_v
        self.cutoff_a = cutoff_a
        self.stop_soc = stop_soc  # ('below', x) or ('above', x)


def _run_profile(segments: list[Segment], soc_start: float):
    rng = np.random.default_rng(RNG_SEED)
    cap_as = TRUE_CAPACITY_AH * 3600.0
    soc = soc_start
    temp = T_AMBIENT_C

    # An estimator on a slightly wrong capacity, seeing a current-sense offset,
    # so the log's soc_est_pct column shows realistic drift-and-correct behaviour.
    est = SocEstimator(
        capacity_ah=TRUE_CAPACITY_AH * 0.98,
        series_cells=SERIES,
        soc0_frac=0.5,
        rest_time_s=300.0,
    )
    est_bootstrapped = False

    rows = []
    t = 0.0
    for seg in segments:
        elapsed = 0.0
        while elapsed < seg.seconds:
            if seg.mode == "rest":
                i_pack = 0.0
            elif seg.mode == "cc":
                i_pack = seg.current_a
            elif seg.mode == "cccv":
                # CC until pack hits cv_pack_v, then hold voltage (current tapers).
                pack_v_now = sum(
                    _cell_voltage(soc + CELL_SOC_OFFSET[c], seg.current_a) for c in range(SERIES)
                )
                if pack_v_now < seg.cv_pack_v:
                    i_pack = seg.current_a
                else:
                    # crude CV taper: current ~ proportional to headroom
                    over = pack_v_now - seg.cv_pack_v
                    i_pack = max(0.0, seg.current_a * math.exp(-over / 0.05))
            else:
                i_pack = 0.0

            # integrate true SoC
            soc = _clamp01(soc + i_pack * DT / cap_as)

            # thermal model
            dtemp = (T_HEAT_K * (i_pack**2) - (temp - T_AMBIENT_C)) / T_TAU_S
            temp += dtemp * DT

            # true cell / pack voltages, then noisy measurements
            cell_true = [_cell_voltage(soc + CELL_SOC_OFFSET[c], i_pack) for c in range(SERIES)]
            cell_meas = [v + rng.normal(0.0, V_NOISE_V) for v in cell_true]
            pack_v_meas = sum(cell_true) + rng.normal(0.0, V_NOISE_V * 2)
            pack_i_meas = i_pack + rng.normal(0.0, I_NOISE_A)
            temp_meas = temp + rng.normal(0.0, T_NOISE_C)

            i_seen = pack_i_meas + I_SENSE_OFFSET_A
            if not est_bootstrapped:
                est.bootstrap_from_ocv(pack_v_meas, i_seen)
                est_bootstrapped = True
            soc_est = est.update(pack_v_meas, i_seen, DT)

            rows.append(
                [
                    round(t, 1),
                    round(pack_v_meas, 4),
                    round(pack_i_meas, 4),
                    round(cell_meas[0], 4),
                    round(cell_meas[1], 4),
                    round(cell_meas[2], 4),
                    round(cell_meas[3], 4),
                    round(temp_meas, 3),
                    round(soc_est * 100.0, 3),
                    round(soc * 100.0, 3),
                    0,
                ]
            )

            t += DT
            elapsed += DT

            if seg.stop_soc is not None:
                direction, level = seg.stop_soc
                if direction == "below" and soc <= level:
                    break
                if direction == "above" and soc >= level:
                    break
            if (
                seg.mode == "cccv"
                and seg.cutoff_a is not None
                and i_pack <= seg.cutoff_a
                and elapsed > 60.0
            ):
                break

    return rows


def _write(path: str, rows: list[list]) -> None:
    with open(path, "w", newline="", encoding="utf-8") as f:
        f.write("# SIMULATED DATA - generated by python/generate_synthetic_log.py\n")
        f.write("# soc_ref_pct is synthetic ground truth; a real capture would not have it.\n")
        w = csv.writer(f)
        w.writerow(COLUMNS)
        w.writerows(rows)
    print(f"  wrote {path} ({len(rows)} rows)")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--outdir", default=None, help="write CSVs here instead of ../data")
    args = ap.parse_args()

    here = os.path.dirname(os.path.abspath(__file__))
    data_dir = args.outdir or os.path.join(os.path.dirname(here), "data")
    os.makedirs(data_dir, exist_ok=True)

    print("Generating 1C discharge ...")
    disch = _run_profile(
        [
            Segment("rest", 120),
            Segment("cc", 3300, current_a=-TRUE_CAPACITY_AH * 1.0, stop_soc=("below", 0.05)),
            Segment("rest", 600),
        ],
        soc_start=1.00,
    )
    _write(os.path.join(data_dir, "sim_discharge_1C.csv"), disch)

    print("Generating CC-CV charge ...")
    chg = _run_profile(
        [
            Segment("rest", 120),
            Segment(
                "cccv",
                5400,
                current_a=TRUE_CAPACITY_AH * 0.5,
                cv_pack_v=4.20 * SERIES,
                cutoff_a=TRUE_CAPACITY_AH * 0.03,
            ),
            Segment("rest", 600),
        ],
        soc_start=0.12,
    )
    _write(os.path.join(data_dir, "sim_charge_cccv.csv"), chg)

    print("Generating mixed partial cycle ...")
    mixed = _run_profile(
        [
            Segment("rest", 400),
            Segment("cc", 900, current_a=-TRUE_CAPACITY_AH * 0.8, stop_soc=("below", 0.35)),
            Segment("rest", 500),
            Segment("cc", 700, current_a=TRUE_CAPACITY_AH * 0.6, stop_soc=("above", 0.6)),
            Segment("rest", 500),
            Segment("cc", 1200, current_a=-TRUE_CAPACITY_AH * 0.4, stop_soc=("below", 0.45)),
            Segment("rest", 600),
        ],
        soc_start=0.55,
    )
    _write(os.path.join(data_dir, "sim_cycle_mixed.csv"), mixed)

    print("Done.")


if __name__ == "__main__":
    main()
