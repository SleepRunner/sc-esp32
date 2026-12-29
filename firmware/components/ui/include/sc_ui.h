// Draws the device state on a 320x170 LVGL display. Builds for the board and for a PC.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "sc_i18n.h"
#include "sc_link_state.h"
#include "sc_snapshot.h"

#define SC_SCREEN_W 320
#define SC_SCREEN_H 170

typedef enum { SC_PAGE_SHIP, SC_PAGE_SYSTEMS, SC_PAGE_PILOT, SC_PAGE_LOCATION, SC_PAGE_COUNT } sc_page_t;
typedef enum { SC_UI_SPLASH, SC_UI_LANGUAGE, SC_UI_SETUP, SC_UI_RUN } sc_ui_mode_t;

typedef struct {
    sc_ui_mode_t mode;
    sc_lang_t lang;
    uint8_t hold_percent; // progress of holding both buttons, 0 when not held
    bool blink;           // flips twice a second

    // SC_UI_SETUP
    const char *ap_ssid, *ap_pass, *ap_url;
    bool can_exit, saved;

    // SC_UI_RUN
    sc_page_t page;
    sc_link_status_t link;
    const char *ssid, *host;
    uint16_t port;
    uint32_t retry_s; // 0 while connecting
    sc_snapshot_t snap;
} sc_ui_model_t;

sc_page_t sc_page_step(sc_page_t page, int step);
// Call once, after the display exists.
void sc_ui_init(void);
// Shows the model. Touches only what changed, so it is cheap to call often.
void sc_ui_show(const sc_ui_model_t *m);
