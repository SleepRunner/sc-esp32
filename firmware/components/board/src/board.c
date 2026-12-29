#include "sc_board.h"

#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

// Pins and panel setup come from LilyGO's examples: tft/pin_config.h, tft/tft.ino, factory/factory.ino.
#define PIN_POWER 15
#define PIN_BACKLIGHT 38
#define PIN_RES 5
#define PIN_CS 6
#define PIN_DC 7
#define PIN_WR 8
#define PIN_RD 9
#define PIN_PREV 0
#define PIN_NEXT 14

#define WIDTH 320
#define HEIGHT 170
#define GAP_Y 35 // the 170 visible lines start here in the controller's memory
#define BUF_LINES 40

typedef struct {
    uint8_t cmd, data[14], len;
    bool wait;
} lcd_cmd_t;

static const lcd_cmd_t PANEL_INIT[] = {
    {0x11, {0}, 0, true},
    {0x3A, {0x05}, 1, false},
    {0xB2, {0x0B, 0x0B, 0x00, 0x33, 0x33}, 5, false},
    {0xB7, {0x75}, 1, false},
    {0xBB, {0x28}, 1, false},
    {0xC0, {0x2C}, 1, false},
    {0xC2, {0x01}, 1, false},
    {0xC3, {0x1F}, 1, false},
    {0xC6, {0x13}, 1, false},
    {0xD0, {0xA7}, 1, false},
    {0xD0, {0xA4, 0xA1}, 2, false},
    {0xD6, {0xA1}, 1, false},
    {0xE0, {0xF0, 0x05, 0x0A, 0x06, 0x06, 0x03, 0x2B, 0x32, 0x43, 0x36, 0x11, 0x10, 0x2B, 0x32}, 14, false},
    {0xE1, {0xF0, 0x08, 0x0C, 0x0B, 0x09, 0x24, 0x2B, 0x22, 0x43, 0x38, 0x15, 0x16, 0x2F, 0x37}, 14, false},
};

static bool on_sent(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *e, void *ctx)
{
    lv_display_flush_ready(ctx);
    return false;
}

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    esp_lcd_panel_draw_bitmap(lv_display_get_user_data(d), a->x1, a->y1, a->x2 + 1, a->y2 + 1, px);
}

uint32_t sc_board_now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

static void output(int pin, int level)
{
    gpio_config_t c = {.pin_bit_mask = 1ULL << pin, .mode = GPIO_MODE_OUTPUT};
    ESP_ERROR_CHECK(gpio_config(&c));
    gpio_set_level(pin, level);
}

void sc_board_init(void)
{
    output(PIN_BACKLIGHT, 0);
    output(PIN_POWER, 1); // without this the screen stays dark when USB is not connected
    output(PIN_RD, 1);
    gpio_config_t buttons = {
        .pin_bit_mask = 1ULL << PIN_PREV | 1ULL << PIN_NEXT, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
    ESP_ERROR_CHECK(gpio_config(&buttons));

    const size_t bytes = WIDTH * BUF_LINES * 2;
    esp_lcd_i80_bus_handle_t bus;
    esp_lcd_i80_bus_config_t bus_cfg = {
        .dc_gpio_num = PIN_DC,
        .wr_gpio_num = PIN_WR,
        .clk_src = LCD_CLK_SRC_DEFAULT,
        .data_gpio_nums = {39, 40, 41, 42, 45, 46, 47, 48},
        .bus_width = 8,
        .max_transfer_bytes = bytes,
    };
    ESP_ERROR_CHECK(esp_lcd_new_i80_bus(&bus_cfg, &bus));

    lv_init();
    lv_tick_set_cb(sc_board_now_ms);
    lv_display_t *disp = lv_display_create(WIDTH, HEIGHT);

    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_io_i80_config_t io_cfg = {
        .cs_gpio_num = PIN_CS,
        .pclk_hz = 16 * 1000 * 1000,
        .trans_queue_depth = 10,
        .on_color_trans_done = on_sent,
        .user_ctx = disp,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .dc_levels = {.dc_data_level = 1},
        .flags = {.swap_color_bytes = 1},
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_i80(bus, &io_cfg, &io));

    esp_lcd_panel_handle_t panel;
    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = PIN_RES, .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB, .bits_per_pixel = 16};
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io, &panel_cfg, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel, true));
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel, true));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel, false, true));
    ESP_ERROR_CHECK(esp_lcd_panel_set_gap(panel, 0, GAP_Y));
    for (size_t i = 0; i < sizeof PANEL_INIT / sizeof *PANEL_INIT; i++) {
        const lcd_cmd_t *c = &PANEL_INIT[i];
        ESP_ERROR_CHECK(esp_lcd_panel_io_tx_param(io, c->cmd, c->len ? c->data : NULL, c->len));
        if (c->wait) vTaskDelay(pdMS_TO_TICKS(120));
    }
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));

    void *a = heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    void *b = heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    assert(a && b);
    lv_display_set_user_data(disp, panel);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(disp, a, b, bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, flush);
}

void sc_board_backlight(bool on) { gpio_set_level(PIN_BACKLIGHT, on); }
bool sc_board_prev_pressed(void) { return gpio_get_level(PIN_PREV) == 0; }
bool sc_board_next_pressed(void) { return gpio_get_level(PIN_NEXT) == 0; }
