/*
 * MQTT broker tren ESP32-S3.
 *  - Tu phat Wi-Fi (SoftAP), IP cua broker mac dinh 192.168.4.1
 *  - Chay broker Mosquitto o cong CONFIG_BROKER_PORT (khong TLS, khong mat khau MQTT)
 *
 * Observer (publisher) va Subscriber noi vao Wi-Fi nay roi ket noi toi
 * mqtt://192.168.4.1:1883
 */
#include <string.h>
#include "nvs_flash.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "mosq_broker.h"

static const char *TAG = "mqtt_broker";

static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (id == WIFI_EVENT_AP_STACONNECTED) {
        wifi_event_ap_staconnected_t *e = (wifi_event_ap_staconnected_t *)data;
        ESP_LOGI(TAG, "Thiet bi " MACSTR " da noi vao Wi-Fi (aid=%d)", MAC2STR(e->mac), e->aid);
    } else if (id == WIFI_EVENT_AP_STADISCONNECTED) {
        wifi_event_ap_stadisconnected_t *e = (wifi_event_ap_stadisconnected_t *)data;
        ESP_LOGI(TAG, "Thiet bi " MACSTR " da roi Wi-Fi (aid=%d)", MAC2STR(e->mac), e->aid);
    }
}

static void wifi_init_softap(void)
{
    esp_netif_t *ap = esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                               &wifi_event_handler, NULL));

    wifi_config_t wc = { 0 };
    strlcpy((char *)wc.ap.ssid, CONFIG_BROKER_WIFI_SSID, sizeof(wc.ap.ssid));
    strlcpy((char *)wc.ap.password, CONFIG_BROKER_WIFI_PASSWORD, sizeof(wc.ap.password));
    wc.ap.ssid_len       = strlen(CONFIG_BROKER_WIFI_SSID);
    wc.ap.channel        = CONFIG_BROKER_WIFI_CHANNEL;
    wc.ap.max_connection = CONFIG_BROKER_WIFI_MAX_CONN;
    wc.ap.authmode       = WIFI_AUTH_WPA2_PSK;
    if (strlen(CONFIG_BROKER_WIFI_PASSWORD) == 0) {
        wc.ap.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wc));
    ESP_ERROR_CHECK(esp_wifi_start());

    esp_netif_ip_info_t ip;
    ESP_ERROR_CHECK(esp_netif_get_ip_info(ap, &ip));
    ESP_LOGI(TAG, "SoftAP san sang: SSID=\"%s\" kenh=%d IP broker=" IPSTR,
             CONFIG_BROKER_WIFI_SSID, CONFIG_BROKER_WIFI_CHANNEL, IP2STR(&ip.ip));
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
    wifi_init_softap();

    struct mosq_broker_config config = {
        .host    = "0.0.0.0",
        .port    = CONFIG_BROKER_PORT,
        .tls_cfg = NULL,
    };
    ESP_LOGI(TAG, "Bat dau broker MQTT, cong %d", CONFIG_BROKER_PORT);

    /* Broker chay mai trong task nay */
    mosq_broker_run(&config);
}
