"""OCV <-> SoC interpolation (mirror of firmware/src/ocv.c)."""

import pytest

from ocv_table import TABLE, ocv_from_soc, soc_from_ocv, soc_ocv_sensitivity


def test_table_strictly_increasing_both_columns():
    for i in range(1, len(TABLE)):
        assert TABLE[i][0] > TABLE[i - 1][0]
        assert TABLE[i][1] > TABLE[i - 1][1]


@pytest.mark.parametrize("soc,ocv", TABLE)
def test_table_points_reproduce_exactly(soc, ocv):
    assert ocv_from_soc(soc) == pytest.approx(ocv, abs=1e-6)
    assert soc_from_ocv(ocv) == pytest.approx(soc, abs=1e-6)


def test_midpoint_interpolation_is_linear():
    # between (0.50, 3.800) and (0.60, 3.880)
    assert ocv_from_soc(0.55) == pytest.approx((3.800 + 3.880) / 2, abs=1e-6)
    assert soc_from_ocv((3.800 + 3.880) / 2) == pytest.approx(0.55, abs=1e-6)


def test_clamps_below_and_above_range():
    lo_soc, lo_ocv = TABLE[0]
    hi_soc, hi_ocv = TABLE[-1]
    assert ocv_from_soc(-1.0) == pytest.approx(lo_ocv)
    assert ocv_from_soc(2.0) == pytest.approx(hi_ocv)
    assert soc_from_ocv(0.0) == pytest.approx(lo_soc)
    assert soc_from_ocv(9.9) == pytest.approx(hi_soc)


@pytest.mark.parametrize("soc", [0.03, 0.17, 0.42, 0.669, 0.81, 0.955])
def test_roundtrip_soc_ocv_soc(soc):
    assert soc_from_ocv(ocv_from_soc(soc)) == pytest.approx(soc, abs=1e-6)


def test_monotonic_between_table_points():
    prev = -1.0
    x = 0.0
    while x <= 1.0:
        v = ocv_from_soc(x)
        assert v >= prev
        prev = v
        x += 0.001


def test_sensitivity_positive_inside_range_zero_outside():
    assert soc_ocv_sensitivity(3.75) > 0.0
    assert soc_ocv_sensitivity(TABLE[0][1] - 0.1) == 0.0
    assert soc_ocv_sensitivity(TABLE[-1][1] + 0.1) == 0.0


def test_sensitivity_matches_local_slope():
    # segment (0.40,3.730)-(0.50,3.800): dSoC/dOCV = 0.1 / 0.07
    assert soc_ocv_sensitivity(3.76) == pytest.approx(0.1 / 0.07, rel=1e-6)
