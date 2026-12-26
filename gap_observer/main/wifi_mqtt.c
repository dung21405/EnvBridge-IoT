#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "mqtt_client.h"
#include "wifi_mqtt.h"

static const char *TAG = "WIFI_MQTT";

static esp_mqtt_client_handle_t s_mqtt = NULL;
static volatile bool s_mqtt_connected = false;
static bool s_mqtt_started = false;
static int64_t s_last_pub_us = 0;

/* ---------------- MQTT ---------------- */
static void mqtt_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
        s_mqtt_connected = true;
        ESP_LOGI(TAG, "Da ket noi broker %s", CONFIG_OBS_BROKER_URI);
        break;
    case MQTT_EVENT_DISCONNECTED:
        s_mqtt_connected = false;
        ESP_LOGW(TAG, "Mat ket noi broker, se tu ket noi lai");
        break;
    case MQTT_EVENT_ERROR:
        ESP_LOGW(TAG, "Loi MQTT");
        break;
    default:
        break;
    }
}

static void mqtt_start(void)
{
    if (s_mqtt_started) {
        return;
    }
    esp_mqtt_client_config_t cfg = {
        .broker.address.uri = CONFIG_OBS_BROKER_URI,
    };
    s_mqtt = esp_mqtt_client_init(&cfg);
    ESP_ERROR_CHECK(esp_mqtt_client_register_event(s_mqtt, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL));
    ESP_ERROR_CHECK(esp_mqtt_client_start(s_mqtt));
    s_mqtt_started = true;
}

void mqtt_publish_sensor(const uint8_t bda[6], int8_t rssi,
                         int16_t raw_temp, uint16_t raw_humi,
                         uint8_t status, uint8_t seq)
{
    if (!s_mqtt_connected || s_mqtt == NULL) {
        return;
    }

    /* Gioi han toc do gui: BLE co the bat cung 1 goi nhieu lan moi giay */
    int64_t now = esp_timer_get_time();
    if (s_last_pub_us != 0 && (now - s_last_pub_us) < (int64_t)CONFIG_OBS_PUBLISH_MIN_MS * 1000) {
        return;
    }

    char json[160];
    int n = snprintf(json, sizeof(json),
                     "{\"dev\":\"%02x:%02x:%02x:%02x:%02x:%02x\",\"t\":%.1f,\"h\":%.1f,"
                     "\"rssi\":%d,\"st\":%d,\"seq\":%u}",
                     bda[0], bda[1], bda[2], bda[3], bda[4], bda[5],
                     raw_temp / 10.0f, raw_humi / 10.0f,
                     rssi, (int8_t)status, (unsigned)seq);
    if (n <= 0 || n >= (int)sizeof(json)) {
        return;
    }

    int id = esp_mqtt_client_publish(s_mqtt, CONFIG_OBS_TOPIC, json, n, 0, 0);
    if (id >= 0) {
        s_last_pub_us = now;
        ESP_LOGI(TAG, "Publish %s: %s", CONFIG_OBS_TOPIC, json);
    }
}

/* ---------------- Wi-Fi (station) ---------------- */
static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_mqtt_connected = false;
        ESP_LOGW(TAG, "Mat Wi-Fi \"%s\", thu noi lai...", CONFIG_OBS_WIFI_SSID);
        vTaskDelay(pdMS_TO_TICKS(1000));
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *e = (ip_event_got_ip_t *)data;
        ESP_LOGI(TAG, "Da noi Wi-Fi, IP cua board: " IPSTR, IP2STR(&e->ip_info.ip));
        mqtt_start();
    }
}

void wifi_mqtt_start(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL));

    wifi_config_t wc = { 0 };
    strlcpy((char *)wc.sta.ssid, CONFIG_OBS_WIFI_SSID, sizeof(wc.sta.ssid));
    strlcpy((char *)wc.sta.password, CONFIG_OBS_WIFI_PASSWORD, sizeof(wc.sta.password));
    if (strlen(CONFIG_OBS_WIFI_PASSWORD) == 0) {
        wc.sta.threshold.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wc));
    ESP_ERROR_CHECK(esp_wifi_start());
}
