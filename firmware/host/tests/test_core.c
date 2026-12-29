#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sc_buttons.h"
#include "sc_format.h"
#include "sc_grpc_frame.h"
#include "sc_link_state.h"
#include "sc_settings.h"

static int failed, checks;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("%s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define STR(a, b) do { checks++; if (strcmp((a), (b))) { failed++; printf("%s:%d: got \"%s\", want \"%s\"\n", __FILE__, __LINE__, (a), (b)); } } while (0)
#define NEAR(a, b) CHECK(fabsf((float)(a) - (float)(b)) < 0.001f)

static const char *dir;
static uint8_t raw[65536];
static sc_snapshot_t s;

static size_t load(const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s.bin", dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) { printf("no %s\n", path); exit(1); }
    size_t n = fread(raw, 1, sizeof raw, f);
    fclose(f);
    return n;
}
static bool decode(const char *name) { return sc_snapshot_decode(raw, load(name), &s); }

static void check_flight(void)
{
    CHECK(s.has_header && s.sequence == 7 && s.game_state == SC_GAME_IN_GAME);
    CHECK(s.has_vehicle && s.has_actor && s.has_weapons);
    STR(s.ship, "Drake Corsair");
    NEAR(s.hull.value, 0.97);
    CHECK(s.shields.has && s.face_count == 4);
    NEAR(s.faces[2], 0.18);
    NEAR(s.hydrogen.value, 0.89);
    NEAR(s.quantum_fuel.value, 0.83);
    CHECK(s.altitude.has && s.g_force.has && s.gear == SC_DEPLOY_RETRACTED);
    NEAR(s.boost.value, 0.72);
    CHECK(s.has_mode && s.mode == SC_MODE_SCM && !s.mode_spooled);
    CHECK(s.ann[1] == SC_ANN_MINOR && s.ann[3] == SC_ANN_MAJOR_FLASH && s.power_on == 9);
    CHECK(s.has_doors && !s.doors_open && !s.doors_locked && s.lights);
    CHECK(s.qt == SC_QT_ALIGNING && !s.qt_eta.has);
    STR(s.qt_destination, "Port Tressler");
    CHECK(s.weapons_ready == 3 && s.weapons_total == 4);
    STR(s.player, "Kade_Ashford");
    CHECK(s.balance == 1250400 && s.loco == SC_LOCO_SEATED && !s.armistice && s.breathable);
    STR(s.place, "Port Tressler");
    STR(s.path, "Stanton › microTech");
    STR(s.jurisdiction, "microTech");
}

static void test_decode(void)
{
    CHECK(sc_snapshot_decode(raw, 0, &s) && !s.has_actor && !s.has_vehicle);
    CHECK(decode("flight"));
    check_flight();
    CHECK(decode("unknown"));
    check_flight();
    CHECK(decode("foot") && s.has_actor && !s.has_vehicle && s.loco == SC_LOCO_FOOT);
    CHECK(decode("menu") && !s.has_actor && s.game_state == SC_GAME_FRONT_END);

    CHECK(decode("long"));
    CHECK(strlen(s.ship) == 62); // whole two-byte letters only
    CHECK(s.weapons_total == 24 && s.face_count == 4 && s.mode == SC_MODE_NONE && !isnan(s.speed.value));
    STR(s.place, "Place number 19");
    CHECK(strlen(s.path) < sizeof s.path && !strncmp(s.path, "Stanton › microTech › Port Tressler", 38));

    // Damaged input must be refused or read, never crash. The sanitizers watch.
    size_t n = load("flight");
    uint8_t *copy = malloc(n);
    int refused = 0;
    for (size_t cut = 0; cut < n; cut++) {
        uint8_t *part = malloc(cut ? cut : 1);
        memcpy(part, raw, cut);
        refused += !sc_snapshot_decode(part, cut, &s);
        free(part);
    }
    CHECK(refused > (int)n / 2);
    srand(1);
    for (int i = 0; i < 100000; i++) {
        memcpy(copy, raw, n);
        for (int k = rand() % 6; k >= 0; k--) copy[(size_t)rand() % n] = (uint8_t)rand();
        sc_snapshot_decode(copy, n, &s);
    }
    free(copy);
}

static void test_life(void)
{
    sc_life_t l = {0};
    decode("dead"), sc_life_update(&l, &s);
    CHECK(s.life == SC_LIFE_DEAD);
    decode("foot"), sc_life_update(&l, &s);
    CHECK(s.life == SC_LIFE_DEAD);
    decode("respawn"), sc_life_update(&l, &s);
    CHECK(s.life == SC_LIFE_ALIVE);
    decode("dead_respawn"), sc_life_update(&l, &s);
    CHECK(s.life == SC_LIFE_ALIVE);
    decode("downed"), s.health.current = 10, sc_life_update(&l, &s);
    CHECK(s.life == SC_LIFE_DOWNED);
    decode("foot"), s.health.current = 5, sc_life_update(&l, &s);
    CHECK(s.life == SC_LIFE_DOWNED);
    decode("foot"), s.health.current = 20, sc_life_update(&l, &s);
    CHECK(s.life == SC_LIFE_ALIVE);
    decode("dead"), sc_life_update(&l, &s);
    decode("menu"), sc_life_update(&l, &s);
    CHECK(s.life == SC_LIFE_ALIVE);
}

static int messages;
static size_t last_len;
static uint8_t last_byte;
static void on_message(const uint8_t *d, size_t n, void *ctx)
{
    (void)ctx;
    messages++;
    last_len = n;
    if (n) last_byte = d[n - 1];
}

static void test_grpc(void)
{
    static sc_grpc_rx_t rx;
    static uint8_t big[SC_GRPC_MAX_MESSAGE + 5];
    const uint8_t three[] = {0, 0, 0, 0, 2, 7, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 9};
    sc_grpc_rx_reset(&rx);
    CHECK(sc_grpc_rx_feed(&rx, three, sizeof three, on_message, NULL) && messages == 3 && last_len == 1 && last_byte == 9);
    messages = 0;
    for (size_t i = 0; i < sizeof three; i++) CHECK(sc_grpc_rx_feed(&rx, three + i, 1, on_message, NULL));
    CHECK(messages == 3 && last_byte == 9);
    big[3] = SC_GRPC_MAX_MESSAGE >> 8;
    CHECK(sc_grpc_rx_feed(&rx, big, sizeof big, on_message, NULL) && messages == 4 && last_len == SC_GRPC_MAX_MESSAGE);
    big[4] = 1;
    CHECK(!sc_grpc_rx_feed(&rx, big, 5, on_message, NULL));
    sc_grpc_rx_reset(&rx);
    CHECK(!sc_grpc_rx_feed(&rx, (uint8_t[]){1, 0, 0, 0, 0}, 5, on_message, NULL));
}

static void frame(sc_link_state_t *l, uint64_t seq, bool actor, sc_game_state_t g, uint32_t now)
{
    sc_snapshot_t f = {.has_header = true, .sequence = seq, .has_actor = actor, .has_game = true, .game_state = g};
    sc_link_frame(l, &f, now);
}

static void test_link(void)
{
    sc_link_state_t l;
    uint32_t t = 0xFFFFF000u; // the clock wraps during the test
    sc_link_init(&l, t);
    CHECK(sc_link_status(&l, t) == SC_LINK_NO_WIFI && !sc_link_should_dial(&l, t));
    sc_link_wifi(&l, true, t);
    CHECK(sc_link_status(&l, t) == SC_LINK_OFFLINE && sc_link_should_dial(&l, t));

    static const uint32_t base[] = {1000, 2000, 4000, 8000, 16000, 30000, 30000};
    for (int i = 0; i < 7; i++) {
        sc_link_closed(&l, -1, (uint32_t)rand(), t);
        uint32_t w = sc_link_retry_in_ms(&l, t);
        CHECK(w >= base[i] * 4 / 5 && w <= base[i] * 6 / 5 && !sc_link_should_dial(&l, t));
        t += w;
        CHECK(sc_link_should_dial(&l, t) && sc_link_retry_in_ms(&l, t) == 0);
    }
    sc_link_opened(&l, t); // too short to count as a success
    sc_link_closed(&l, 14, 0, t += 10);
    CHECK(sc_link_retry_in_ms(&l, t) == 24000);
    sc_link_opened(&l, t);
    CHECK(sc_link_status(&l, t + 60000) == SC_LINK_WAITING && !sc_link_should_dial(&l, t + 60000));

    frame(&l, 1, false, SC_GAME_FRONT_END, t);
    CHECK(sc_link_status(&l, t + 60000) == SC_LINK_WAITING);
    frame(&l, 2, true, SC_GAME_IN_GAME, t);
    CHECK(sc_link_status(&l, t) == SC_LINK_LIVE);
    frame(&l, 2, true, SC_GAME_IN_GAME, t + 4900);
    CHECK(sc_link_status(&l, t + 4999) == SC_LINK_LIVE && sc_link_status(&l, t + 5000) == SC_LINK_STALE);
    frame(&l, 3, true, SC_GAME_IN_GAME, t += 7000);
    CHECK(sc_link_status(&l, t) == SC_LINK_LIVE);
    frame(&l, 4, true, SC_GAME_LOADING, t);
    CHECK(sc_link_status(&l, t + 9000) == SC_LINK_LIVE);

    sc_link_closed(&l, 14, 0, t);
    CHECK(sc_link_status(&l, t) == SC_LINK_OFFLINE && sc_link_retry_in_ms(&l, t) == 800);
    sc_link_closed(&l, SC_GRPC_UNAUTHENTICATED, 0, t);
    CHECK(sc_link_status(&l, t) == SC_LINK_BAD_PASSPHRASE && !sc_link_should_dial(&l, t + 1000000));
    sc_link_user_retry(&l, t);
    CHECK(sc_link_should_dial(&l, t));
    sc_link_wifi(&l, false, t);
    CHECK(sc_link_status(&l, t) == SC_LINK_NO_WIFI && !sc_link_should_dial(&l, t));
}

static uint32_t clk;
static sc_buttons_t b;
static int seen[4];
static void hold(bool p, bool n, uint32_t ms)
{
    for (uint32_t end = clk + ms; clk < end; clk += 5) seen[sc_buttons_poll(&b, p, n, clk)]++;
}
#define SEEN(p, n, st) (seen[SC_BTN_PREV] == (p) && seen[SC_BTN_NEXT] == (n) && seen[SC_BTN_SETUP] == (st))

static void test_buttons(void)
{
    hold(false, true, 80), hold(false, false, 80);
    CHECK(SEEN(0, 1, 0));
    for (int i = 0; i < 6; i++) hold(true, false, 5), hold(false, false, 5); // bounce
    CHECK(SEEN(0, 1, 0));
    hold(true, false, 80);
    for (int i = 0; i < 4; i++) hold(false, false, 5), hold(true, false, 5);
    hold(false, false, 80);
    CHECK(SEEN(1, 1, 0));
    hold(true, false, 50), hold(true, true, 1500);
    CHECK(sc_buttons_hold_percent(&b, clk) > 40 && sc_buttons_hold_percent(&b, clk) < 55);
    hold(false, true, 50), hold(true, true, 4000), hold(false, false, 100);
    CHECK(SEEN(1, 1, 0) && sc_buttons_hold_percent(&b, clk) == 0);
    hold(true, true, 5000), hold(true, false, 50), hold(false, false, 100);
    CHECK(SEEN(1, 1, 1));
    hold(true, false, 60), hold(false, false, 60);
    CHECK(SEEN(2, 1, 1));
}

#define V(x) ((sc_optf_t){true, (x)})
static void test_format(void)
{
    char t[64];
    const sc_optf_t none = {0};
    CHECK(sc_level_integrity(V(0.5f)) == SC_LEVEL_OK && sc_level_integrity(V(0.42f)) == SC_LEVEL_WARN);
    CHECK(sc_level_integrity(V(0.25f)) == SC_LEVEL_WARN && sc_level_integrity(V(0.249f)) == SC_LEVEL_CRIT);
    CHECK(sc_level_fuel(V(0.2f)) == SC_LEVEL_OK && sc_level_fuel(V(0.19f)) == SC_LEVEL_WARN && sc_level_fuel(V(0.09f)) == SC_LEVEL_CRIT);
    CHECK(sc_level_fuel(none) == SC_LEVEL_NONE);
    CHECK(!sc_gauge_ratio((sc_gauge_t){true, 5, 0}).has && !sc_gauge_ratio((sc_gauge_t){0}).has);
    NEAR(sc_gauge_ratio((sc_gauge_t){true, 50, 100}).value, 0.5);
#define FMT(fn, want, ...) do { fn(t, sizeof t, __VA_ARGS__); STR(t, want); } while (0)
    FMT(sc_fmt_percent, "--", none);
    FMT(sc_fmt_percent, "42%", V(0.42f));
    FMT(sc_fmt_percent, "99%", V(0.998f));
    FMT(sc_fmt_percent, "1%", V(0.002f));
    FMT(sc_fmt_percent, "100%", V(1));
    FMT(sc_fmt_percent, "0%", V(0));
    FMT(sc_fmt_speed, "167 m/s", V(167.2f), SC_LANG_EN);
    FMT(sc_fmt_speed, "167 м/с", V(167.2f), SC_LANG_RU);
    FMT(sc_fmt_speed, "150000 km/s", V(1.5e8f), SC_LANG_EN);
    FMT(sc_fmt_distance, "--", none, SC_LANG_EN);
    FMT(sc_fmt_distance, "0 m", V(0), SC_LANG_EN);
    FMT(sc_fmt_distance, "2.4 km", V(2400), SC_LANG_EN);
    FMT(sc_fmt_distance, "123 km", V(123456), SC_LANG_EN);
    FMT(sc_fmt_eta, "2:05", V(125));
    FMT(sc_fmt_eta, "1:00:00", V(3600));
    FMT(sc_fmt_eta, "--", none);
    FMT(sc_fmt_money, "1 250 400 aUEC", 1250400);
    FMT(sc_fmt_money, "999 aUEC", 999);
    FMT(sc_fmt_money, "-1 000 aUEC", -1000);
}

static sc_form_result_t apply(sc_settings_t *c, const char *body) { return sc_settings_apply_form(c, body, strlen(body)); }

static void test_settings(void)
{
    static char html[SC_PAGE_BYTES];
    char body[1024], t[64];
    sc_settings_t c, before;
    sc_settings_defaults(&c);
    CHECK(c.port == 2942 && !sc_settings_complete(&c));
#define BASE "lang=ru&ssid=My+Net%21&host=+192.168.1.20%0D%0A"
    CHECK(apply(&c, BASE "&wifi_pass=secret%2612&port=&passphrase=+pilot-van+x%0A") == SC_FORM_OK);
    CHECK(sc_settings_complete(&c) && c.lang == SC_LANG_RU && c.port == 2942);
    STR(c.ssid, "My Net!");
    STR(c.wifi_pass, "secret&12");
    STR(c.host, "192.168.1.20");
    STR(c.passphrase, "pilot-van x");

    before = c;
    CHECK(apply(&c, "ssid=&host=a") == SC_FORM_SSID);
    CHECK(apply(&c, "ssid=123456789012345678901234567890123&host=a") == SC_FORM_SSID);
    CHECK(apply(&c, "ssid=a&host=+") == SC_FORM_HOST);
    CHECK(apply(&c, "ssid=a&host=http%3A%2F%2Fpc") == SC_FORM_HOST);
    CHECK(apply(&c, BASE "&wifi_pass=short") == SC_FORM_WIFI_PASS);
    CHECK(apply(&c, BASE "&port=70000") == SC_FORM_PORT && apply(&c, BASE "&port=0") == SC_FORM_PORT);
    CHECK(apply(&c, BASE "&port=12a") == SC_FORM_PORT && apply(&c, BASE "&port=999999999999") == SC_FORM_PORT);
    CHECK(apply(&c, BASE "&passphrase=%D0%BF") == SC_FORM_PASSPHRASE);
    CHECK(apply(&c, "ssid=%4") == SC_FORM_SSID && apply(&c, "ssid=a%00b&host=a") == SC_FORM_SSID);
    snprintf(body, sizeof body, "%s&passphrase=%0129d", BASE, 0);
    CHECK(apply(&c, body) == SC_FORM_PASSPHRASE);
    CHECK(!memcmp(&before, &c, sizeof c));

    snprintf(body, sizeof body, "%s&passphrase=%0128d", BASE, 0);
    CHECK(apply(&c, body) == SC_FORM_OK && strlen(c.passphrase) == 128);
    CHECK(apply(&c, "lang=en&ssid=n&host=pc&port=3000&passphrase=&wifi_pass=") == SC_FORM_OK);
    CHECK(strlen(c.passphrase) == 128 && !strcmp(c.wifi_pass, "secret&12") && c.port == 3000 && c.lang == SC_LANG_EN);
    CHECK(apply(&c, "ssid=n&host=pc&open=1") == SC_FORM_OK && !c.wifi_pass[0]);

    // The page: complete in both languages with the longest values, safe, and without passwords.
    memset(c.ssid, '"', 32), c.ssid[32] = 0;
    memset(c.host, '&', 63), c.host[63] = 0;
    strcpy(c.wifi_pass, "WIFISECRET"), strcpy(c.passphrase, "GAMESECRET");
    for (int l = 0; l < SC_LANG_COUNT; l++) {
        c.lang = (sc_lang_t)l;
        CHECK(sc_page_form(html, sizeof html, &c) && strstr(html, "</html>"));
        CHECK(!strstr(html, "SECRET") && !strstr(html, "\"\"\"") && strstr(html, "&quot;&quot;"));
        CHECK(strstr(html, sc_text(c.lang, TX_W_KEPT)) != NULL);
        for (int r = SC_FORM_OK; r <= SC_FORM_PASSPHRASE; r++) CHECK(sc_page_result(html, sizeof html, c.lang, (sc_form_result_t)r));
    }
    CHECK(!sc_page_form(html, 500, &c));
    sc_wifi_qr(t, sizeof t, "SC-Companion-A1B2", "k7mw2xq9hd");
    STR(t, "WIFI:T:WPA;S:SC-Companion-A1B2;P:k7mw2xq9hd;;");
}

static void test_texts(void)
{
    int same = 0;
    for (int i = 0; i < TX_COUNT; i++) {
        const char *en = sc_text(SC_LANG_EN, i), *ru = sc_text(SC_LANG_RU, i);
        CHECK(en && *en && ru && *ru);
        same += !strcmp(en, ru);
        for (const char *p = en, *q = ru; p || q;) { // the same %s and %u in both
            p = p ? strchr(p, '%') : NULL, q = q ? strchr(q, '%') : NULL;
            CHECK(!p == !q);
            if (!p || !q) break;
            CHECK(p[1] == q[1]);
            p++, q++;
        }
    }
    CHECK(same == 3); // NAV, SCM and EVA stay as in the game
}

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    dir = argv[1];
    test_decode();
    test_life();
    test_grpc();
    test_link();
    test_buttons();
    test_format();
    test_settings();
    test_texts();
    printf("%d checks, %d failed\n", checks, failed);
    return failed != 0;
}
