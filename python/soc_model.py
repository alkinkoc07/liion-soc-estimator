"""Python mirror of firmware/src/coulomb_count.c and soc_estimator.c.

Kept close to the C so the host tests exercise the same logic and so a
replayed log produces the same estimate the firmware would.
"""

from __future__ import annotations

import math
from dataclasses import dataclass, field

from ocv_table import soc_from_ocv, soc_ocv_sensitivity


def _clamp(v: float, lo: float, hi: float) -> float:
    return lo if v < lo else hi if v > hi else v


def _lag_fraction(dt_s: float, tau_s: float) -> float:
    """Fraction of the way a first-order lag moves in one step of dt_s."""
    return -math.expm1(-dt_s / tau_s) if tau_s > 0.0 else 1.0


@dataclass
class CoulombCounter:
    """Mirror of coulomb_count.c. current > 0 == charging."""

    capacity_ah: float
    soc0_frac: float = 0.5
    eff_charge: float = 1.0
    eff_discharge: float = 1.0
    deadband_a: float = 0.0

    capacity_as: float = field(init=False)
    charge_as: float = field(init=False)

    def __post_init__(self) -> None:
        cap_ah = self.capacity_ah if self.capacity_ah > 0 else 1.0
        self.capacity_as = cap_ah * 3600.0
        self.charge_as = _clamp(self.soc0_frac, 0.0, 1.0) * self.capacity_as

    def set_soc(self, soc_frac: float) -> None:
        self.charge_as = _clamp(soc_frac, 0.0, 1.0) * self.capacity_as

    def update(self, current_a: float, dt_s: float) -> float:
        if dt_s <= 0.0:
            return self.soc()
        i = current_a
        if -self.deadband_a < i < self.deadband_a:
            i = 0.0
        eff = self.eff_charge if i >= 0.0 else self.eff_discharge
        self.charge_as = _clamp(self.charge_as + i * eff * dt_s, 0.0, self.capacity_as)
        return self.soc()

    def soc(self) -> float:
        return self.charge_as / self.capacity_as if self.capacity_as > 0 else 0.0


@dataclass
class SocEstimator:
    """Mirror of soc_estimator.c: coulomb counting + rested-OCV correction."""

    capacity_ah: float
    series_cells: int = 4
    soc0_frac: float = 0.5
    rest_current_a: float = 0.10
    rest_time_s: float = 300.0
    rest_filt_tau_s: float = 19.5
    correct_tau_s: float = 19.5
    min_sensitivity: float = 12.0
    eff_charge: float = 0.99
    eff_discharge: float = 1.0
    deadband_a: float = 0.02

    cc: CoulombCounter = field(init=False)
    i_rest_filt: float = field(default=0.0, init=False)
    primed: bool = field(default=False, init=False)
    rested_for_s: float = field(default=0.0, init=False)
    soc: float = field(init=False)
    last_ocv_soc: float = field(init=False)
    corrections: int = field(default=0, init=False)

    def __post_init__(self) -> None:
        self.cc = CoulombCounter(
            capacity_ah=self.capacity_ah,
            soc0_frac=self.soc0_frac,
            eff_charge=self.eff_charge,
            eff_discharge=self.eff_discharge,
            deadband_a=self.deadband_a,
        )
        self.soc = _clamp(self.soc0_frac, 0.0, 1.0)
        self.last_ocv_soc = self.soc

    def seed(self, soc_frac: float) -> None:
        s = _clamp(soc_frac, 0.0, 1.0)
        self.soc = s
        self.cc.set_soc(s)
        self.rested_for_s = 0.0

    def bootstrap_from_ocv(self, v_pack: float, i_pack: float) -> bool:
        """Seed SoC from OCV if the pack is resting at startup. Mirror of C."""
        if abs(i_pack) > self.rest_current_a:
            return False
        self.seed(soc_from_ocv(v_pack / self.series_cells))
        return True

    def update(self, v_pack: float, i_pack: float, dt_s: float) -> float:
        if dt_s <= 0.0:
            return self.soc

        self.soc = self.cc.update(i_pack, dt_s)

        mag = abs(i_pack)
        if not self.primed:
            self.i_rest_filt = mag
            self.primed = True
        else:
            self.i_rest_filt += _lag_fraction(dt_s, self.rest_filt_tau_s) * (mag - self.i_rest_filt)
        if self.i_rest_filt <= self.rest_current_a and mag <= 2.0 * self.rest_current_a:
            self.rested_for_s += dt_s
        else:
            self.rested_for_s = 0.0

        if self.rest_time_s > 0.0 and self.rested_for_s >= self.rest_time_s:
            cell_ocv = v_pack / self.series_cells
            sens = soc_ocv_sensitivity(cell_ocv)
            self.last_ocv_soc = soc_from_ocv(cell_ocv)
            if 0.0 < sens <= self.min_sensitivity:
                self.soc = _clamp(
                    self.soc
                    + _lag_fraction(dt_s, self.correct_tau_s) * (self.last_ocv_soc - self.soc),
                    0.0,
                    1.0,
                )
                self.cc.set_soc(self.soc)
                self.corrections += 1

        return self.soc
