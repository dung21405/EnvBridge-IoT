#include "app_mqtt.h"

#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include <inttypes.h>
#include "esp_system.h"
#include "esp_event.h"
#include "esp_log.h"
#include "mqtt_client.h"

static const char *TAG = "MQTTS_APP";

/* Các chứng chỉ nhúng từ EMBED_TXTFILES trong CMakeLists.txt */
extern const uint8_t client_cert_pem_start[] asm("_binary_client_crt_start");
extern const uint8_t client_cert_pem_end[]   asm("_binary_client_crt_end");
extern const uint8_t client_key_pem_start[]  asm("_binary_client_key_start");
extern const uint8_t client_key_pem_end[]    asm("_binary_client_key_end");
extern const uint8_t server_cert_pem_start[] asm("_binary_mosquitto_org_crt_start");
extern const uint8_t server_cert_pem_end[]   asm("_binary_mosquitto_org_crt_end");

static esp_mqtt_client_handle_t s_mqtt_client    = NULL;
static volatile bool            s_mqtt_connected = false;
static mqtt_data_cb_t           s_data_callback  = NULL;

static void log_error_if_nonzero(const char *message, int error_code)
{
    if (error_code != 0) {
        ESP_LOGE(TAG, "Last error %s: 0x%x", message, error_code);
    }
}

static void mqtt_event_handler(void *handler_args, esp_event_base_t base,
                               int32_t event_id, void *event_data)
{
    (void)handler_args;
    ESP_LOGD(TAG, "Event dispatched from event loop base=%s, event_id=%" PRIi32, base, event_id);

    esp_mqtt_event_handle_t  event  = (esp_mqtt_event_handle_t)event_data;
    esp_mqtt_client_handle_t client = event->client;

    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        s_mqtt_connected = true;
        ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");

        if (sizeof(MQTT_DEFAULT_SUB_TOPIC) > 1) {
            int msg_id = esp_mqtt_client_subscribe(client, MQTT_DEFAULT_SUB_TOPIC, 0);
            ESP_LOGI(TAG, "Subscribed to %s, msg_id=%d", MQTT_DEFAULT_SUB_TOPIC, msg_id);
        }
        break;

    case MQTT_EVENT_DISCONNECTED:
        s_mqtt_connected = false;
        ESP_LOGW(TAG, "MQTT_EVENT_DISCONNECTED");
        break;

    case MQTT_EVENT_SUBSCRIBED:
        ESP_LOGI(TAG, "MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
        break;

    case MQTT_EVENT_UNSUBSCRIBED:
        ESP_LOGI(TAG, "MQTT_EVENT_UNSUBSCRIBED, msg_id=%d", event->msg_id);
        break;

    case MQTT_EVENT_PUBLISHED:
        ESP_LOGD(TAG, "MQTT_EVENT_PUBLISHED, msg_id=%d", event->msg_id);
        break;

    case MQTT_EVENT_DATA:
        ESP_LOGI(TAG, "MQTT_EVENT_DATA: topic=%.*s | data=%.*s",
                 event->topic_len, event->topic,
                 event->data_len, event->data);
        if (s_data_callback != NULL) {
            s_data_callback(event->topic, event->topic_len,
                            event->data, event->data_len);
        }
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "MQTT_EVENT_ERROR");
        if (event->error_handle != NULL &&
            event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
            log_error_if_nonzero("reported from esp-tls", event->error_handle->esp_tls_last_esp_err);
            log_error_if_nonzero("reported from tls stack", event->error_handle->esp_tls_stack_err);
            log_error_if_nonzero("captured as transport's socket errno", event->error_handle->esp_transport_sock_errno);
            ESP_LOGE(TAG, "Last errno string (%s)", strerror(event->error_handle->esp_transport_sock_errno));
        }
        break;

    default:
        ESP_LOGD(TAG, "Other event id: %d", event->event_id);
        break;
    }
}

esp_err_t mqtt_app_start(void)
{
    if (s_mqtt_client != NULL) {
        ESP_LOGW(TAG, "MQTT client already started");
        return ESP_ERR_INVALID_STATE;
    }

    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address.uri = MQTT_BROKER_URI,
            .verification.certificate = (const char *)server_cert_pem_start,
        },
        .credentials = {
            .authentication = {
                .certificate = (const char *)client_cert_pem_start,
                .key = (const char *)client_key_pem_start,
            },
        },
    };

    ESP_LOGI(TAG, "Starting MQTTS client (%s), free heap: %" PRIu32 " bytes",
             MQTT_BROKER_URI, esp_get_free_heap_size());

    s_mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    if (s_mqtt_client == NULL) {
        ESP_LOGE(TAG, "Failed to init MQTT client");
        return ESP_FAIL;
    }

    esp_err_t err = esp_mqtt_client_register_event(s_mqtt_client,
                                                   ESP_EVENT_ANY_ID,
                                                   mqtt_event_handler,
                                                   NULL);
    if (err != ESP_OK) {
        esp_mqtt_client_destroy(s_mqtt_client);
        s_mqtt_client = NULL;
        return err;
    }

    err = esp_mqtt_client_start(s_mqtt_client);
    if (err != ESP_OK) {
        esp_mqtt_client_destroy(s_mqtt_client);
        s_mqtt_client = NULL;
        return err;
    }

    return ESP_OK;
}

esp_err_t mqtt_app_stop(void)
{
    if (s_mqtt_client == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    s_mqtt_connected = false;
    esp_mqtt_client_stop(s_mqtt_client);
    esp_mqtt_client_destroy(s_mqtt_client);
    s_mqtt_client = NULL;
    return ESP_OK;
}

bool mqtt_app_is_connected(void)
{
    return s_mqtt_connected;
}

int mqtt_app_publish(const char *topic, const char *data, int len, int qos, int retain)
{
    if (s_mqtt_client == NULL || !s_mqtt_connected || topic == NULL || data == NULL) {
        return -1;
    }
    return esp_mqtt_client_publish(s_mqtt_client, topic, data, len, qos, retain);
}

int mqtt_app_subscribe(const char *topic, int qos)
{
    if (s_mqtt_client == NULL || !s_mqtt_connected || topic == NULL) {
        return -1;
    }
    return esp_mqtt_client_subscribe(s_mqtt_client, topic, qos);
}

int mqtt_app_unsubscribe(const char *topic)
{
    if (s_mqtt_client == NULL || !s_mqtt_connected || topic == NULL) {
        return -1;
    }
    return esp_mqtt_client_unsubscribe(s_mqtt_client, topic);
}

void mqtt_app_set_data_callback(mqtt_data_cb_t cb)
{
    s_data_callback = cb;
}
