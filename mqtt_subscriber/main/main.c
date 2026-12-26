/*
 * MQTT subscriber (ESP32-S3).
 *  1. Noi vao Wi-Fi do broker phat ra (SoftAP).
 *  2. Ket noi broker, subscribe topic.
 *  3. Moi khi co tin, in nhiet do / do am ra Serial.
 *
 * Payload mong doi (do gap_observer gui):
 *   {"dev":"aa:bb:cc:dd:ee:ff","t":25.3,"h":60.5,"rssi":-60,"st":0,"seq":12}
 */
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "nvs_flash.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "cJSON.h"

static const char *TAG = "MQTT_SUB";

static esp_mqtt_client_handle_t s_mqtt = NULL;
static bool s_mqtt_started = false;

/* ---------------- MQTT ---------------- */
static void print_sensor_json(const char *data, int len)
{
    cJSON *root = cJSON_ParseWithLength(data, len);
    if (root == NULL) {
        printf("[MQTT] Tin khong phai JSON: %.*s\n", len, data);
        return;
    }

    const cJSON *dev  = cJSON_GetObjectItem(root, "dev");
    const cJSON *t    = cJSON_GetObjectItem(root, "t");
    const cJSON *h    = cJSON_GetObjectItem(root, "h");
    const cJSON *rssi = cJSON_GetObjectItem(root, "rssi");
    const cJSON *st   = cJSON_GetObjectItem(root, "st");
    const cJSON *seq  = cJSON_GetObjectItem(root, "seq");

    printf("[MQTT] dev=%s | T=%.1f C | H=%.1f %% | RSSI=%d dBm | status=%d | seq=%d\n",
           cJSON_IsString(dev) ? dev->valuestring : "?",
           cJSON_IsNumber(t) ? t->valuedouble : 0.0,
           cJSON_IsNumber(h) ? h->valuedouble : 0.0,
           cJSON_IsNumber(rssi) ? rssi->valueint : 0,
           cJSON_IsNumber(st) ? st->valueint : -1,
           cJSON_IsNumber(seq) ? seq->valueint : -1);
    cJSON_Delete(root);
}

static void mqtt_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    esp_mqtt_event_handle_t ev = (esp_mqtt_event_handle_t)data;

    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "Da ket noi broker %s", CONFIG_SUB_BROKER_URI);
        esp_mqtt_client_subscribe(ev->client, CONFIG_SUB_TOPIC, 0);
        break;
    case MQTT_EVENT_SUBSCRIBED:
        ESP_LOGI(TAG, "Da subscribe topic \"%s\", dang cho du lieu...", CONFIG_SUB_TOPIC);
        break;
    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGW(TAG, "Mat ket noi broker, se tu ket noi lai");
        break;
    case MQTT_EVENT_DATA:
        /* Tin ngan nen luon den tron ven 1 lan; bo qua tin bi chia manh */
        if (ev->current_data_offset == 0 && ev->data_len == ev->total_data_len) {
            print_sensor_json(ev->data, ev->data_len);
        }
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
        .broker.address.uri = CONFIG_SUB_BROKER_URI,
    };
    s_mqtt = esp_mqtt_client_init(&cfg);
    ESP_ERROR_CHECK(esp_mqtt_client_register_event(s_mqtt, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL));
    ESP_ERROR_CHECK(esp_mqtt_client_start(s_mqtt));
    s_mqtt_started = true;
}

/* ---------------- Wi-Fi (station) ---------------- */
static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "Mat Wi-Fi \"%s\", thu noi lai...", CONFIG_SUB_WIFI_SSID);
        vTaskDelay(pdMS_TO_TICKS(1000));
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *e = (ip_event_got_ip_t *)data;
        ESP_LOGI(TAG, "Da noi Wi-Fi, IP cua board: " IPSTR, IP2STR(&e->ip_info.ip));
        mqtt_start();
    }
}

static void wifi_init_sta(void)
{
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL));

    wifi_config_t wc = { 0 };
    strlcpy((char *)wc.sta.ssid, CONFIG_SUB_WIFI_SSID, sizeof(wc.sta.ssid));
    strlcpy((char *)wc.sta.password, CONFIG_SUB_WIFI_PASSWORD, sizeof(wc.sta.password));
    if (strlen(CONFIG_SUB_WIFI_PASSWORD) == 0) {
        wc.sta.threshold.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wc));
    ESP_ERROR_CHECK(esp_wifi_start());
}

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    wifi_init_sta();
}
