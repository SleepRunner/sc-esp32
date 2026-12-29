#include "sc_buttons.h"

sc_btn_event_t sc_buttons_poll(sc_buttons_t *b, bool prev, bool next, uint32_t now)
{
    const bool raw[2] = {prev, next};
    sc_btn_event_t ev = SC_BTN_NONE;
    for (int i = 0; i < 2; i++) {
        if (raw[i] != b->raw[i]) {
            b->raw[i] = raw[i];
            b->raw_at[i] = now;
        }
        if (b->down[i] == b->raw[i] || now - b->raw_at[i] < SC_DEBOUNCE_MS) continue;
        b->down[i] = b->raw[i];
        // A press counts on release, so that holding both does not also turn the page.
        if (!b->down[i] && !b->both) ev = i ? SC_BTN_NEXT : SC_BTN_PREV;
    }
    if (b->down[0] && b->down[1]) {
        if (!b->both) {
            b->both = true;
            b->fired = false;
            b->both_at = now;
        }
        if (!b->fired && now - b->both_at >= SC_HOLD_MS) {
            b->fired = true;
            return SC_BTN_SETUP;
        }
    } else if (b->both) {
        b->fired = true; // letting one go ends the hold
        if (!b->down[0] && !b->down[1]) b->both = false;
    }
    return ev;
}

uint8_t sc_buttons_hold_percent(const sc_buttons_t *b, uint32_t now)
{
    if (!b->both || b->fired) return 0;
    uint32_t t = (now - b->both_at) * 100 / SC_HOLD_MS;
    return t < 1 ? 1 : t > 100 ? 100 : (uint8_t)t;
}
