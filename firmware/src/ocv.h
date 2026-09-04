/* ocv.h — open-circuit-voltage <-> state-of-charge lookup (pure C, host-testable).
 *
 * A monotonic per-cell OCV(SoC) table with piecewise-linear interpolation in
 * both directions. The table is a GENERIC, ILLUSTRATIVE Li-ion rest curve —
 * it is not taken from a specific cell datasheet. Replace it with your own
 * characterisation (see docs/ocv-methodology.md).
 *
 * No Pico SDK dependencies.
 */
#ifndef SOC_OCV_H
#define SOC_OCV_H

#include <stddef.h>

/* Number of points in the built-in table. */
size_t ocv_table_size(void);

/* Access the built-in table (soc in [0,1], ocv in volts, strictly increasing). */
float ocv_table_soc(size_t i);
float ocv_table_ocv(size_t i);

/* Per-cell OCV [V] for a given SoC fraction [0,1]. Clamped at the ends. */
float ocv_from_soc(float soc_frac);

/* SoC fraction [0,1] for a given per-cell rest OCV [V]. Clamped at the ends.
 * Because the curve is flat in the mid-SoC region, a small OCV error maps to
 * a large SoC error there — see docs/ocv-methodology.md. */
float soc_from_ocv(float cell_ocv_v);

/* Local sensitivity dSoC/dOCV [1/V] at a given OCV, from the table slope.
 * Useful to gate OCV corrections where the curve is too flat to trust. */
float soc_ocv_sensitivity(float cell_ocv_v);

#endif /* SOC_OCV_H */
