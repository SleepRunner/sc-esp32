// Draws every screen in both languages with the device's own code and writes PPM files.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lvgl.h"
#include "sc_ui.h"

static uint16_t fb[SC_SCREEN_W * SC_SCREEN_H];
static const char *dir;
static uint32_t ticks;
static int clipped;

static uint32_t tick(void) { return ticks; }
static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    (void)a;
    (void)px;
    lv_display_flush_ready(d);
}

// Texts of the interface must fit; only names from the game may be cut. Those are listed by the caller.
static void check(lv_obj_t *o, const char *shot, const char *game_text)
{
    if (lv_obj_check_type(o, &lv_label_class)) {
        const char *s = lv_label_get_text(o);
        size_t n = strlen(s);
        if (n > 3 && !strcmp(s + n - 3, "...") && strcmp(s, "Connecting...") && strcmp(s, "Подключение...") &&
            (!game_text || strncmp(s, game_text, 8))) {
            fprintf(stderr, "CUT in %s: %s\n", shot, s);
            clipped++;
        }
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) check(lv_obj_get_child(o, (int32_t)i), shot, game_text);
}

static void shot(const char *name, sc_ui_model_t m, const char *game_text)
{
    for (int l = 0; l < SC_LANG_COUNT; l++) {
        char path[512];
        m.lang = (sc_lang_t)l;
        sc_ui_show(&m);
        ticks += 100;
        lv_refr_now(NULL);
        snprintf(path, sizeof path, "%s/%s-%s.ppm", dir, name, l ? "ru" : "en");
        check(lv_screen_active(), path, game_text);
        check(lv_layer_top(), path, game_text);
        FILE *f = fopen(path, "wb");
        if (!f) exit(1);
        fprintf(f, "P6 %d %d 255\n", SC_SCREEN_W, SC_SCREEN_H);
        for (size_t i = 0; i < SC_SCREEN_W * SC_SCREEN_H; i++) {
            uint16_t c = fb[i];
            fputc((c >> 11) * 255 / 31, f);
            fputc((c >> 5 & 63) * 255 / 63, f);
            fputc((c & 31) * 255 / 31, f);
        }
        fclose(f);
    }
}

#define F(v) ((sc_optf_t){true, (v)})
#define G(c, m) ((sc_gauge_t){true, (c), (m)})

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    dir = argv[1];
    // Next goes ship, systems, character, location and round again; previous goes the other way.
    if (sc_page_step(SC_PAGE_SHIP, 1) != SC_PAGE_SYSTEMS || sc_page_step(SC_PAGE_SYSTEMS, 1) != SC_PAGE_PILOT ||
        sc_page_step(SC_PAGE_PILOT, 1) != SC_PAGE_LOCATION || sc_page_step(SC_PAGE_LOCATION, 1) != SC_PAGE_SHIP ||
        sc_page_step(SC_PAGE_SHIP, -1) != SC_PAGE_LOCATION || sc_page_step(SC_PAGE_LOCATION, -1) != SC_PAGE_PILOT) {
        fprintf(stderr, "wrong page order\n");
        return 1;
    }
    lv_init();
    lv_tick_set_cb(tick);
    lv_display_t *d = lv_display_create(SC_SCREEN_W, SC_SCREEN_H);
    lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(d, fb, NULL, sizeof fb, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(d, flush);
    sc_ui_init();

    sc_ui_model_t m = {.mode = SC_UI_RUN, .link = SC_LINK_LIVE, .blink = true, .ssid = "HomeNetwork", .host = "192.168.1.20", .port = 2942};
    sc_snapshot_t *s = &m.snap;
    s->has_vehicle = s->has_actor = s->has_vitals = s->has_state = s->has_env = s->has_location = s->has_weapons = true;
    s->has_mode = s->mode_spooled = s->has_ann = s->has_power = s->has_doors = s->lights = s->has_qt = s->breathable = s->armistice = true;
    strcpy(s->ship, "Drake Corsair");
    strcpy(s->player, "Kade_Ashford");
    strcpy(s->place, "Port Tressler");
    strcpy(s->path, "Stanton › microTech");
    strcpy(s->jurisdiction, "microTech");
    strcpy(s->qt_destination, "Port Tressler");
    s->mode = SC_MODE_SCM;
    s->hull = F(1), s->shields = F(0.42f), s->hydrogen = F(0.89f), s->quantum_fuel = F(0.83f);
    s->speed = F(167), s->altitude = F(2400), s->boost = F(0.72f), s->g_force = F(2);
    s->gear = SC_DEPLOY_RETRACTED, s->weapons_ready = s->weapons_total = 4;
    s->face_count = 4;
    memcpy(s->faces, (float[]){0.92f, 0.88f, 0.18f, 0.41f}, sizeof s->faces);
    memcpy(s->ann, (sc_ann_t[]){1, 4, 1, 6, 2, 1, 1, 3, 1, 1}, sizeof s->ann);
    s->power_on = 9, s->qt = SC_QT_ALIGNING, s->qt_calibration = 0.64f;
    s->loco = SC_LOCO_SEATED, s->health = G(100, 100), s->oxygen = G(1, 1), s->thirst = G(48, 100), s->hunger = G(22, 100);
    s->body_temp = G(36.5f, 40), s->heart_rate = 60, s->gravity = s->pressure = 1, s->outside_temp = 21, s->balance = 1250400;

    sc_ui_model_t t = m;
    t.page = SC_PAGE_SHIP, shot("1-ship", t, NULL);
    t.page = SC_PAGE_SYSTEMS, shot("2-systems", t, NULL);
    t.page = SC_PAGE_PILOT, shot("3-pilot", t, NULL);
    t.page = SC_PAGE_LOCATION, shot("4-location", t, NULL);

    t = m, t.link = SC_LINK_STALE, shot("ship-stale", t, NULL);
    t = m, t.snap = (sc_snapshot_t){.has_vehicle = true, .has_actor = true}, shot("ship-empty", t, NULL);
    t = m, t.snap.gear = SC_DEPLOY_DEPLOYING, t.snap.mode = SC_MODE_STEALTH, t.snap.speed = F(12345678), t.snap.altitude = F(1234567);
    t.snap.weapons_ready = 10, t.snap.weapons_total = 12, t.snap.hydrogen = F(0.05f), t.snap.quantum_fuel = F(0.15f);
    strcpy(t.snap.ship, "Musashi Industrial Starfarer Gemini Executive"), shot("ship-extreme", t, "Musashi ");

    t = m, t.page = SC_PAGE_SYSTEMS, t.snap.face_count = 2, t.snap.qt = SC_QT_TRAVELING, t.snap.qt_eta = F(125), shot("systems-2-faces", t, NULL);
    t.snap.face_count = 1, t.snap.qt = SC_QT_IDLE, t.snap.qt_destination[0] = 0, t.snap.doors_open = true, t.blink = false, shot("systems-1-face", t, NULL);
    t = m, t.page = SC_PAGE_SYSTEMS, t.snap = (sc_snapshot_t){.has_vehicle = true, .has_actor = true}, shot("systems-empty", t, NULL);

    t = m, t.page = SC_PAGE_PILOT, t.snap.life = SC_LIFE_DOWNED, t.snap.breathable = false, t.snap.outside_temp = -178, shot("pilot-downed", t, NULL);
    t.snap.life = SC_LIFE_DEAD, t.snap.health = G(0, 100), shot("pilot-dead", t, NULL);
    t = m, t.page = SC_PAGE_LOCATION, t.snap.crime_stat = 3, t.snap.armistice = false, t.snap.balance = 9876543210;
    strcpy(t.snap.place, "Аванпост переработки шахты Шубин"), strcpy(t.snap.path, "Стантон › микроТек › Клио"), shot("location-crime", t, "Аван");
    t = m, t.page = SC_PAGE_LOCATION, t.snap = (sc_snapshot_t){.has_actor = true}, shot("location-unknown", t, NULL);

    t = m, t.snap.has_vehicle = false, shot("msg-no-ship", t, NULL);
    t = m, memset(&t.snap, 0, sizeof t.snap);
    t.link = SC_LINK_NO_WIFI, shot("msg-no-wifi", t, NULL);
    t.link = SC_LINK_OFFLINE, t.retry_s = 8, shot("msg-offline", t, NULL);
    t.hold_percent = 60, shot("msg-hold", t, NULL);
    t.hold_percent = 0, t.link = SC_LINK_BAD_PASSPHRASE, shot("msg-passphrase", t, NULL);
    t.link = SC_LINK_WAITING, shot("msg-waiting", t, NULL);

    t = (sc_ui_model_t){.mode = SC_UI_SPLASH}, shot("splash", t, NULL);
    t.mode = SC_UI_LANGUAGE, shot("language", t, NULL);
    t = (sc_ui_model_t){.mode = SC_UI_SETUP, .ap_ssid = "SC-Companion-A1B2", .ap_pass = "k7mw2xq9hd", .ap_url = "http://192.168.4.1"};
    shot("setup-first", t, NULL);
    t.can_exit = true, t.hold_percent = 40, shot("setup-again", t, NULL);
    t.saved = true, t.hold_percent = 0, shot("setup-saved", t, NULL);
    return clipped ? 1 : 0;
}
