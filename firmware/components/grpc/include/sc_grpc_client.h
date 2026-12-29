// The one gRPC call this device makes: TelemetryStream. Builds for the board and for a PC.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *host;
    uint16_t port;
    const char *passphrase; // may be empty
} sc_grpc_target_t;

typedef struct {
    // The game answered as an HTTP/2 server. A game in the main menu may send nothing after this.
    void (*opened)(void *ctx);
    void (*message)(const uint8_t *data, size_t len, void *ctx);
    // Called at least four times a second. Returning false ends the call.
    bool (*keep_going)(void *ctx);
} sc_grpc_callbacks_t;

#define SC_GRPC_NO_STATUS (-1)

// Runs one call and returns when it ends: its gRPC status, or SC_GRPC_NO_STATUS when there is none.
int sc_grpc_telemetry_stream(const sc_grpc_target_t *target, const sc_grpc_callbacks_t *cb, void *ctx);
