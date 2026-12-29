#include <stdarg.h>
#include <stdio.h>

#include "sc_settings.h"

typedef struct {
    char *out;
    size_t cap, len;
    bool full;
} page_t;

__attribute__((format(printf, 2, 3))) static void add(page_t *p, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = p->full ? 0 : vsnprintf(p->out + p->len, p->cap - p->len, fmt, ap);
    va_end(ap);
    if (n < 0 || p->len + (size_t)n >= p->cap) p->full = true;
    else p->len += (size_t)n;
}

static void head(page_t *p, sc_lang_t lang)
{
    add(p, "<!DOCTYPE html><html lang=\"%s\"><head><meta charset=\"utf-8\">"
           "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>SC Companion</title><style>"
           "body{margin:0;background:#06121c;color:#e8f4fa;font:16px/1.4 system-ui,sans-serif}"
           "main{max-width:440px;margin:auto;padding:20px}h1{font-size:22px;color:#4cc3e8}"
           "label{display:block;margin:16px 0 4px}small{color:#9db3c0;display:block;margin-top:4px}"
           "input:not([type=checkbox]),select{box-sizing:border-box;width:100%%;padding:11px;font-size:16px;"
           "color:#e8f4fa;background:#0e2230;border:1px solid #35607a;border-radius:6px}"
           ".c{display:flex;gap:8px;align-items:center}.b{display:block;box-sizing:border-box;width:100%%;margin:24px 0;"
           "padding:13px;font-size:17px;font-weight:600;text-align:center;text-decoration:none;color:#06121c;"
           "background:#4cc3e8;border:0;border-radius:6px}</style></head><body><main><h1>SC Companion</h1>",
        lang == SC_LANG_RU ? "ru" : "en");
}

static bool finish(page_t *p, sc_lang_t lang)
{
    add(p, "<small>%s</small></main></body></html>", sc_text(lang, TX_W_UNOFFICIAL));
    return !p->full;
}

bool sc_page_form(char *out, size_t cap, const sc_settings_t *s)
{
#define T(id) sc_text(s->lang, TX_##id)
    page_t p = {out, cap, 0, false};
    char v[400];
    head(&p, s->lang);
    add(&p, "<p>%s</p><form method=\"post\" action=\"/save\" autocomplete=\"off\">", T(W_INTRO));
    add(&p, "<label for=\"lang\">%s</label><select id=\"lang\" name=\"lang\"><option value=\"en\"%s>English</option>"
            "<option value=\"ru\"%s>Русский</option></select>",
        T(W_LANG), s->lang == SC_LANG_RU ? "" : " selected", s->lang == SC_LANG_RU ? " selected" : "");
    sc_html_escape(v, sizeof v, s->ssid);
    add(&p, "<label for=\"ssid\">%s</label><input id=\"ssid\" name=\"ssid\" maxlength=\"32\" required value=\"%s\">", T(W_SSID), v);
    add(&p, "<label for=\"wp\">%s</label><input id=\"wp\" name=\"wifi_pass\" type=\"password\" maxlength=\"63\" placeholder=\"%s\">",
        T(W_WIFI_PASS), s->wifi_pass[0] ? T(W_KEPT) : "");
    add(&p, "<label class=\"c\"><input type=\"checkbox\" name=\"open\" value=\"1\">%s</label>", T(W_OPEN));
    sc_html_escape(v, sizeof v, s->host);
    add(&p, "<label for=\"host\">%s</label><input id=\"host\" name=\"host\" maxlength=\"63\" required placeholder=\"192.168.1.20\" value=\"%s\">",
        T(W_HOST), v);
    add(&p, "<label for=\"port\">%s</label><input id=\"port\" name=\"port\" type=\"number\" min=\"1\" max=\"65535\" value=\"%u\">",
        T(W_PORT), s->port);
    add(&p, "<label for=\"pp\">%s</label><input id=\"pp\" name=\"passphrase\" type=\"password\" placeholder=\"%s\"><small>",
        T(W_PASSPHRASE), s->passphrase[0] ? T(W_KEPT) : "");
    sc_html_escape(v, sizeof v, T(W_PASSPHRASE_HELP));
    add(&p, "%s</small><button class=\"b\">%s</button></form><p><small>%s</small></p>", v, T(W_SAVE), T(W_NOTICE));
    return finish(&p, s->lang);
#undef T
}

bool sc_page_result(char *out, size_t cap, sc_lang_t lang, sc_form_result_t r)
{
    page_t p = {out, cap, 0, false};
    head(&p, lang);
    add(&p, "<p>%s</p>", sc_text(lang, r == SC_FORM_OK ? TX_W_DONE : sc_form_error_text(r)));
    // Going back keeps what the user typed.
    if (r != SC_FORM_OK) add(&p, "<a class=\"b\" href=\"/\" onclick=\"history.back();return false\">%s</a>", sc_text(lang, TX_W_BACK));
    return finish(&p, lang);
}
