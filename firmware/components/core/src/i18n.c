#include "sc_i18n.h"

static const char *const TEXTS[TX_COUNT][SC_LANG_COUNT] = {
#define X(id, en, ru) {en, ru},
    SC_TEXTS(X)
#undef X
};

const char *sc_text(sc_lang_t lang, sc_text_t id) { return TEXTS[id][lang == SC_LANG_RU]; }
