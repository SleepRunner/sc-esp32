#include "sc_settings.h"

#include <stdio.h>
#include <string.h>

void sc_settings_defaults(sc_settings_t *s)
{
    memset(s, 0, sizeof *s);
    s->port = SC_DEFAULT_PORT;
}

bool sc_settings_complete(const sc_settings_t *s) { return s->has_lang && s->ssid[0] && s->host[0] && s->port; }

static int hex(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    c |= 0x20;
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

// Finds a field and decodes it. Returns its length, 0 when absent, or -1 when it is damaged or too long.
static int field(const char *body, size_t len, const char *name, char *out, size_t cap)
{
    size_t nl = strlen(name), i = 0;
    out[0] = '\0';
    while (i < len) {
        size_t end = i;
        while (end < len && body[end] != '&') end++;
        if (end - i > nl && !memcmp(body + i, name, nl) && body[i + nl] == '=') {
            size_t o = 0;
            for (size_t p = i + nl + 1; p < end; p++) {
                char c = body[p];
                if (c == '+') c = ' ';
                else if (c == '%') {
                    int h = p + 2 < end ? hex(body[p + 1]) : -1, l = p + 2 < end ? hex(body[p + 2]) : -1;
                    if (h < 0 || l < 0) return -1;
                    c = (char)(h << 4 | l);
                    p += 2;
                }
                if (!c || o + 1 >= cap) return -1;
                out[o++] = c;
            }
            out[o] = '\0';
            return (int)o;
        }
        i = end + 1;
    }
    return 0;
}

static bool space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

static int trim(char *s)
{
    size_t n = strlen(s), a = 0;
    while (n && space(s[n - 1])) n--;
    while (a < n && space(s[a])) a++;
    memmove(s, s + a, n - a);
    s[n - a] = '\0';
    return (int)(n - a);
}

static bool printable(const char *s)
{
    for (; *s; s++)
        if ((unsigned char)*s < 0x20 || (unsigned char)*s > 0x7E) return false;
    return true;
}

sc_form_result_t sc_settings_apply_form(sc_settings_t *s, const char *body, size_t len)
{
    sc_settings_t n = *s;
    char v[256];
    int l;

    if (field(body, len, "lang", v, sizeof v) > 0) {
        n.lang = !strcmp(v, "ru") ? SC_LANG_RU : SC_LANG_EN;
        n.has_lang = true;
    }

    l = field(body, len, "ssid", v, sizeof v);
    if (l < 1 || l > 32) return SC_FORM_SSID;
    strcpy(n.ssid, v);

    l = field(body, len, "wifi_pass", v, sizeof v);
    if (l < 0 || (l > 0 && (l < 8 || l > 63))) return SC_FORM_WIFI_PASS;
    if (l > 0) strcpy(n.wifi_pass, v);
    if (field(body, len, "open", v, sizeof v) > 0) n.wifi_pass[0] = '\0';

    if (field(body, len, "host", v, sizeof v) < 0) return SC_FORM_HOST;
    l = trim(v);
    if (l < 1 || l > 63 || !printable(v) || strpbrk(v, " /:@")) return SC_FORM_HOST;
    strcpy(n.host, v);

    l = field(body, len, "port", v, sizeof v);
    if (l < 0) return SC_FORM_PORT;
    l = trim(v);
    unsigned port = 0;
    if (l == 0) port = SC_DEFAULT_PORT;
    if (l > 5) return SC_FORM_PORT;
    for (int i = 0; i < l; i++) {
        if (v[i] < '0' || v[i] > '9') return SC_FORM_PORT;
        port = port * 10 + (unsigned)(v[i] - '0');
    }
    if (port < 1 || port > 65535) return SC_FORM_PORT;
    n.port = (uint16_t)port;

    if (field(body, len, "passphrase", v, sizeof v) < 0) return SC_FORM_PASSPHRASE;
    l = trim(v);
    if (l > 128 || !printable(v)) return SC_FORM_PASSPHRASE;
    if (l > 0) strcpy(n.passphrase, v);

    *s = n;
    return SC_FORM_OK;
}

sc_text_t sc_form_error_text(sc_form_result_t r)
{
    switch (r) {
    case SC_FORM_WIFI_PASS: return TX_E_WIFI_PASS;
    case SC_FORM_HOST: return TX_E_HOST;
    case SC_FORM_PORT: return TX_E_PORT;
    case SC_FORM_PASSPHRASE: return TX_E_PASSPHRASE;
    default: return TX_E_SSID;
    }
}

void sc_html_escape(char *out, size_t cap, const char *in)
{
    size_t o = 0;
    for (; *in; in++) {
        const char *e = NULL;
        switch (*in) {
        case '&': e = "&amp;"; break;
        case '<': e = "&lt;"; break;
        case '>': e = "&gt;"; break;
        case '"': e = "&quot;"; break;
        case '\'': e = "&#39;"; break;
        }
        size_t n = e ? strlen(e) : 1;
        if (o + n >= cap) break;
        memcpy(out + o, e ? e : in, n);
        o += n;
    }
    out[o] = '\0';
}

void sc_wifi_qr(char *out, size_t cap, const char *ssid, const char *pass)
{
    snprintf(out, cap, "WIFI:T:WPA;S:%s;P:%s;;", ssid, pass);
}
