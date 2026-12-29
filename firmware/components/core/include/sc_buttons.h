// Turns the raw levels of the two buttons into gestures.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define SC_DEBOUNCE_MS 25
#define SC_HOLD_MS 3000

typedef enum { SC_BTN_NONE, SC_BTN_PREV, SC_BTN_NEXT, SC_BTN_SETUP } sc_btn_event_t;

typedef struct {
    bool raw[2], down[2];
    uint32_t raw_at[2];
    bool both, fired;
    uint32_t both_at;
} sc_buttons_t;

// Call often. prev and next are true while pressed.
sc_btn_event_t sc_buttons_poll(sc_buttons_t *b, bool prev, bool next, uint32_t now);
// How far the hold of both buttons is, 0 to 100; 0 when they are not held.
uint8_t sc_buttons_hold_percent(const sc_buttons_t *b, uint32_t now);
