"""Fault detection + latching monitor (mirror of firmware/src/faults.c)."""

import pytest

from faults_model import (
    FAULT_CELL_OV,
    FAULT_CELL_UV,
    FAULT_IMBALANCE,
    FAULT_NONE,
    FAULT_OVER_TEMP,
    FAULT_UNDER_TEMP_CHARGE,
    FaultCfg,
    FaultInputs,
    FaultMonitor,
    evaluate,
    imbalance_v,
)

CFG = FaultCfg()


def _in(cells, temp=25.0, current=0.0):
    return FaultInputs(cell_v=list(cells), pack_temp_c=temp, pack_current_a=current)


def test_imbalance_value_is_max_minus_min():
    assert imbalance_v(_in([3.60, 3.70, 3.65, 3.62])) == pytest.approx(0.10)
    assert imbalance_v(_in([3.7])) == 0.0  # need >= 2 cells


def test_cell_overvoltage():
    f = evaluate(_in([3.70, 4.30, 3.70, 3.70]), CFG)
    assert f & FAULT_CELL_OV and not (f & FAULT_CELL_UV)


def test_cell_undervoltage():
    f = evaluate(_in([3.70, 2.50, 3.70, 3.70]), CFG)
    assert f & FAULT_CELL_UV and not (f & FAULT_CELL_OV)


def test_imbalance_threshold_edges():
    just_under = evaluate(_in([3.70, 3.70, 3.70, 3.70 + CFG.imbalance_v - 1e-4]), CFG)
    just_over = evaluate(_in([3.70, 3.70, 3.70, 3.70 + CFG.imbalance_v + 1e-3]), CFG)
    assert not (just_under & FAULT_IMBALANCE)
    assert just_over & FAULT_IMBALANCE


def test_over_temperature():
    assert evaluate(_in([3.7] * 4, temp=CFG.over_temp_c + 1.0), CFG) & FAULT_OVER_TEMP
    assert not (evaluate(_in([3.7] * 4, temp=CFG.over_temp_c - 1.0), CFG) & FAULT_OVER_TEMP)


def test_under_temp_only_when_charging():
    cold_charge = evaluate(_in([3.7] * 4, temp=-5.0, current=+1.0), CFG)
    cold_discharge = evaluate(_in([3.7] * 4, temp=-5.0, current=-1.0), CFG)
    assert cold_charge & FAULT_UNDER_TEMP_CHARGE
    assert not (cold_discharge & FAULT_UNDER_TEMP_CHARGE)


def test_multiple_faults_combine():
    f = evaluate(_in([4.30, 2.50, 3.70, 3.70], temp=70.0), CFG)
    assert f & FAULT_CELL_OV
    assert f & FAULT_CELL_UV
    assert f & FAULT_OVER_TEMP
    assert f & FAULT_IMBALANCE


def test_monitor_latches_until_cleared():
    m = FaultMonitor()
    assert m.update(_in([3.7] * 4), CFG) == FAULT_NONE
    m.update(_in([4.30, 3.70, 3.70, 3.70]), CFG)  # transient OV
    assert m.latched & FAULT_CELL_OV
    # condition gone, but still latched
    assert m.update(_in([3.7] * 4), CFG) & FAULT_CELL_OV


def test_monitor_clear_refuses_while_fault_present():
    m = FaultMonitor()
    m.update(_in([4.30, 3.70, 3.70, 3.70]), CFG)
    assert m.clear(_in([4.30, 3.70, 3.70, 3.70]), CFG) is False
    assert m.latched & FAULT_CELL_OV
    assert m.clear(_in([3.7] * 4), CFG) is True
    assert m.latched == FAULT_NONE
