// Cuts the body of a gRPC response into messages.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SC_GRPC_MAX_MESSAGE (16 * 1024)

typedef void (*sc_grpc_message_fn)(const uint8_t *data, size_t len, void *ctx);

typedef struct {
    uint8_t head[5];
    uint8_t head_len;
    uint32_t want, got;
    uint8_t body[SC_GRPC_MAX_MESSAGE];
} sc_grpc_rx_t;

void sc_grpc_rx_reset(sc_grpc_rx_t *rx);
// Returns false when the stream cannot go on: a compressed or an oversized message.
bool sc_grpc_rx_feed(sc_grpc_rx_t *rx, const uint8_t *data, size_t len, sc_grpc_message_fn fn, void *ctx);
