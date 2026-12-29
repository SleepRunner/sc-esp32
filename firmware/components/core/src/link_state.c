#include "sc_link_state.h"

#include <string.h>

// Wrap-safe "a is at or after b".
static bool reached(uint32_t a, uint32_t b) { return (int32_t)(a - b) >= 0; }

void sc_link_init(sc_link_state_t *l, uint32_t now)
{
    memset(l, 0, sizeof *l);
    l->retry_at = now;
}

void sc_link_wifi(sc_link_state_t *l, bool up, uint32_t now)
{
    if (up && !l->wifi) {
        l->attempt = 0;
        l->retry_at = now;
    }
    l->wifi = up;
}

void sc_link_opened(sc_link_state_t *l, uint32_t now)
{
    l->open = true;
    l->opened_at = now;
    l->has_frame = l->in_play = l->has_actor = false;
}

void sc_link_closed(sc_link_state_t *l, int grpc_status, uint32_t rnd, uint32_t now)
{
    // A session that ends at once does not count as a success, or the retries would never slow down.
    if (l->open && now - l->opened_at >= 1000) l->attempt = 0;
    l->open = l->has_frame = l->has_actor = l->in_play = false;
    if (grpc_status == SC_GRPC_UNAUTHENTICATED) {
        l->rejected = true;
        return;
    }
    uint32_t base = l->attempt >= 5 ? 30000 : 1000u << l->attempt;
    if (l->attempt < 5) l->attempt++;
    l->retry_at = now + base * 4 / 5 + rnd % (base * 2 / 5 + 1);
}

void sc_link_frame(sc_link_state_t *l, const sc_snapshot_t *s, uint32_t now)
{
    if (!l->has_frame || !s->has_header || s->sequence != l->sequence) l->frame_at = now;
    l->has_frame = true;
    l->sequence = s->sequence;
    l->has_actor = s->has_actor;
    l->in_play = s->has_actor && (!s->has_game || s->game_state == SC_GAME_IN_GAME);
}

void sc_link_user_retry(sc_link_state_t *l, uint32_t now)
{
    if (!l->rejected) return;
    l->rejected = false;
    l->retry_at = now;
}

bool sc_link_should_dial(const sc_link_state_t *l, uint32_t now)
{
    return l->wifi && !l->open && !l->rejected && reached(now, l->retry_at);
}

sc_link_status_t sc_link_status(const sc_link_state_t *l, uint32_t now)
{
    if (!l->wifi) return SC_LINK_NO_WIFI;
    if (l->rejected) return SC_LINK_BAD_PASSPHRASE;
    if (!l->open) return SC_LINK_OFFLINE;
    if (!l->has_actor) return SC_LINK_WAITING;
    if (l->in_play && now - l->frame_at >= SC_STALE_AFTER_MS) return SC_LINK_STALE;
    return SC_LINK_LIVE;
}

uint32_t sc_link_retry_in_ms(const sc_link_state_t *l, uint32_t now)
{
    return reached(now, l->retry_at) ? 0 : l->retry_at - now;
}
