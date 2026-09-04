"""Print estimated-vs-reference SoC error metrics for the synthetic logs.

Reports max-abs and RMS error after a settle window. Does not assert — it is
a reporting tool for the calibration workflow (docs/calibration-workflow.md).
For pass/fail checks see tests/.
"""

from __future__ import annotations

import argparse
import os

from replay_log import error_stats, replay


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--data-dir", default=None)
    ap.add_argument("csv", nargs="*", help="specific CSV paths (default: the three data/ logs)")
    args = ap.parse_args()

    here = os.path.dirname(os.path.abspath(__file__))
    data_dir = args.data_dir or os.path.join(os.path.dirname(here), "data")
    paths = args.csv or [
        os.path.join(data_dir, "sim_discharge_1C.csv"),
        os.path.join(data_dir, "sim_charge_cccv.csv"),
        os.path.join(data_dir, "sim_cycle_mixed.csv"),
    ]

    print(f"{'file':32s} {'max|err|':>9s} {'rms':>7s} {'final':>8s}")
    worst = 0.0
    for p in paths:
        t, pv, pi, est, ref, e = replay(p)
        s = error_stats(t, est, ref)
        name = os.path.basename(p)
        if s is None:
            print(f"{name:32s}   (no reference column)")
            continue
        worst = max(worst, s["max_abs"])
        print(
            f"{name:32s} {s['max_abs']:9.2f} {s['rms']:7.2f} {s['final']:+8.2f}"
            f"   ({e.corrections} OCV corr.)"
        )
    print(f"\nworst-case post-settle |error| across logs: {worst:.2f} %SoC (design target < 2.5 %)")


if __name__ == "__main__":
    main()
