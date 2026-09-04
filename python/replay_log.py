"""Replay a telemetry CSV through the SoC estimator and plot the result.

Reads the data/ column spec (see data/README.md). Runs the Python estimator
(a mirror of the firmware) from the logged pack voltage and current, using an OCV-seeded start,
deliberately imperfect capacity and an injected current-sense offset, and plots the estimate
against the synthetic ground truth `soc_ref_pct` where present.

Generates:
  docs/img/soc_tracking.png     - estimate vs reference (mixed cycle)
  docs/img/voltage_current.png  - pack V and I (1C discharge)
  docs/img/soc_error.png        - (estimate - reference) for all logs, +/-2.5 % band
"""

from __future__ import annotations

import argparse
import csv
import os

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

from soc_model import SocEstimator

# Deliberately imperfect knowledge, so the plots show the estimator doing work:
CAPACITY_ERROR = 0.98  # estimator believes the pack is 2 % smaller than truth
I_SENSE_OFFSET_A = 0.020  # unmodelled current-sense offset -> coulomb-count drift
SETTLE_S = 300.0  # ignore the first 5 min (initial OCV bootstrap) when scoring
DESIGN_BAND_PCT = 2.5


def load_csv(path: str) -> dict[str, np.ndarray]:
    cols: dict[str, list[float]] = {}
    with open(path, encoding="utf-8") as f:
        reader = csv.reader(row for row in f if not row.startswith("#"))
        header = next(reader)
        for h in header:
            cols[h] = []
        for row in reader:
            for h, v in zip(header, row):
                cols[h].append(float(v))
    return {k: np.asarray(v) for k, v in cols.items()}


def replay(path: str, true_capacity_ah: float = 2.50):
    d = load_csv(path)
    t = d["t_s"]
    pack_v = d["pack_v"]
    pack_i = d["pack_i"]
    ref_pct = d.get("soc_ref_pct")

    est = SocEstimator(
        capacity_ah=true_capacity_ah * CAPACITY_ERROR,
        series_cells=4,
        soc0_frac=0.5,
        rest_time_s=300.0,
    )
    # Model a BMS powered on with the pack resting: seed SoC from OCV.
    est.bootstrap_from_ocv(float(pack_v[0]), float(pack_i[0]) + I_SENSE_OFFSET_A)

    out = np.empty_like(t)
    for k in range(len(t)):
        dt = t[k] - t[k - 1] if k > 0 else (t[1] - t[0] if len(t) > 1 else 1.0)
        i_seen = float(pack_i[k]) + I_SENSE_OFFSET_A
        out[k] = est.update(float(pack_v[k]), i_seen, float(dt)) * 100.0
    return t, pack_v, pack_i, out, ref_pct, est


def error_stats(t, est_pct, ref_pct):
    if ref_pct is None:
        return None
    m = t >= SETTLE_S
    if not np.any(m):
        m = np.ones_like(t, dtype=bool)
    err = est_pct[m] - ref_pct[m]
    return {
        "max_abs": float(np.max(np.abs(err))),
        "rms": float(np.sqrt(np.mean(err**2))),
        "final": float(err[-1]),
    }


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--data-dir", default=None)
    ap.add_argument("--img-dir", default=None)
    ap.add_argument("--outdir", default=None, help="redirect both data-dir and img-dir")
    args = ap.parse_args()

    here = os.path.dirname(os.path.abspath(__file__))
    repo = os.path.dirname(here)
    data_dir = (
        args.data_dir
        or (os.path.join(args.outdir, "data") if args.outdir else None)
        or os.path.join(repo, "data")
    )
    img_dir = (
        args.img_dir
        or (os.path.join(args.outdir, "img") if args.outdir else None)
        or os.path.join(repo, "docs", "img")
    )
    os.makedirs(img_dir, exist_ok=True)

    files = {
        "1C discharge": os.path.join(data_dir, "sim_discharge_1C.csv"),
        "CC-CV charge": os.path.join(data_dir, "sim_charge_cccv.csv"),
        "mixed cycle": os.path.join(data_dir, "sim_cycle_mixed.csv"),
    }
    results = {name: replay(p) for name, p in files.items()}

    # --- soc_tracking.png (mixed cycle) ---
    t, pv, pi, est, ref, e = results["mixed cycle"]
    fig, ax = plt.subplots(figsize=(8, 4.5))
    if ref is not None:
        ax.plot(t / 60.0, ref, color="0.4", lw=2, label="reference SoC (synthetic truth)")
    ax.plot(t / 60.0, est, color="#1f77b4", label="estimated SoC (coulomb + OCV)")
    ax.set_xlabel("time [min]")
    ax.set_ylabel("SoC [%]")
    ax.set_title(
        f"SoC tracking - mixed partial cycle (SIMULATED)  |  {e.corrections} OCV corrections"
    )
    ax.legend(loc="best", fontsize=8)
    ax.grid(alpha=0.3)
    fig.tight_layout()
    fig.savefig(os.path.join(img_dir, "soc_tracking.png"), dpi=110)
    plt.close(fig)

    # --- voltage_current.png (1C discharge) ---
    t, pv, pi, est, ref, e = results["1C discharge"]
    fig, ax1 = plt.subplots(figsize=(8, 4.5))
    ax1.plot(t / 60.0, pv, color="#d62728", label="pack voltage")
    ax1.set_xlabel("time [min]")
    ax1.set_ylabel("pack voltage [V]", color="#d62728")
    ax1.tick_params(axis="y", labelcolor="#d62728")
    ax2 = ax1.twinx()
    ax2.plot(t / 60.0, pi, color="#1f77b4", label="pack current")
    ax2.set_ylabel("pack current [A]  (+ charge)", color="#1f77b4")
    ax2.tick_params(axis="y", labelcolor="#1f77b4")
    ax1.set_title("Pack voltage & current - 1C discharge then rest (SIMULATED)")
    ax1.grid(alpha=0.3)
    fig.tight_layout()
    fig.savefig(os.path.join(img_dir, "voltage_current.png"), dpi=110)
    plt.close(fig)

    # --- soc_error.png (all) ---
    fig, ax = plt.subplots(figsize=(8, 4.5))
    for name, (t, _pv, _pi, est, ref, _e) in results.items():
        if ref is None:
            continue
        ax.plot(t / 60.0, est - ref, label=name)
    ax.axhspan(
        -DESIGN_BAND_PCT,
        DESIGN_BAND_PCT,
        color="#2ca02c",
        alpha=0.12,
        label=f"+/-{DESIGN_BAND_PCT:g} % design band",
    )
    ax.set_xlabel("time [min]")
    ax.set_ylabel("estimate - reference [%SoC]")
    ax.set_title("SoC estimation error (SIMULATED; +20 mA sense offset, capacity 2 % low)")
    ax.legend(loc="best", fontsize=8)
    ax.grid(alpha=0.3)
    fig.tight_layout()
    fig.savefig(os.path.join(img_dir, "soc_error.png"), dpi=110)
    plt.close(fig)

    print("Post-settle error (|.| in %SoC):")
    for name, (t, _pv, _pi, est, ref, _e) in results.items():
        s = error_stats(t, est, ref)
        if s:
            print(
                f"  {name:14s} max={s['max_abs']:.2f}  rms={s['rms']:.2f}  final={s['final']:+.2f}"
            )


if __name__ == "__main__":
    main()
