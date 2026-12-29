// Keeps the device connected to the game and publishes what to show. Builds for the board and for a PC.
#pragma once
#include "sc_grpc_client.h"
#include "sc_link_state.h"
#include "sc_snapshot.h"

typedef struct {
    sc_link_status_t status;
    uint32_t retry_s;    // seconds to the next attempt; 0 while one runs
    sc_snapshot_t snap;  // all zero unless status is LIVE or STALE
} sc_session_view_t;

typedef struct {
    uint32_t (*now_ms)(void);
    uint32_t (*random)(void);
    void (*sleep_ms)(uint32_t ms);
    bool (*wifi_up)(void);
    bool (*take_retry)(void); // true once after the user asked for another attempt
    void (*publish)(const sc_session_view_t *view);
    bool (*stopped)(void);
} sc_session_env_t;

// Returns only when env->stopped() is true.
void sc_session_run(const sc_grpc_target_t *target, const sc_session_env_t *env);
