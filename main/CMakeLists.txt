idf_component_register(SRCS "gateway.c" "rtu.c" "reading.c" INCLUDE_DIRS "." REQUIRES esp_driver_uart esp_wifi esp_event esp_netif nvs_flash mqtt esp_timer)
