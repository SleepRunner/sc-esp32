// Runs the device's own connection code on a PC and prints what the device would know.
//   link_probe HOST PORT PASSPHRASE SECONDS [RETRY_AT_SECONDS]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "sc_session.h"

static uint32_t t0, limit, retry_at;

static uint32_t now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}
static uint32_t rnd(void) { return (uint32_t)rand(); }
static void sleep_ms(uint32_t ms) { nanosleep(&(struct timespec){ms / 1000, ms % 1000 * 1000000L}, NULL); }
static bool wifi_up(void) { return true; }
static bool stopped(void) { return now_ms() - t0 > limit; }
static bool take_retry(void)
{
    if (!retry_at || now_ms() - t0 < retry_at) return false;
    retry_at = 0;
    return true;
}

static void publish(const sc_session_view_t *v)
{
    static const char *const names[] = {"NO_WIFI", "OFFLINE", "BAD_PASSPHRASE", "WAITING", "LIVE", "STALE"};
    static int last = -1;
    static uint32_t shown;
    uint32_t t = now_ms() - t0;
    if ((int)v->status == last && t - shown < 1000) return;
    last = (int)v->status;
    shown = t;
    printf("%5u %s", t, names[v->status]);
    if (v->status >= SC_LINK_LIVE)
        printf(" seq=%llu player=%s place=%s vehicle=%d ship=%s speed=%.0f heart=%.0f life=%d", (unsigned long long)v->snap.sequence,
               v->snap.player, v->snap.place, v->snap.has_vehicle, v->snap.ship, v->snap.speed.value, v->snap.heart_rate, v->snap.life);
    printf("\n");
    fflush(stdout);
}

int main(int argc, char **argv)
{
    if (argc < 5) {
        fprintf(stderr, "usage: %s HOST PORT PASSPHRASE SECONDS [RETRY_AT_SECONDS]\n", argv[0]);
        return 2;
    }
    t0 = now_ms();
    limit = (uint32_t)(atof(argv[4]) * 1000);
    retry_at = argc > 5 ? (uint32_t)(atof(argv[5]) * 1000) : 0;
    static const sc_session_env_t env = {now_ms, rnd, sleep_ms, wifi_up, take_retry, publish, stopped};
    sc_session_run(&(sc_grpc_target_t){argv[1], (uint16_t)atoi(argv[2]), argv[3]}, &env);
    return 0;
}
