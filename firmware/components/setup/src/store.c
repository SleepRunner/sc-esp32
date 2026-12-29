#include "nvs.h"
#include "nvs_flash.h"
#include "sc_setup.h"

#define NS "companion"

void sc_store_init(void)
{
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        e = nvs_flash_init();
    }
    ESP_ERROR_CHECK(e);
}

static void get(nvs_handle_t h, const char *key, char *out, size_t cap)
{
    if (nvs_get_str(h, key, out, &cap) != ESP_OK) out[0] = '\0';
}

void sc_store_load(sc_settings_t *s)
{
    nvs_handle_t h;
    uint8_t lang;
    sc_settings_defaults(s);
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_u8(h, "lang", &lang) == ESP_OK && lang < SC_LANG_COUNT) {
        s->has_lang = true;
        s->lang = lang;
    }
    get(h, "ssid", s->ssid, sizeof s->ssid);
    get(h, "wifi_pass", s->wifi_pass, sizeof s->wifi_pass);
    get(h, "host", s->host, sizeof s->host);
    get(h, "passphrase", s->passphrase, sizeof s->passphrase);
    nvs_get_u16(h, "port", &s->port);
    nvs_close(h);
}

bool sc_store_save(const sc_settings_t *s)
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) return false;
    bool ok = (!s->has_lang || nvs_set_u8(h, "lang", s->lang) == ESP_OK) && nvs_set_str(h, "ssid", s->ssid) == ESP_OK &&
              nvs_set_str(h, "wifi_pass", s->wifi_pass) == ESP_OK && nvs_set_str(h, "host", s->host) == ESP_OK &&
              nvs_set_str(h, "passphrase", s->passphrase) == ESP_OK && nvs_set_u16(h, "port", s->port) == ESP_OK &&
              nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

uint8_t sc_store_page(void)
{
    nvs_handle_t h;
    uint8_t page = 0;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return 0;
    nvs_get_u8(h, "page", &page);
    nvs_close(h);
    return page;
}

void sc_store_set_page(uint8_t page)
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_u8(h, "page", page);
    nvs_commit(h);
    nvs_close(h);
}
