#include "sc_grpc_frame.h"

#include <string.h>

void sc_grpc_rx_reset(sc_grpc_rx_t *rx) { rx->head_len = 0; rx->want = rx->got = 0; }

bool sc_grpc_rx_feed(sc_grpc_rx_t *rx, const uint8_t *data, size_t len, sc_grpc_message_fn fn, void *ctx)
{
    for (;;) {
        if (rx->head_len < 5) {
            if (!len) return true;
            rx->head[rx->head_len++] = *data++;
            len--;
            if (rx->head_len < 5) continue;
            rx->want = (uint32_t)rx->head[1] << 24 | (uint32_t)rx->head[2] << 16 | (uint32_t)rx->head[3] << 8 | rx->head[4];
            rx->got = 0;
            if (rx->head[0] != 0 || rx->want > SC_GRPC_MAX_MESSAGE) return false;
        }
        size_t n = rx->want - rx->got;
        if (n > len) n = len;
        if (n) memcpy(rx->body + rx->got, data, n);
        rx->got += n;
        data += n;
        len -= n;
        if (rx->got < rx->want) return true;
        fn(rx->body, rx->want, ctx);
        rx->head_len = 0;
    }
}
