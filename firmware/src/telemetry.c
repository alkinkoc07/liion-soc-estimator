#include "telemetry.h"

#include <stdio.h>
#include <string.h>

#include "tx_ring.h"

#include "hardware/gpio.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"

#if UART_PORT_NUM == 0
#define UART_DEV uart0
#else
#define UART_DEV uart1
#endif

#define CMD_BUF_MAX 40

static char s_cmd[CMD_BUF_MAX];
static uint32_t s_cmd_len;
static tx_ring_t s_tx;

void telemetry_init(void) {
    uart_init(UART_DEV, UART_BAUD);
    gpio_set_function(PIN_UART_TX, GPIO_FUNC_UART);
    gpio_set_function(PIN_UART_RX, GPIO_FUNC_UART);
    uart_set_hw_flow(UART_DEV, false, false);
    uart_set_format(UART_DEV, 8, 1, UART_PARITY_NONE);
    uart_set_fifo_enabled(UART_DEV, true);
    s_cmd_len = 0;

    uart_puts(UART_DEV, "# liion-soc-estimator telemetry\r\n");
    uart_puts(UART_DEV, "t_s,pack_v,pack_i,cell1_v,cell2_v,cell3_v,cell4_v,temp_c,soc_est_pct,"
                        "soc_ref_pct,flags\r\n");
}

void telemetry_write(const telem_row_t *row) {
    char line[160];
    int n = snprintf(line, sizeof(line), "%.2f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.2f,%.2f,-1,%u\r\n",
                     (double) row->t_s, (double) row->pack_v, (double) row->pack_i,
                     (double) row->cell_v[0], (double) row->cell_v[1], (double) row->cell_v[2],
                     (double) row->cell_v[3], (double) row->temp_c, (double) row->soc_est_pct,
                     (unsigned) row->flags);
    if (n <= 0 || n >= (int) sizeof(line)) {
        return;
    }
    (void) tx_ring_push(&s_tx, line, (uint32_t) n);
}

void telemetry_pump(void) {
    char c;
    while (uart_is_writable(UART_DEV) && tx_ring_pop(&s_tx, &c)) {
        uart_putc_raw(UART_DEV, c);
    }
}

uint32_t telemetry_poll_command(char *buf, uint32_t buf_len) {
    while (uart_is_readable(UART_DEV)) {
        char c = uart_getc(UART_DEV);
        if (c == '\r' || c == '\n') {
            if (s_cmd_len == 0) {
                continue;
            }
            uint32_t copy = (s_cmd_len < buf_len - 1) ? s_cmd_len : buf_len - 1;
            memcpy(buf, s_cmd, copy);
            buf[copy] = '\0';
            s_cmd_len = 0;
            return copy;
        }
        if (s_cmd_len < CMD_BUF_MAX - 1) {
            s_cmd[s_cmd_len++] = c;
        } else {
            s_cmd_len = 0;
        }
    }
    return 0;
}
