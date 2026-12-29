// LilyGO T-Display-S3: power, screen and buttons.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Powers the panel and starts LVGL on it. The backlight stays off.
void sc_board_init(void);
void sc_board_backlight(bool on);
bool sc_board_prev_pressed(void); // GPIO0, BOOT
bool sc_board_next_pressed(void); // GPIO14
uint32_t sc_board_now_ms(void);
