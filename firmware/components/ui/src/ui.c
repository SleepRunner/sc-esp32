#include "sc_ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "lvgl.h"
#include "sc_format.h"
#include "sc_settings.h"

LV_FONT_DECLARE(sc_font_11)
LV_FONT_DECLARE(sc_font_14)
LV_FONT_DECLARE(sc_font_18)
LV_FONT_DECLARE(sc_font_24)

#define BG 0x06121C
#define CARD 0x0E2230
#define LINE 0x1D3A4C
#define ACCENT 0x4CC3E8
#define GREEN 0x43D69A
#define AMBER 0xF0A63A
#define RED 0xE5484D
#define VIOLET 0xB18CFF
#define TEXT 0xE8F4FA
#define MUTED 0x7C95A3

typedef enum { V_NONE, V_SHIP, V_SYSTEMS, V_PILOT, V_LOCATION, V_MESSAGE, V_LANGUAGE, V_SETUP } view_t;

typedef struct {
    lv_obj_t *arc, *value;
} ring_t;

static struct {
    view_t view;
    sc_lang_t lang;
    uint8_t face_count;
    bool dim; // stale data is drawn faded
    lv_obj_t *root;
    lv_obj_t *dot, *title, *right, *pages[SC_PAGE_COUNT];
    ring_t rings[4];
    lv_obj_t *cells[6];
    lv_obj_t *faces[4], *hull;
    lv_obj_t *ann[SC_ANNUNCIATORS];
    lv_obj_t *qt_state, *qt_place, *qt_value;
    lv_obj_t *head, *line1, *line2, *hint;
    lv_obj_t *hold, *hold_bar, *hold_text;
} ui;

sc_page_t sc_page_step(sc_page_t page, int step) { return (page + SC_PAGE_COUNT + step) % SC_PAGE_COUNT; }

static const char *tr(sc_text_t id) { return sc_text(ui.lang, id); }

static lv_color_t shade(uint32_t c)
{
    lv_color_t col = lv_color_hex(c);
    return ui.dim ? lv_color_mix(col, lv_color_hex(BG), 110) : col;
}

// Setters that leave an unchanged widget alone, so that LVGL redraws nothing.
static void set_text(lv_obj_t *l, const char *s)
{
    // LVGL writes the dots of a cut text into the text itself, so compare with a hash of the original.
    uint32_t h = 2166136261u;
    for (const char *p = s; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
    if ((uintptr_t)lv_obj_get_user_data(l) == h) return;
    lv_obj_set_user_data(l, (void *)(uintptr_t)h);
    lv_label_set_text(l, s);
}

static void set_color(lv_obj_t *l, uint32_t c)
{
    lv_color_t col = shade(c);
    if (!lv_color_eq(lv_obj_get_style_text_color(l, 0), col)) lv_obj_set_style_text_color(l, col, 0);
}

static void set_border(lv_obj_t *o, uint32_t c)
{
    lv_color_t col = shade(c);
    if (!lv_color_eq(lv_obj_get_style_border_color(o, 0), col)) lv_obj_set_style_border_color(o, col, 0);
}

static void put(lv_obj_t *l, const char *s, uint32_t c)
{
    set_text(l, s);
    set_color(l, c);
}

static lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h, uint32_t fill, uint32_t border, int radius)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(fill), 0);
    lv_obj_set_style_radius(o, radius, 0);
    if (border != fill) {
        lv_obj_set_style_border_width(o, 1, 0);
        lv_obj_set_style_border_color(o, lv_color_hex(border), 0);
    }
    return o;
}

// One line of text, vertically centred on cy and cut with dots at w.
static lv_obj_t *label(lv_obj_t *parent, int x, int cy, int w, const lv_font_t *font, uint32_t c, lv_text_align_t align,
                       const char *s)
{
    int h = lv_font_get_line_height(font);
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(c), 0);
    lv_obj_set_style_text_align(l, align, 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_pos(l, x, cy - h / 2);
    lv_obj_set_size(l, w, h);
    lv_label_set_text(l, s);
    return l;
}

#define LEFT LV_TEXT_ALIGN_LEFT
#define RIGHT LV_TEXT_ALIGN_RIGHT
#define CENTER LV_TEXT_ALIGN_CENTER

static void build_header(void)
{
    ui.dot = box(ui.root, 8, 8, 7, 7, GREEN, GREEN, 4);
    ui.title = label(ui.root, 21, 11, 170, &sc_font_14, TEXT, LEFT, "");
    ui.right = label(ui.root, 180, 11, 98, &sc_font_11, MUTED, RIGHT, "");
    for (int i = 0; i < SC_PAGE_COUNT; i++) ui.pages[i] = box(ui.root, 285 + i * 8, 9, 5, 5, LINE, LINE, 3);
    box(ui.root, 0, 22, SC_SCREEN_W, 1, LINE, LINE, 0);
}

static ring_t build_ring(int i, sc_text_t name)
{
    int cx = 42 + i * 79, cy = 58, r = 28;
    ring_t g;
    g.arc = lv_arc_create(ui.root);
    lv_obj_remove_style_all(g.arc);
    lv_obj_remove_flag(g.arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(g.arc, cx - r, cy - r);
    lv_obj_set_size(g.arc, 2 * r, 2 * r);
    lv_arc_set_bg_angles(g.arc, 135, 45);
    lv_arc_set_range(g.arc, 0, 100);
    lv_arc_set_value(g.arc, 0);
    lv_obj_set_style_arc_width(g.arc, 6, LV_PART_MAIN);
    lv_obj_set_style_arc_color(g.arc, lv_color_hex(LINE), LV_PART_MAIN);
    lv_obj_set_style_arc_width(g.arc, 6, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(g.arc, lv_color_hex(LINE), LV_PART_INDICATOR);
    g.value = label(ui.root, cx - 22, cy, 44, &sc_font_14, TEXT, CENTER, "");
    label(ui.root, cx - 38, cy + 29, 76, &sc_font_11, MUTED, CENTER, tr(name));
    return g;
}

static void show_ring(ring_t *g, sc_optf_t v, uint32_t c)
{
    char s[16];
    sc_fmt_percent(s, sizeof s, v);
    put(g->value, s, v.has ? TEXT : MUTED);
    int value = v.has ? (int)lroundf(100 * (v.value < 0 ? 0 : v.value > 1 ? 1 : v.value)) : 0;
    if (lv_arc_get_value(g->arc) != value) lv_arc_set_value(g->arc, value);
    lv_color_t col = shade(value ? c : LINE);
    if (!lv_color_eq(lv_obj_get_style_arc_color(g->arc, LV_PART_INDICATOR), col))
        lv_obj_set_style_arc_color(g->arc, col, LV_PART_INDICATOR);
}

static uint32_t level_color(sc_level_t l, uint32_t ok)
{
    return l == SC_LEVEL_CRIT ? RED : l == SC_LEVEL_WARN ? AMBER : l == SC_LEVEL_OK ? ok : MUTED;
}

static lv_obj_t *cell(int x, int y, int w, int h, sc_text_t name)
{
    lv_obj_t *c = box(ui.root, x, y, w, h, CARD, LINE, 5);
    label(c, 7, h / 2 - 7, w - 14, &sc_font_11, MUTED, LEFT, tr(name));
    return label(c, 7, h / 2 + 7, w - 14, &sc_font_14, TEXT, LEFT, "");
}

static void build_cells(const sc_text_t names[6])
{
    for (int i = 0; i < 6; i++) ui.cells[i] = cell(6 + i % 3 * 104, 97 + i / 3 * 36, 100, 33, names[i]);
}

static void build_ship(void)
{
    static const sc_text_t rings[] = {TX_HULL, TX_SHIELDS, TX_HYDROGEN, TX_QUANTUM};
    for (int i = 0; i < 4; i++) ui.rings[i] = build_ring(i, rings[i]);
    build_cells((const sc_text_t[]){TX_SPEED, TX_ALTITUDE, TX_GEAR, TX_BOOST, TX_G_FORCE, TX_WEAPONS});
}

static void show_ship(const sc_snapshot_t *s)
{
    char t[32];
    show_ring(&ui.rings[0], s->hull, level_color(sc_level_integrity(s->hull), GREEN));
    show_ring(&ui.rings[1], s->shields, level_color(sc_level_integrity(s->shields), GREEN));
    show_ring(&ui.rings[2], s->hydrogen, level_color(sc_level_fuel(s->hydrogen), GREEN));
    show_ring(&ui.rings[3], s->quantum_fuel, level_color(sc_level_fuel(s->quantum_fuel), VIOLET));

    sc_fmt_speed(t, sizeof t, s->speed, ui.lang);
    put(ui.cells[0], t, s->speed.has ? ACCENT : MUTED);
    sc_fmt_distance(t, sizeof t, s->altitude, ui.lang);
    put(ui.cells[1], t, s->altitude.has ? TEXT : MUTED);
    switch (s->gear) {
    case SC_DEPLOY_RETRACTED: put(ui.cells[2], tr(TX_GEAR_UP), TEXT); break;
    case SC_DEPLOY_DEPLOYED: put(ui.cells[2], tr(TX_GEAR_DOWN), GREEN); break;
    case SC_DEPLOY_DEPLOYING:
    case SC_DEPLOY_RETRACTING: put(ui.cells[2], tr(TX_GEAR_MOVING), AMBER); break;
    default: put(ui.cells[2], SC_NO_DATA, MUTED);
    }
    sc_fmt_percent(t, sizeof t, s->boost);
    put(ui.cells[3], t, s->boost.has ? TEXT : MUTED);
    if (s->g_force.has) snprintf(t, sizeof t, "%.1f g", s->g_force.value);
    put(ui.cells[4], s->g_force.has ? t : SC_NO_DATA, s->g_force.has ? TEXT : MUTED);
    snprintf(t, sizeof t, "%u / %u", s->weapons_ready, s->weapons_total);
    put(ui.cells[5], s->has_weapons ? t : SC_NO_DATA,
        !s->has_weapons ? MUTED : s->weapons_ready < s->weapons_total ? AMBER : GREEN);
}

static lv_obj_t *lamp(int x, int y, int w, int h)
{
    lv_obj_t *b = box(ui.root, x, y, w, h, CARD, LINE, 5);
    label(b, 0, h / 2 - 1, w - 2, &sc_font_11, MUTED, CENTER, "");
    return b;
}

static void show_lamp(lv_obj_t *b, const char *s, uint32_t c, bool lit)
{
    put(lv_obj_get_child(b, 0), s, lit ? c : LINE);
    set_border(b, lit ? c : LINE);
}

static void build_systems(void)
{
    static const int at[4][4] = {{36, 42, 52, 16}, {36, 108, 52, 16}, {6, 60, 28, 46}, {90, 60, 28, 46}};
    label(ui.root, 6, 33, 112, &sc_font_11, ACCENT, CENTER, tr(TX_SHIELD_FACES));
    for (int i = 0; i < ui.face_count; i++) {
        const int *p = at[i];
        ui.faces[i] = ui.face_count == 1 ? lamp(6, 42, 112, 16) : lamp(p[0], p[1], p[2], p[3]);
    }
    label(ui.root, 36, 74, 52, &sc_font_11, MUTED, CENTER, tr(TX_HULL));
    ui.hull = label(ui.root, 36, 90, 52, &sc_font_14, TEXT, CENTER, "");
    for (int i = 0; i < SC_ANNUNCIATORS; i++) ui.ann[i] = lamp(126 + i % 5 * 38, 28 + i / 5 * 32, 36, 28);
    lv_obj_t *q = box(ui.root, 126, 93, 188, 36, CARD, LINE, 5);
    ui.qt_state = label(q, 7, 10, 172, &sc_font_11, VIOLET, LEFT, "");
    ui.qt_place = label(q, 7, 24, 124, &sc_font_14, TEXT, LEFT, "");
    ui.qt_value = label(q, 131, 24, 48, &sc_font_14, VIOLET, RIGHT, "");
    ui.cells[0] = cell(6, 133, 100, 33, TX_DOORS);
    ui.cells[1] = cell(110, 133, 100, 33, TX_LIGHTS);
    ui.cells[2] = cell(214, 133, 100, 33, TX_POWER);
}

static void show_systems(const sc_snapshot_t *s, bool blink)
{
    static const char *const codes[SC_ANNUNCIATORS] = {"PWR", "WPN", "THR", "SHLD", "COOL", "QDRV", "RADR", "PROX", "HIT", "MISL"};
    char t[96];
    for (int i = 0; i < ui.face_count; i++) {
        sc_optf_t v = {true, s->faces[i]};
        sc_fmt_percent(t, sizeof t, v);
        show_lamp(ui.faces[i], t, level_color(sc_level_integrity(v), GREEN), true);
    }
    sc_fmt_percent(t, sizeof t, s->hull);
    put(ui.hull, t, s->hull.has ? level_color(sc_level_integrity(s->hull), TEXT) : MUTED);

    for (int i = 0; i < SC_ANNUNCIATORS; i++) {
        sc_ann_t a = s->has_ann ? s->ann[i] : SC_ANN_NONE;
        uint32_t c = a == SC_ANN_NOMINAL ? GREEN : a == SC_ANN_MINOR || a == SC_ANN_MINOR_FLASH ? AMBER
                   : a == SC_ANN_MAJOR || a == SC_ANN_MAJOR_FLASH ? RED : MUTED;
        show_lamp(ui.ann[i], codes[i], c, blink || (a != SC_ANN_MINOR_FLASH && a != SC_ANN_MAJOR_FLASH));
    }

    static const sc_text_t states[] = {0, TX_QT_OFF, TX_QT_IDLE, TX_QT_ALIGNING, TX_QT_TRAVELING, TX_QT_COOLDOWN};
    bool known = s->has_qt && s->qt != SC_QT_NONE;
    snprintf(t, sizeof t, "%s  \xC2\xB7  %s", tr(TX_QUANTUM), known ? tr(states[s->qt]) : SC_NO_DATA);
    put(ui.qt_state, t, known && s->qt != SC_QT_OFF ? VIOLET : MUTED);
    put(ui.qt_place, s->qt_destination, TEXT);
    t[0] = '\0';
    if (s->qt == SC_QT_ALIGNING) sc_fmt_percent(t, sizeof t, (sc_optf_t){true, s->qt_calibration});
    if (s->qt == SC_QT_TRAVELING) sc_fmt_eta(t, sizeof t, s->qt_eta);
    put(ui.qt_value, t, VIOLET);

    if (!s->has_doors) put(ui.cells[0], SC_NO_DATA, MUTED);
    else if (s->doors_open) put(ui.cells[0], tr(TX_DOORS_OPEN), AMBER);
    else put(ui.cells[0], tr(s->doors_locked ? TX_DOORS_LOCKED : TX_DOORS_CLOSED), TEXT);
    put(ui.cells[1], tr(s->lights ? TX_ON : TX_OFF), s->lights ? GREEN : MUTED);
    snprintf(t, sizeof t, "%u / %u", s->power_on, SC_POWER_GROUPS);
    put(ui.cells[2], s->has_power ? t : SC_NO_DATA,
        !s->has_power ? MUTED : s->power_on < SC_POWER_GROUPS ? AMBER : GREEN);
}

static void build_pilot(void)
{
    static const sc_text_t rings[] = {TX_HEALTH, TX_OXYGEN, TX_THIRST, TX_HUNGER};
    for (int i = 0; i < 4; i++) ui.rings[i] = build_ring(i, rings[i]);
    build_cells((const sc_text_t[]){TX_HEART_RATE, TX_BODY_TEMP, TX_OUTSIDE, TX_AIR, TX_GRAVITY, TX_PRESSURE});
}

static void show_number(lv_obj_t *l, bool has, const char *fmt, float v, const char *unit, uint32_t c)
{
    char num[24], t[40];
    snprintf(num, sizeof num, fmt, v);
    snprintf(t, sizeof t, "%s %s", num, unit);
    put(l, has ? t : SC_NO_DATA, has ? c : MUTED);
}

static void show_pilot(const sc_snapshot_t *s)
{
    const sc_gauge_t *g[4] = {&s->health, &s->oxygen, &s->thirst, &s->hunger};
    for (int i = 0; i < 4; i++) {
        sc_optf_t v = sc_gauge_ratio(*g[i]);
        show_ring(&ui.rings[i], v, level_color(sc_level_integrity(v), GREEN));
    }
    show_number(ui.cells[0], s->has_vitals, "%.0f", s->heart_rate, tr(TX_U_BPM), ACCENT);
    show_number(ui.cells[1], s->body_temp.has, "%.1f", s->body_temp.current, "\xC2\xB0""C", TEXT);
    show_number(ui.cells[2], s->has_env, "%.0f", s->outside_temp, "\xC2\xB0""C", TEXT);
    put(ui.cells[3], s->has_env ? tr(s->breathable ? TX_AIR_SAFE : TX_AIR_UNSAFE) : SC_NO_DATA,
        !s->has_env ? MUTED : s->breathable ? GREEN : AMBER);
    show_number(ui.cells[4], s->has_vitals, "%.2f", s->gravity, "g", TEXT);
    show_number(ui.cells[5], s->has_vitals, "%.2f", s->pressure, tr(TX_U_ATM), TEXT);
}

static void build_location(void)
{
    lv_obj_t *c = box(ui.root, 6, 27, 308, 48, CARD, LINE, 5);
    ui.line1 = label(c, 8, 16, 290, &sc_font_18, TEXT, LEFT, "");
    ui.line2 = label(c, 8, 35, 290, &sc_font_11, MUTED, LEFT, "");
    ui.cells[0] = cell(6, 79, 152, 41, TX_JURISDICTION);
    ui.cells[1] = cell(162, 79, 152, 41, TX_ZONE);
    ui.cells[2] = cell(6, 124, 152, 41, TX_BALANCE);
    ui.cells[3] = cell(162, 124, 152, 41, TX_CRIMESTAT);
}

static void show_location(const sc_snapshot_t *s)
{
    char t[48];
    put(ui.line1, s->place[0] ? s->place : tr(TX_UNKNOWN), s->place[0] ? TEXT : MUTED);
    put(ui.line2, s->path, MUTED);
    put(ui.cells[0], s->jurisdiction[0] ? s->jurisdiction : SC_NO_DATA, s->jurisdiction[0] ? TEXT : MUTED);
    put(ui.cells[1], s->has_location ? tr(s->armistice ? TX_ARMISTICE : TX_NO_ARMISTICE) : SC_NO_DATA,
        !s->has_location ? MUTED : s->armistice ? GREEN : TEXT);
    sc_fmt_money(t, sizeof t, s->balance);
    put(ui.cells[2], s->has_state ? t : SC_NO_DATA, s->has_state ? ACCENT : MUTED);
    snprintf(t, sizeof t, "%u", (unsigned)s->crime_stat);
    put(ui.cells[3], s->has_state ? t : SC_NO_DATA, !s->has_state ? MUTED : s->crime_stat ? RED : GREEN);
}

static void build_message(void)
{
    ui.head = label(ui.root, 4, 64, 312, &sc_font_24, ACCENT, CENTER, "");
    ui.line1 = label(ui.root, 4, 96, 312, &sc_font_14, TEXT, CENTER, "");
    ui.line2 = label(ui.root, 4, 116, 312, &sc_font_14, MUTED, CENTER, "");
    ui.hint = label(ui.root, 4, 155, 312, &sc_font_11, ACCENT, CENTER, "");
}

static void show_message(const char *head, uint32_t c, const char *l1, const char *l2, bool hint)
{
    put(ui.head, head, c);
    set_text(ui.line1, l1);
    set_text(ui.line2, l2);
    set_text(ui.hint, hint ? tr(TX_HINT_SETUP) : "");
}

static void build_language(void)
{
    label(ui.root, 4, 24, 312, &sc_font_18, TEXT, CENTER, "Language  \xC2\xB7  Язык");
    static const char *const names[] = {"English", "Русский"};
    static const char *const keys[] = {"BOOT / IO0", "IO14"};
    for (int i = 0; i < 2; i++) {
        lv_obj_t *b = box(ui.root, 40, 46 + i * 52, 240, 46, CARD, ACCENT, 6);
        label(b, 14, 23, 120, &sc_font_18, TEXT, LEFT, names[i]);
        label(b, 134, 23, 92, &sc_font_11, ACCENT, RIGHT, keys[i]);
    }
    label(ui.root, 4, 156, 312, &sc_font_11, MUTED, CENTER, "Press a button  \xC2\xB7  Нажмите кнопку");
}

static void build_setup(const sc_ui_model_t *m)
{
    char qr[160];
    sc_wifi_qr(qr, sizeof qr, m->ap_ssid, m->ap_pass);
    lv_obj_t *plate = box(ui.root, 8, 30, 118, 118, 0xFFFFFF, 0xFFFFFF, 6);
    lv_obj_t *q = lv_qrcode_create(plate);
    lv_qrcode_set_size(q, 104);
    lv_qrcode_set_dark_color(q, lv_color_black());
    lv_qrcode_set_light_color(q, lv_color_white());
    lv_qrcode_update(q, qr, strlen(qr));
    lv_obj_center(q);
    label(ui.root, 136, 38, 180, &sc_font_11, MUTED, LEFT, tr(TX_S_STEP1));
    label(ui.root, 136, 54, 180, &sc_font_14, ACCENT, LEFT, m->ap_ssid);
    label(ui.root, 136, 74, 180, &sc_font_11, MUTED, LEFT, tr(TX_S_PASSWORD));
    label(ui.root, 136, 91, 180, &sc_font_18, TEXT, LEFT, m->ap_pass);
    label(ui.root, 136, 116, 180, &sc_font_11, MUTED, LEFT, tr(TX_S_STEP2));
    label(ui.root, 136, 132, 180, &sc_font_14, ACCENT, LEFT, m->ap_url);
    ui.hint = label(ui.root, 4, 159, 312, &sc_font_11, MUTED, CENTER, "");
}

static void build_hold(void)
{
    ui.hold = box(lv_layer_top(), 30, 58, 260, 56, CARD, ACCENT, 6);
    ui.hold_text = label(ui.hold, 4, 18, 250, &sc_font_14, TEXT, CENTER, "");
    lv_obj_t *track = box(ui.hold, 20, 36, 218, 8, LINE, LINE, 4);
    ui.hold_bar = box(track, 0, 0, 1, 8, ACCENT, ACCENT, 4);
    lv_obj_add_flag(ui.hold, LV_OBJ_FLAG_HIDDEN);
}

void sc_ui_init(void)
{
    ui.root = lv_screen_active();
    lv_obj_remove_flag(ui.root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui.root, lv_color_hex(BG), 0);
    build_hold();
}

static view_t pick_view(const sc_ui_model_t *m)
{
    if (m->mode == SC_UI_LANGUAGE) return V_LANGUAGE;
    if (m->mode == SC_UI_SETUP) return m->saved ? V_MESSAGE : V_SETUP;
    if (m->mode == SC_UI_SPLASH || m->link < SC_LINK_LIVE) return V_MESSAGE;
    if (m->page <= SC_PAGE_SYSTEMS && !m->snap.has_vehicle) return V_MESSAGE;
    return V_SHIP + m->page;
}

static void rebuild(view_t v, const sc_ui_model_t *m)
{
    lv_obj_clean(ui.root);
    ui.view = v;
    ui.lang = m->lang;
    ui.face_count = m->snap.face_count;
    if (v != V_LANGUAGE) build_header();
    switch (v) {
    case V_SHIP: build_ship(); break;
    case V_SYSTEMS: build_systems(); break;
    case V_PILOT: build_pilot(); break;
    case V_LOCATION: build_location(); break;
    case V_LANGUAGE: build_language(); break;
    case V_SETUP: build_setup(m); break;
    default: build_message();
    }
}

static void show_header(const sc_ui_model_t *m)
{
    static const sc_text_t titles[] = {TX_SHIP, TX_SYSTEMS, TX_PILOT, TX_LOCATION};
    const sc_snapshot_t *s = &m->snap;
    bool run = m->mode == SC_UI_RUN, live = m->link >= SC_LINK_LIVE, stale = m->link == SC_LINK_STALE;
    for (int i = 0; i < SC_PAGE_COUNT; i++) {
        lv_obj_set_flag(ui.pages[i], LV_OBJ_FLAG_HIDDEN, !run);
        lv_color_t c = lv_color_hex(i == (int)m->page ? ACCENT : LINE);
        if (!lv_color_eq(lv_obj_get_style_bg_color(ui.pages[i], 0), c)) lv_obj_set_style_bg_color(ui.pages[i], c, 0);
    }
    uint32_t dot = !run ? ACCENT : stale ? AMBER : live ? GREEN : m->link == SC_LINK_WAITING ? AMBER : RED;
    if (!lv_color_eq(lv_obj_get_style_bg_color(ui.dot, 0), lv_color_hex(dot)))
        lv_obj_set_style_bg_color(ui.dot, lv_color_hex(dot), 0);

    const char *title = run ? tr(titles[m->page]) : m->mode == SC_UI_SETUP ? tr(TX_SETUP) : "SC Companion";
    if (run && live && m->page == SC_PAGE_SHIP && s->has_vehicle && s->ship[0]) title = s->ship;
    if (run && live && m->page == SC_PAGE_PILOT && s->player[0]) title = s->player;
    bool dim = ui.dim;
    ui.dim = false; // the header itself stays readable
    put(ui.title, title, TEXT);

    const char *right = "";
    uint32_t c = MUTED;
    if (run && live) {
        if (m->page <= SC_PAGE_SYSTEMS) {
            static const sc_text_t modes[] = {0, TX_MODE_NAV, TX_MODE_SCM, TX_MODE_STEALTH};
            if (s->has_vehicle && s->has_mode && s->mode != SC_MODE_NONE && (s->mode_spooled || m->blink)) right = tr(modes[s->mode]);
        } else if (s->life != SC_LIFE_ALIVE) {
            right = tr(s->life == SC_LIFE_DEAD ? TX_DEAD : TX_DOWNED);
            c = RED;
        } else {
            static const sc_text_t moves[] = {0, TX_ON_FOOT, TX_EVA, TX_SEATED};
            if (s->loco != SC_LOCO_NONE) right = tr(moves[s->loco]);
        }
        if (stale) {
            right = tr(TX_STALE);
            c = AMBER;
        }
    }
    put(ui.right, right, c);
    ui.dim = dim;
}

static void show_run_message(const sc_ui_model_t *m)
{
    char a[96], b[64] = "";
    switch (m->link) {
    case SC_LINK_NO_WIFI:
        snprintf(a, sizeof a, tr(TX_D_WIFI), m->ssid);
        show_message(tr(TX_NO_WIFI), RED, a, "", true);
        break;
    case SC_LINK_OFFLINE:
        snprintf(a, sizeof a, "%s:%u", m->host, m->port);
        if (m->retry_s) snprintf(b, sizeof b, tr(TX_D_RETRY), (unsigned)m->retry_s);
        show_message(tr(TX_GAME_OFFLINE), RED, a, m->retry_s ? b : tr(TX_D_DIALLING), true);
        break;
    case SC_LINK_BAD_PASSPHRASE:
        show_message(tr(TX_WRONG_PASSPHRASE), RED, tr(TX_D_PASSPHRASE), tr(TX_D_PRESS_RETRY), true);
        break;
    case SC_LINK_WAITING: show_message(tr(TX_WAITING), ACCENT, tr(TX_D_WAITING), "", false); break;
    default: show_message(tr(TX_NOT_AT_CONTROLS), ACCENT, tr(TX_D_SEAT), m->snap.place, false);
    }
}

void sc_ui_show(const sc_ui_model_t *m)
{
    view_t v = pick_view(m);
    ui.dim = m->mode == SC_UI_RUN && m->link == SC_LINK_STALE;
    if (v != ui.view || m->lang != ui.lang || (v == V_SYSTEMS && m->snap.face_count != ui.face_count)) rebuild(v, m);
    if (v != V_LANGUAGE) show_header(m);
    switch (v) {
    case V_SHIP: show_ship(&m->snap); break;
    case V_SYSTEMS: show_systems(&m->snap, m->blink); break;
    case V_PILOT: show_pilot(&m->snap); break;
    case V_LOCATION: show_location(&m->snap); break;
    case V_SETUP: set_text(ui.hint, m->can_exit ? tr(TX_HINT_EXIT) : tr(TX_HINT_LANG)); break;
    case V_MESSAGE:
        if (m->mode == SC_UI_SPLASH) show_message("SC Companion", ACCENT, "", "", true);
        else if (m->mode == SC_UI_SETUP) show_message(tr(TX_S_SAVED), GREEN, "", "", false);
        else show_run_message(m);
        break;
    default: break;
    }

    lv_obj_set_flag(ui.hold, LV_OBJ_FLAG_HIDDEN, !m->hold_percent);
    if (m->hold_percent) {
        put(ui.hold_text, tr(m->mode == SC_UI_SETUP ? TX_HINT_EXIT : TX_OPENING_SETUP), TEXT);
        lv_obj_set_width(ui.hold_bar, 8 + 210 * m->hold_percent / 100);
    }
}
