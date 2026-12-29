#include "esp_attr.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "sc_board.h"
#include "sc_buttons.h"
#include "sc_link.h"
#include "sc_setup.h"
#include "sc_ui.h"

#define OPEN_SETUP 0x5E70C0DEu
#define SETUP_IDLE_MS (10 * 60 * 1000)
#define SPLASH_MS 2500
#define SAVE_PAGE_MS 5000

// Survives a restart but not a power cut: how one run asks the next to open the setup.
static RTC_NOINIT_ATTR uint32_t boot_request;

static sc_settings_t settings;
static sc_buttons_t buttons;
static sc_ui_model_t model;

// One turn of the interface: reads the buttons, shows the model, lets LVGL draw.
static sc_btn_event_t turn(void)
{
    vTaskDelay(pdMS_TO_TICKS(10));
    uint32_t now = sc_board_now_ms();
    sc_btn_event_t ev = sc_buttons_poll(&buttons, sc_board_prev_pressed(), sc_board_next_pressed(), now);
    model.hold_percent = model.mode == SC_UI_RUN || (model.mode == SC_UI_SETUP && model.can_exit)
                             ? sc_buttons_hold_percent(&buttons, now) : 0;
    model.blink = now / 500 % 2;
    sc_ui_show(&model);
    lv_timer_handler();
    return ev;
}

static void run_language(void)
{
    model.mode = SC_UI_LANGUAGE;
    sc_btn_event_t ev;
    do ev = turn();
    while (ev != SC_BTN_PREV && ev != SC_BTN_NEXT);
    settings.lang = model.lang = ev == SC_BTN_NEXT ? SC_LANG_RU : SC_LANG_EN;
    settings.has_lang = true;
    sc_store_save(&settings);
}

static void run_setup(void)
{
    static sc_portal_info_t info;
    sc_portal_start(&settings, &info);
    model.can_exit = sc_settings_complete(&settings);
    model.ap_ssid = info.ssid;
    model.ap_pass = info.pass;
    model.ap_url = info.url;
    model.mode = SC_UI_SETUP;
    while (!sc_portal_saved()) {
        sc_btn_event_t ev = turn();
        if (model.can_exit) {
            if (ev == SC_BTN_SETUP || (int32_t)(sc_board_now_ms() - sc_portal_last_request_ms()) > SETUP_IDLE_MS) esp_restart();
        } else if (ev == SC_BTN_PREV || ev == SC_BTN_NEXT) {
            settings.lang = model.lang = !model.lang; // the wrong button on the first screen is easy to undo
            sc_portal_set_lang(model.lang);
            sc_store_save(&settings);
        }
    }
    model.saved = true;
    uint32_t since = sc_board_now_ms();
    while (sc_board_now_ms() - since < 2000) turn(); // lets the phone receive the answer
    esp_restart();
}

static void run_companion(void)
{
    uint8_t page = sc_store_page(), stored = page;
    model.page = page < SC_PAGE_COUNT ? page : 0;
    model.ssid = settings.ssid;
    model.host = settings.host;
    model.port = settings.port;
    sc_link_start(&settings);

    static sc_session_view_t view;
    uint32_t start = sc_board_now_ms(), changed = start;
    model.mode = SC_UI_SPLASH;
    for (;;) {
        sc_btn_event_t ev = turn();
        uint32_t now = sc_board_now_ms();
        if (model.mode == SC_UI_SPLASH && now - start >= SPLASH_MS) model.mode = SC_UI_RUN;
        if (ev == SC_BTN_SETUP) {
            boot_request = OPEN_SETUP;
            esp_restart();
        }
        if (ev != SC_BTN_NONE) {
            model.mode = SC_UI_RUN;
            model.page = sc_page_step(model.page, ev == SC_BTN_NEXT ? 1 : -1);
            changed = now;
            if (model.link == SC_LINK_BAD_PASSPHRASE) sc_link_retry();
        }
        if (model.page != stored && now - changed >= SAVE_PAGE_MS) sc_store_set_page(stored = model.page);
        if (sc_link_poll(&view)) {
            model.link = view.status;
            model.retry_s = view.retry_s;
            model.snap = view.snap;
        }
    }
}

static void ui_task(void *arg)
{
    sc_board_init();
    sc_ui_init();
    model.lang = settings.lang;
    model.mode = settings.has_lang ? SC_UI_SPLASH : SC_UI_LANGUAGE;
    turn();
    lv_refr_now(NULL);
    sc_board_backlight(true);

    if (!settings.has_lang) run_language();
    bool asked = boot_request == OPEN_SETUP && esp_reset_reason() == ESP_RST_SW;
    boot_request = 0;
    if (asked || !sc_settings_complete(&settings)) run_setup();
    run_companion();
}

void app_main(void)
{
    sc_store_init();
    sc_store_load(&settings);
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    xTaskCreatePinnedToCore(ui_task, "ui", 16384, NULL, 4, NULL, 1);
}
