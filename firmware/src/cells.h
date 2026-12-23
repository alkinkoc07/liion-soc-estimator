/* cells.h — cell voltages from cumulative tap voltages (pure C, host-testable).
 *
 * Tap k is the voltage from pack negative to the top of cell k, so each cell is
 * the difference between its tap and the one below.
 */
#ifndef SOC_CELLS_H
#define SOC_CELLS_H

static inline void cells_from_taps(const float *tap_v, float *cell_v, int n) {
    float below = 0.0f;
    for (int c = 0; c < n; c++) {
        cell_v[c] = tap_v[c] - below;
        below = tap_v[c];
    }
}

#endif /* SOC_CELLS_H */
