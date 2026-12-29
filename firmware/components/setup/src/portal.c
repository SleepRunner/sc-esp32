#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bootloader_random.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "sc_board.h"
#include "sc_setup.h"

#define URL "http://192.168.4.1"
#define MAX_BODY 2048

static const char *TAG = "setup";
static sc_settings_t current; // written by the web server task, except for the language
static _Atomic int lang;
static atomic_bool saved;
static _Atomic uint32_t last_request;

static esp_err_t send_page(httpd_req_t *r, bool form, sc_form_result_t result)
{
    char *html = malloc(SC_PAGE_BYTES);
    if (!html) return httpd_resp_send_500(r);
    current.lang = lang;
    bool ok = form ? sc_page_form(html, SC_PAGE_BYTES, &current) : sc_page_result(html, SC_PAGE_BYTES, current.lang, result);
    httpd_resp_set_type(r, "text/html; charset=utf-8");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    if (!form && result != SC_FORM_OK) httpd_resp_set_status(r, "400 Bad Request");
    esp_err_t e = ok ? httpd_resp_sendstr(r, html) : httpd_resp_send_500(r);
    free(html);
    return e;
}

static esp_err_t get_form(httpd_req_t *r)
{
    last_request = sc_board_now_ms();
    return send_page(r, true, SC_FORM_OK);
}

static esp_err_t post_save(httpd_req_t *r)
{
    last_request = sc_board_now_ms();
    if (saved || r->content_len > MAX_BODY) return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "bad request");
    char *body = malloc(MAX_BODY);
    if (!body) return httpd_resp_send_500(r);
    size_t got = 0;
    while (got < r->content_len) {
        int n = httpd_req_recv(r, body + got, r->content_len - got);
        if (n <= 0) {
            free(body);
            return ESP_FAIL;
        }
        got += n;
    }
    current.lang = lang;
    sc_settings_t next = current;
    sc_form_result_t result = sc_settings_apply_form(&next, body, got);
    free(body);
    if (result == SC_FORM_OK) {
        if (!sc_store_save(&next)) return httpd_resp_send_500(r);
        current = next;
        lang = next.lang;
    }
    esp_err_t e = send_page(r, false, result);
    if (result == SC_FORM_OK) saved = true;
    return e;
}

// Phones ask for a known address to see if there is internet. The redirect makes them open the page.
static esp_err_t redirect(httpd_req_t *r, httpd_err_code_t code)
{
    httpd_resp_set_status(r, "302 Found");
    httpd_resp_set_hdr(r, "Location", URL "/");
    return httpd_resp_sendstr(r, "setup");
}

// Answers every DNS question with this device's address.
static void dns_task(void *arg)
{
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in any = {.sin_family = AF_INET, .sin_port = htons(53), .sin_addr.s_addr = htonl(INADDR_ANY)};
    if (fd < 0 || bind(fd, (struct sockaddr *)&any, sizeof any)) {
        ESP_LOGE(TAG, "no DNS, open " URL " by hand");
        vTaskDelete(NULL);
    }
    for (;;) {
        uint8_t q[300];
        struct sockaddr_in from;
        socklen_t fl = sizeof from;
        int n = recvfrom(fd, q, sizeof q - 16, 0, (struct sockaddr *)&from, &fl);
        if (n < 17 || (q[2] & 0x80) || q[4] || q[5] != 1) continue; // one question, not an answer
        int end = 12;
        while (end < n && q[end]) end += q[end] + 1;
        end += 5; // the zero byte, type and class
        if (end > n) continue;
        bool a = q[end - 4] == 0 && q[end - 3] == 1;
        q[2] = 0x84;
        q[3] = 0;
        memset(q + 6, 0, 6);
        q[7] = a; // other types get an empty answer
        if (a) {
            static const uint8_t answer[] = {0xC0, 12, 0, 1, 0, 1, 0, 0, 0, 30, 0, 4, 192, 168, 4, 1};
            memcpy(q + end, answer, sizeof answer);
            end += sizeof answer;
        }
        sendto(fd, q, end, 0, (struct sockaddr *)&from, fl);
    }
}

void sc_portal_start(const sc_settings_t *s, sc_portal_info_t *info)
{
    current = *s;
    lang = s->lang;
    last_request = sc_board_now_ms();

    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP));
    snprintf(info->ssid, sizeof info->ssid, "SC-Companion-%02X%02X", mac[4], mac[5]);
    // No letters or digits that look alike. The radio is still off, so ask for real entropy.
    static const char set[] = "abcdefghjkmnpqrstuvwxyz23456789";
    bootloader_random_enable();
    for (int i = 0; i < 10; i++) info->pass[i] = set[esp_random() % (sizeof set - 1)];
    bootloader_random_disable();
    info->pass[10] = '\0';
    info->url = URL;

    esp_netif_create_default_wifi_ap();
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    wifi_config_t w = {.ap = {.max_connection = 2, .channel = 6, .authmode = WIFI_AUTH_WPA2_PSK, .ssid_len = strlen(info->ssid)}};
    memcpy(w.ap.ssid, info->ssid, strlen(info->ssid));
    strcpy((char *)w.ap.password, info->pass);
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &w));
    ESP_ERROR_CHECK(esp_wifi_start());

    httpd_handle_t server;
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.lru_purge_enable = true;
    cfg.stack_size = 8192;
    ESP_ERROR_CHECK(httpd_start(&server, &cfg));
    static const httpd_uri_t form = {.uri = "/", .method = HTTP_GET, .handler = get_form};
    static const httpd_uri_t save = {.uri = "/save", .method = HTTP_POST, .handler = post_save};
    httpd_register_uri_handler(server, &form);
    httpd_register_uri_handler(server, &save);
    httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, redirect);
    xTaskCreate(dns_task, "dns", 4096, NULL, 4, NULL);
}

void sc_portal_set_lang(sc_lang_t l) { lang = l; }
bool sc_portal_saved(void) { return saved; }
uint32_t sc_portal_last_request_ms(void) { return last_request; }
