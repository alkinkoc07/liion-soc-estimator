"""Python mirror of firmware/src/faults.c.

Stateless evaluation plus a latching monitor. Thresholds are passed in
explicitly (as in the C) so the logic is testable without config.h.
"""

from __future__ import annotations

from dataclasses import dataclass, field

FAULT_NONE = 0
FAULT_CELL_OV = 1 << 0
FAULT_CELL_UV = 1 << 1
FAULT_IMBALANCE = 1 << 2
FAULT_OVER_TEMP = 1 << 3
FAULT_UNDER_TEMP_CHARGE = 1 << 4
FAULT_SENSOR_RANGE = 1 << 5


@dataclass
class FaultCfg:
    cell_ov_v: float = 4.25
    cell_uv_v: float = 2.80
    imbalance_v: float = 0.050
    over_temp_c: float = 60.0
    under_temp_charge_c: float = 0.0
    cell_v_sane_min: float = 1.00
    cell_v_sane_max: float = 5.00
    temp_sane_min_c: float = -40.0
    temp_sane_max_c: float = 125.0
    current_sane_max_a: float = 60.0


@dataclass
class FaultInputs:
    cell_v: list[float]
    pack_temp_c: float
    pack_current_a: float  # > 0 charging


def imbalance_v(inp: FaultInputs) -> float:
    if len(inp.cell_v) < 2:
        return 0.0
    return max(inp.cell_v) - min(inp.cell_v)


def evaluate(inp: FaultInputs, cfg: FaultCfg) -> int:
    f = FAULT_NONE

    for v in inp.cell_v:
        if v < cfg.cell_v_sane_min or v > cfg.cell_v_sane_max:
            f |= FAULT_SENSOR_RANGE
            continue
        if v > cfg.cell_ov_v:
            f |= FAULT_CELL_OV
        if v < cfg.cell_uv_v:
            f |= FAULT_CELL_UV

    if inp.pack_temp_c < cfg.temp_sane_min_c or inp.pack_temp_c > cfg.temp_sane_max_c:
        f |= FAULT_SENSOR_RANGE
    else:
        if inp.pack_temp_c > cfg.over_temp_c:
            f |= FAULT_OVER_TEMP
        if inp.pack_current_a > 0.0 and inp.pack_temp_c < cfg.under_temp_charge_c:
            f |= FAULT_UNDER_TEMP_CHARGE

    if abs(inp.pack_current_a) > cfg.current_sane_max_a:
        f |= FAULT_SENSOR_RANGE

    if not (f & FAULT_SENSOR_RANGE) and len(inp.cell_v) >= 2 and imbalance_v(inp) > cfg.imbalance_v:
        f |= FAULT_IMBALANCE

    return f


@dataclass
class FaultMonitor:
    latched: int = field(default=FAULT_NONE, init=False)

    def update(self, inp: FaultInputs, cfg: FaultCfg) -> int:
        self.latched |= evaluate(inp, cfg)
        return self.latched

    def clear(self, inp: FaultInputs, cfg: FaultCfg) -> bool:
        if evaluate(inp, cfg) != FAULT_NONE:
            return False
        self.latched = FAULT_NONE
        return True
