"""Coulomb-counting math (mirror of firmware/src/coulomb_count.c)."""

import pytest

from soc_model import CoulombCounter


def test_capacity_conversion_ah_to_as():
    c = CoulombCounter(capacity_ah=2.5, soc0_frac=0.0)
    assert c.capacity_as == pytest.approx(2.5 * 3600.0)


def test_initial_soc_sets_charge():
    c = CoulombCounter(capacity_ah=2.5, soc0_frac=0.4)
    assert c.soc() == pytest.approx(0.4)
    assert c.charge_as == pytest.approx(0.4 * 2.5 * 3600.0)


def test_charge_sign_convention_positive_is_charging():
    c = CoulombCounter(capacity_ah=1.0, soc0_frac=0.5)
    c.update(current_a=+1.0, dt_s=360.0)  # +0.1 Ah into a 1 Ah pack
    assert c.soc() == pytest.approx(0.6, abs=1e-6)
    c.update(current_a=-1.0, dt_s=360.0)
    assert c.soc() == pytest.approx(0.5, abs=1e-6)


def test_full_discharge_reaches_zero_and_clamps():
    c = CoulombCounter(capacity_ah=1.0, soc0_frac=1.0)
    c.update(current_a=-2.0, dt_s=3600.0)  # 2 Ah out of a 1 Ah pack
    assert c.soc() == 0.0
    c.update(current_a=-2.0, dt_s=100.0)
    assert c.soc() == 0.0  # stays clamped


def test_overcharge_clamps_at_one():
    c = CoulombCounter(capacity_ah=1.0, soc0_frac=0.9)
    c.update(current_a=+5.0, dt_s=3600.0)
    assert c.soc() == 1.0


def test_coulombic_efficiency_applies_on_charge_only():
    c = CoulombCounter(capacity_ah=1.0, soc0_frac=0.0, eff_charge=0.9, eff_discharge=1.0)
    c.update(current_a=+1.0, dt_s=3600.0)  # 1 Ah in, 90 % counted
    assert c.soc() == pytest.approx(0.9, abs=1e-6)
    c2 = CoulombCounter(capacity_ah=1.0, soc0_frac=1.0, eff_charge=0.9, eff_discharge=1.0)
    c2.update(current_a=-1.0, dt_s=3600.0)  # 1 Ah out, 100 % counted
    assert c2.soc() == pytest.approx(0.0, abs=1e-6)


def test_deadband_ignores_small_currents():
    c = CoulombCounter(capacity_ah=1.0, soc0_frac=0.5, deadband_a=0.05)
    for _ in range(100000):
        c.update(current_a=0.03, dt_s=1.0)  # below deadband -> no accumulation
    assert c.soc() == pytest.approx(0.5)


def test_non_positive_dt_is_ignored():
    c = CoulombCounter(capacity_ah=1.0, soc0_frac=0.5)
    assert c.update(current_a=10.0, dt_s=0.0) == pytest.approx(0.5)
    assert c.update(current_a=10.0, dt_s=-1.0) == pytest.approx(0.5)


def test_set_soc_overrides_state():
    c = CoulombCounter(capacity_ah=2.5, soc0_frac=0.2)
    c.set_soc(0.75)
    assert c.soc() == pytest.approx(0.75)
    c.set_soc(2.0)  # clamped
    assert c.soc() == 1.0


def test_charge_throughput_matches_integral():
    c = CoulombCounter(capacity_ah=10.0, soc0_frac=0.5)
    total = 0.0
    for _ in range(600):
        c.update(current_a=1.5, dt_s=1.0)
        total += 1.5
    assert c.charge_as == pytest.approx(0.5 * 10.0 * 3600.0 + total, rel=1e-9)
