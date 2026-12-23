/* telemetry.h — CSV telemetry over UART for offline analysis.
 *
 * Serial format (one row per logged sample, header emitted once at boot):
 *   t_s,pack_v,pack_i,cell1_v,cell2_v,cell3_v,cell4_v,temp_c,soc_est_pct,soc_ref_pct,flags
 *
 * `soc_ref_pct` is always -1 from the firmware (it only exists in the
 * synthetic data/ logs, where it is ground truth). This keeps the column
 * layout identical so python/replay_log.py can consume either.
 */
#ifndef SOC_TELEMETRY_H
#define SOC_TELEMETRY_H

#include <stdint.h>

#include "config.h"

typedef struct {
    float t_s;
    float pack_v;
    float pack_i;
    float cell_v[PACK_SERIES_CELLS];
    float temp_c;
    float soc_est_pct;
    uint16_t flags;
} telem_row_t;

void telemetry_init(void);

/* Queue one row without blocking. Drops the whole row if the queue is full. */
void telemetry_write(const telem_row_t *row);

/* Move queued bytes into the UART FIFO. Call often from the main loop. */
void telemetry_pump(void);

/* Poll for one newline-terminated host command; returns bytes copied (0 = none). */
uint32_t telemetry_poll_command(char *buf, uint32_t buf_len);

#endif /* SOC_TELEMETRY_H */
