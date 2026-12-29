#include "sc_session.h"

#include <string.h>

typedef struct {
    const sc_session_env_t *env;
    sc_link_state_t link;
    sc_life_t life;
    sc_session_view_t view;
    sc_snapshot_t latest, incoming;
} session_t;

static void publish(session_t *s)
{
    uint32_t now = s->env->now_ms();
    s->view.status = sc_link_status(&s->link, now);
    s->view.retry_s = (sc_link_retry_in_ms(&s->link, now) + 999) / 1000;
    if (s->view.status >= SC_LINK_LIVE) s->view.snap = s->latest;
    else memset(&s->view.snap, 0, sizeof s->view.snap);
    s->env->publish(&s->view);
}

static void on_opened(void *ctx)
{
    session_t *s = ctx;
    memset(&s->life, 0, sizeof s->life);
    sc_link_opened(&s->link, s->env->now_ms());
    publish(s);
}

static void on_message(const uint8_t *data, size_t len, void *ctx)
{
    session_t *s = ctx;
    if (!sc_snapshot_decode(data, len, &s->incoming)) return; // the next frame will do
    sc_life_update(&s->life, &s->incoming);
    s->latest = s->incoming;
    sc_link_frame(&s->link, &s->latest, s->env->now_ms());
    publish(s);
}

static bool on_poll(void *ctx)
{
    session_t *s = ctx;
    publish(s);
    return s->env->wifi_up() && !s->env->stopped();
}

void sc_session_run(const sc_grpc_target_t *target, const sc_session_env_t *env)
{
    static session_t s; // too big for a task stack
    static const sc_grpc_callbacks_t cb = {on_opened, on_message, on_poll};
    memset(&s, 0, sizeof s);
    s.env = env;
    sc_link_init(&s.link, env->now_ms());
    while (!env->stopped()) {
        sc_link_wifi(&s.link, env->wifi_up(), env->now_ms());
        if (env->take_retry()) sc_link_user_retry(&s.link, env->now_ms());
        publish(&s);
        if (sc_link_should_dial(&s.link, env->now_ms())) {
            int status = sc_grpc_telemetry_stream(target, &cb, &s);
            env->take_retry(); // a press during the call is not a request for another one
            sc_link_closed(&s.link, status, env->random(), env->now_ms());
        } else {
            env->sleep_ms(100);
        }
    }
}
