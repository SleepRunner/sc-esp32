// The device settings and the rules for the setup form.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sc_i18n.h"

#define SC_DEFAULT_PORT 2942

typedef struct {
    bool has_lang;
    sc_lang_t lang;
    char ssid[33];
    char wifi_pass[64];
    char host[64];
    uint16_t port;
    char passphrase[129];
} sc_settings_t;

typedef enum { SC_FORM_OK, SC_FORM_SSID, SC_FORM_WIFI_PASS, SC_FORM_HOST, SC_FORM_PORT, SC_FORM_PASSPHRASE } sc_form_result_t;

void sc_settings_defaults(sc_settings_t *s);
// True when the device knows the network and the game PC.
bool sc_settings_complete(const sc_settings_t *s);
// Applies an application/x-www-form-urlencoded body. Changes *s only when the whole form is good.
// An empty password field keeps the saved password.
sc_form_result_t sc_settings_apply_form(sc_settings_t *s, const char *body, size_t len);
sc_text_t sc_form_error_text(sc_form_result_t r);
// Escapes text for HTML content and attributes; cuts it when it does not fit.
void sc_html_escape(char *out, size_t cap, const char *in);
// Writes the text of the QR code that joins the setup network.
void sc_wifi_qr(char *out, size_t cap, const char *ssid, const char *pass);

// The setup pages, whole HTML documents. Return false when out is too small. They never hold a password.
#define SC_PAGE_BYTES 8192
bool sc_page_form(char *out, size_t cap, const sc_settings_t *s);
bool sc_page_result(char *out, size_t cap, sc_lang_t lang, sc_form_result_t r);
