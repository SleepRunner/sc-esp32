// Numbers to text, and values to warning levels.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sc_i18n.h"
#include "sc_snapshot.h"

#define SC_NO_DATA "--"

typedef enum { SC_LEVEL_NONE, SC_LEVEL_OK, SC_LEVEL_WARN, SC_LEVEL_CRIT } sc_level_t;

sc_level_t sc_level_integrity(sc_optf_t v); // hull, shields, vitals: 50 % and 25 %
sc_level_t sc_level_fuel(sc_optf_t v);      // 20 % and 10 %
sc_optf_t sc_gauge_ratio(sc_gauge_t g);     // no value when the maximum is unknown

void sc_fmt_percent(char *out, size_t cap, sc_optf_t ratio);
void sc_fmt_speed(char *out, size_t cap, sc_optf_t mps, sc_lang_t lang);
void sc_fmt_distance(char *out, size_t cap, sc_optf_t m, sc_lang_t lang);
void sc_fmt_eta(char *out, size_t cap, sc_optf_t seconds);
void sc_fmt_money(char *out, size_t cap, int64_t amount);
