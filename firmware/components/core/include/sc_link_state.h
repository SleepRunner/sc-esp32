// Decides when to dial the game and what to tell the player. Has no clock and no sockets.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "sc_snapshot.h"

typedef enum {
    SC_LINK_NO_WIFI,
    SC_LINK_OFFLINE, // also while dialling for the first time
    SC_LINK_BAD_PASSPHRASE,
    SC_LINK_WAITING, // connected, but there is no character yet
    SC_LINK_LIVE,
    SC_LINK_STALE,
} sc_link_status_t;

#define SC_STALE_AFTER_MS 5000
#define SC_GRPC_UNAUTHENTICATED 16

typedef struct {
    bool wifi, open, rejected, has_frame, in_play, has_actor;
    uint8_t attempt;
    uint32_t opened_at, retry_at, frame_at;
    uint64_t sequence;
} sc_link_state_t;

void sc_link_init(sc_link_state_t *l, uint32_t now);
void sc_link_wifi(sc_link_state_t *l, bool up, uint32_t now);
void sc_link_opened(sc_link_state_t *l, uint32_t now);
// grpc_status is -1 when the call never got one. rnd is any random number, for the jitter.
void sc_link_closed(sc_link_state_t *l, int grpc_status, uint32_t rnd, uint32_t now);
void sc_link_frame(sc_link_state_t *l, const sc_snapshot_t *s, uint32_t now);
void sc_link_user_retry(sc_link_state_t *l, uint32_t now);
bool sc_link_should_dial(const sc_link_state_t *l, uint32_t now);
sc_link_status_t sc_link_status(const sc_link_state_t *l, uint32_t now);
uint32_t sc_link_retry_in_ms(const sc_link_state_t *l, uint32_t now);
