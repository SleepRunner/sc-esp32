#include "sc_format.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static sc_level_t level(sc_optf_t v, float warn, float crit)
{
    if (!v.has) return SC_LEVEL_NONE;
    return v.value < crit ? SC_LEVEL_CRIT : v.value < warn ? SC_LEVEL_WARN : SC_LEVEL_OK;
}

sc_level_t sc_level_integrity(sc_optf_t v) { return level(v, 0.50f, 0.25f); }
sc_level_t sc_level_fuel(sc_optf_t v) { return level(v, 0.20f, 0.10f); }

sc_optf_t sc_gauge_ratio(sc_gauge_t g)
{
    if (!g.has || !(g.max > 0)) return (sc_optf_t){0};
    float r = g.current / g.max;
    return (sc_optf_t){true, r < 0 ? 0 : r > 1 ? 1 : r};
}

void sc_fmt_percent(char *out, size_t cap, sc_optf_t v)
{
    if (!v.has) {
        snprintf(out, cap, SC_NO_DATA);
        return;
    }
    float r = v.value < 0 ? 0 : v.value > 1 ? 1 : v.value;
    int p = (int)lroundf(r * 100);
    // Damage and the last drop of fuel must not be rounded away.
    if (p == 100 && r < 0.9999f) p = 99;
    if (p == 0 && r > 0.0001f) p = 1;
    snprintf(out, cap, "%d%%", p);
}

void sc_fmt_speed(char *out, size_t cap, sc_optf_t v, sc_lang_t lang)
{
    if (!v.has) snprintf(out, cap, SC_NO_DATA);
    else if (fabsf(v.value) < 9999.5f) snprintf(out, cap, "%.0f %s", fabsf(v.value), sc_text(lang, TX_U_MS));
    else snprintf(out, cap, "%.0f %s", fabsf(v.value) / 1000, sc_text(lang, TX_U_KMS));
}

void sc_fmt_distance(char *out, size_t cap, sc_optf_t v, sc_lang_t lang)
{
    float a = fabsf(v.value);
    if (!v.has) snprintf(out, cap, SC_NO_DATA);
    else if (a < 999.5f) snprintf(out, cap, "%.0f %s", v.value + 0.0f, sc_text(lang, TX_U_M));
    else snprintf(out, cap, a < 99950 ? "%.1f %s" : "%.0f %s", v.value / 1000, sc_text(lang, TX_U_KM));
}

void sc_fmt_eta(char *out, size_t cap, sc_optf_t v)
{
    if (!v.has || v.value < 0 || v.value > 359999) {
        snprintf(out, cap, SC_NO_DATA);
        return;
    }
    unsigned t = (unsigned)lroundf(v.value);
    if (t >= 3600) snprintf(out, cap, "%u:%02u:%02u", t / 3600, t / 60 % 60, t % 60);
    else snprintf(out, cap, "%u:%02u", t / 60, t % 60);
}

void sc_fmt_money(char *out, size_t cap, int64_t amount)
{
    char digits[24], text[40];
    uint64_t u = amount < 0 ? 0 - (uint64_t)amount : (uint64_t)amount;
    int n = snprintf(digits, sizeof digits, "%" PRIu64, u), o = 0;
    if (amount < 0) text[o++] = '-';
    for (int i = 0; i < n; i++) {
        if (i && (n - i) % 3 == 0) text[o++] = ' ';
        text[o++] = digits[i];
    }
    text[o] = '\0';
    snprintf(out, cap, "%s aUEC", text);
}
