#include "sc_link.h"

#include <stdatomic.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "sc_board.h"

static const char *TAG = "link";
static atomic_bool wifi_ready, retry;
static QueueHandle_t views; // holds only the newest view
static const sc_settings_t *cfg;

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ESP_LOGI(TAG, "Wi-Fi connected");
        wifi_ready = true;
    } else if (base == IP_EVENT && id == IP_EVENT_STA_LOST_IP) {
        wifi_ready = false;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "Wi-Fi lost, reason %d", ((wifi_event_sta_disconnected_t *)data)->reason);
        wifi_ready = false;
        esp_wifi_connect();
    }
}

static void sleep_ms(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }
static bool wifi_up(void) { return wifi_ready; }
static bool take_retry(void) { return atomic_exchange(&retry, false); }
static bool stopped(void) { return false; }

static void publish(const sc_session_view_t *v)
{
    static sc_link_status_t last = -1;
    if (v->status != last) ESP_LOGI(TAG, "status %d, free heap %u", last = v->status, (unsigned)esp_get_free_heap_size());
    xQueueOverwrite(views, v);
}

static void task(void *arg)
{
    static const sc_session_env_t env = {sc_board_now_ms, esp_random, sleep_ms, wifi_up, take_retry, publish, stopped};
    const sc_grpc_target_t target = {cfg->host, cfg->port, cfg->passphrase};
    sc_session_run(&target, &env);
}

void sc_link_start(const sc_settings_t *settings)
{
    cfg = settings;
    views = xQueueCreate(1, sizeof(sc_session_view_t));
    assert(views);
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));

    wifi_config_t w = {0};
    memcpy(w.sta.ssid, cfg->ssid, strlen(cfg->ssid)); // 32 bytes need no terminator
    memcpy(w.sta.password, cfg->wifi_pass, strlen(cfg->wifi_pass));
    w.sta.threshold.authmode = cfg->wifi_pass[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    w.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &w));
    ESP_ERROR_CHECK(esp_wifi_start());
    xTaskCreatePinnedToCore(task, "link", 8192, NULL, 5, NULL, 0);
}

bool sc_link_poll(sc_session_view_t *out) { return xQueueReceive(views, out, 0) == pdTRUE; }
void sc_link_retry(void) { retry = true; }
