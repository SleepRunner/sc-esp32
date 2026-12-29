idf_component_register(SRCS "src/store.c" "src/portal.c" INCLUDE_DIRS "include" REQUIRES core
    PRIV_REQUIRES nvs_flash esp_http_server esp_wifi esp_netif esp_event lwip bootloader_support esp_hw_support board)
