// Saved settings, and the access point with the page that changes them.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "sc_settings.h"

void sc_store_init(void);
void sc_store_load(sc_settings_t *s);
bool sc_store_save(const sc_settings_t *s);
uint8_t sc_store_page(void);
void sc_store_set_page(uint8_t page);

typedef struct {
    char ssid[24], pass[12];
    const char *url;
} sc_portal_info_t;

// Opens the access point. The page works on a copy of *s.
void sc_portal_start(const sc_settings_t *s, sc_portal_info_t *info);
void sc_portal_set_lang(sc_lang_t lang);
bool sc_portal_saved(void);
uint32_t sc_portal_last_request_ms(void);
