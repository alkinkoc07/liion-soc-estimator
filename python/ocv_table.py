"""Python mirror of firmware/src/ocv.c.

GENERIC / ILLUSTRATIVE per-cell OCV(SoC) rest curve for a Li-ion cell.
Strictly increasing in both columns. NOT from a specific datasheet.
Characterise your own cells (docs/ocv-methodology.md) and replace this.
"""

from __future__ import annotations

# (soc_fraction, ocv_volts) — keep in lock-step with firmware/src/ocv.c
TABLE: list[tuple[float, float]] = [
    (0.00, 3.000),
    (0.05, 3.350),
    (0.10, 3.500),
    (0.20, 3.600),
    (0.30, 3.670),
    (0.40, 3.730),
    (0.50, 3.800),
    (0.60, 3.880),
    (0.70, 3.960),
    (0.80, 4.050),
    (0.90, 4.130),
    (1.00, 4.200),
]


def _lerp(x0: float, y0: float, x1: float, y1: float, x: float) -> float:
    if x1 == x0:
        return y0
    return y0 + (y1 - y0) * (x - x0) / (x1 - x0)


def ocv_from_soc(soc_frac: float) -> float:
    """Per-cell OCV [V] for a SoC fraction [0,1], clamped at the ends."""
    if soc_frac <= TABLE[0][0]:
        return TABLE[0][1]
    if soc_frac >= TABLE[-1][0]:
        return TABLE[-1][1]
    for i in range(1, len(TABLE)):
        if soc_frac <= TABLE[i][0]:
            return _lerp(TABLE[i - 1][0], TABLE[i - 1][1], TABLE[i][0], TABLE[i][1], soc_frac)
    return TABLE[-1][1]


def soc_from_ocv(cell_ocv_v: float) -> float:
    """SoC fraction [0,1] for a per-cell rest OCV [V], clamped at the ends."""
    if cell_ocv_v <= TABLE[0][1]:
        return TABLE[0][0]
    if cell_ocv_v >= TABLE[-1][1]:
        return TABLE[-1][0]
    for i in range(1, len(TABLE)):
        if cell_ocv_v <= TABLE[i][1]:
            return _lerp(TABLE[i - 1][1], TABLE[i - 1][0], TABLE[i][1], TABLE[i][0], cell_ocv_v)
    return TABLE[-1][0]


def soc_ocv_sensitivity(cell_ocv_v: float) -> float:
    """Local dSoC/dOCV [1/V] from the table slope (0 outside the table)."""
    if cell_ocv_v <= TABLE[0][1] or cell_ocv_v >= TABLE[-1][1]:
        return 0.0
    for i in range(1, len(TABLE)):
        if cell_ocv_v <= TABLE[i][1]:
            d_ocv = TABLE[i][1] - TABLE[i - 1][1]
            d_soc = TABLE[i][0] - TABLE[i - 1][0]
            return d_soc / d_ocv if d_ocv > 0 else 0.0
    return 0.0
