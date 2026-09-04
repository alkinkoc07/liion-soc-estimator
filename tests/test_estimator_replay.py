"""Integration check: replay the committed SYNTHETIC logs through the
estimator and confirm the post-settle error stays inside the 2.5 %SoC
design band. This exercises the coulomb-count + OCV-correction fusion end
to end on simulated data (it is NOT a hardware result)."""

import os

import pytest

from replay_log import error_stats, replay

DATA = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "data")
LOGS = ["sim_discharge_1C.csv", "sim_charge_cccv.csv", "sim_cycle_mixed.csv"]


@pytest.mark.parametrize("name", LOGS)
def test_replay_within_design_band(name):
    path = os.path.join(DATA, name)
    if not os.path.exists(path):
        pytest.skip(f"{name} not generated; run python/generate_synthetic_log.py")
    t, _pv, _pi, est, ref, e = replay(path)
    assert ref is not None, "synthetic logs carry a soc_ref_pct column"
    stats = error_stats(t, est, ref)
    assert stats["max_abs"] < 2.5, f"{name}: max |error| {stats['max_abs']:.2f} %SoC"
    assert abs(stats["final"]) < 1.0


def test_ocv_correction_actually_engages():
    path = os.path.join(DATA, "sim_cycle_mixed.csv")
    if not os.path.exists(path):
        pytest.skip("mixed-cycle log not generated")
    *_rest, e = replay(path)
    assert e.corrections > 0
