"""Sensor-range / plausibility checks (mirror of firmware/src/faults.c)."""

from faults_model import (
    FAULT_CELL_OV,
    FAULT_CELL_UV,
    FAULT_IMBALANCE,
    FAULT_SENSOR_RANGE,
    FaultCfg,
    FaultInputs,
    evaluate,
)

CFG = FaultCfg()


def _in(cells, temp=25.0, current=0.0):
    return FaultInputs(cell_v=list(cells), pack_temp_c=temp, pack_current_a=current)


def test_nominal_pack_is_clean():
    assert evaluate(_in([3.70, 3.70, 3.71, 3.69]), CFG) == 0


def test_cell_voltage_below_sane_min_flags_sensor_range_not_uv():
    f = evaluate(_in([3.70, 0.20, 3.70, 3.70]), CFG)
    assert f & FAULT_SENSOR_RANGE
    assert not (f & FAULT_CELL_UV)  # an insane reading is not treated as real UV


def test_cell_voltage_above_sane_max_flags_sensor_range_not_ov():
    f = evaluate(_in([3.70, 3.70, 9.90, 3.70]), CFG)
    assert f & FAULT_SENSOR_RANGE
    assert not (f & FAULT_CELL_OV)


def test_temp_out_of_range_flags_sensor_range():
    assert evaluate(_in([3.7] * 4, temp=-60.0), CFG) & FAULT_SENSOR_RANGE
    assert evaluate(_in([3.7] * 4, temp=200.0), CFG) & FAULT_SENSOR_RANGE


def test_current_out_of_range_flags_sensor_range():
    assert evaluate(_in([3.7] * 4, current=250.0), CFG) & FAULT_SENSOR_RANGE
    assert evaluate(_in([3.7] * 4, current=-250.0), CFG) & FAULT_SENSOR_RANGE


def test_sensor_range_suppresses_imbalance_flag():
    # huge spread, but one reading is insane -> imbalance is not asserted
    f = evaluate(_in([3.70, 0.10, 3.70, 3.70]), CFG)
    assert f & FAULT_SENSOR_RANGE
    assert not (f & FAULT_IMBALANCE)


def test_values_just_inside_bounds_are_sane():
    f = evaluate(
        _in(
            [3.70, 3.70, 3.70, 3.70],
            temp=CFG.temp_sane_max_c - 0.1,
            current=CFG.current_sane_max_a - 0.1,
        ),
        CFG,
    )
    assert not (f & FAULT_SENSOR_RANGE)
