#include <inttypes.h>
#include <stdio.h>
#include "driver/uart.h"
#include "esp_check.h"
#include "esp_event.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "mqtt_client.h"
#include "nvs_flash.h"
#include "rtu.h"

enum { PORT = UART_NUM_1, TX = 17, RX = 16, DIR = 25, CONNECTED = 1 };
static esp_mqtt_client_handle_t client;
static EventGroupHandle_t status;
static char availability[64], telemetry[64];

static void on_wifi(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (id == WIFI_EVENT_STA_START || id == WIFI_EVENT_STA_DISCONNECTED)
        esp_wifi_connect();
}

static void on_mqtt(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (id == MQTT_EVENT_CONNECTED) {
        esp_mqtt_client_publish(client, availability, "online", 0, 1, 1);
        xEventGroupSetBits(status, CONNECTED);
    } else if (id == MQTT_EVENT_DISCONNECTED) {
        xEventGroupClearBits(status, CONNECTED);
    }
}

static void start_network(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi, NULL));
    wifi_config_t sta = {.sta = {.ssid = CONFIG_GW_SSID, .password = CONFIG_GW_PASSWORD}};
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta));
    ESP_ERROR_CHECK(esp_wifi_start());

    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_STA));
    char root[42];
    snprintf(root, sizeof(root), "lab/modbus/%02x%02x%02x%02x%02x%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    snprintf(availability, sizeof(availability), "%s/availability", root);
    snprintf(telemetry, sizeof(telemetry), "%s/reading", root);
    esp_mqtt_client_config_t cfg = {
        .broker.address.uri = CONFIG_GW_BROKER,
        .session.last_will = {.topic = availability, .msg = "offline", .qos = 1, .retain = 1},
    };
    client = esp_mqtt_client_init(&cfg);
    ESP_ERROR_CHECK(client ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, on_mqtt, NULL));
    ESP_ERROR_CHECK(esp_mqtt_client_start(client));
}

static void start_bus(void)
{
    uart_config_t cfg = {
        .baud_rate = 9600, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_EVEN,
        .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(PORT, 512, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(PORT, &cfg));
    ESP_ERROR_CHECK(uart_set_pin(PORT, TX, RX, DIR, UART_PIN_NO_CHANGE));
    ESP_ERROR_CHECK(uart_set_mode(PORT, UART_MODE_RS485_HALF_DUPLEX));
}

static bool poll_register(int *value)
{
    uint8_t request[8], reply[8];
    rtu_request(request);
    ESP_ERROR_CHECK(uart_flush_input(PORT));
    if (uart_write_bytes(PORT, request, sizeof(request)) != sizeof(request)) return false;
    if (uart_wait_tx_done(PORT, pdMS_TO_TICKS(100)) != ESP_OK) return false;
    // Request one extra byte so a trailing byte within the reply window is rejected.
    int size = uart_read_bytes(PORT, reply, sizeof(reply), pdMS_TO_TICKS(150));
    return size > 0 && rtu_temperature(reply, (size_t)size, value);
}

void app_main(void)
{
    status = xEventGroupCreate();
    ESP_ERROR_CHECK(status ? ESP_OK : ESP_ERR_NO_MEM);
    start_bus();
    start_network();
    int64_t last_good = -1;
    for (;;) {
        int value = 0;
        bool ok = poll_register(&value);
        if (!ok) {
            vTaskDelay(pdMS_TO_TICKS(50));
            ok = poll_register(&value);
        }
        int64_t now = esp_timer_get_time() / 1000;
        char payload[128];
        if (ok) {
            last_good = now;
            snprintf(payload, sizeof(payload),
                     "{\"quality\":\"good\",\"temperature_deci_c\":%d,\"age_ms\":0}", value);
        } else {
            int64_t age = last_good < 0 ? -1 : now - last_good;
            snprintf(payload, sizeof(payload),
                     "{\"quality\":\"stale\",\"temperature_deci_c\":null,\"age_ms\":%" PRId64 "}", age);
        }
        puts(payload);
        if (xEventGroupGetBits(status) & CONNECTED)
            esp_mqtt_client_publish(client, telemetry, payload, 0, 1, 1);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
