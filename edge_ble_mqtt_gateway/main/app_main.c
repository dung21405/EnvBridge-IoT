#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_system.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_bt_main.h"
#include "driver/uart.h"
#include "min.h"
#include "app_mqtt.h"
#include "uart.h"
#include "app_ble.h"
#include "wifi_sta.h"


static const char *TAG = "BLE_OBSERVER";

/* ---------------- MIN ---------------- */
#define MIN_PORT                    MIN_UART_NUM
#define MIN_ID_SENSOR_DATA          0x01
#define MIN_SENSOR_PAYLOAD_LEN      13

static struct min_context min_ctx;
static QueueHandle_t s_sensor_queue = NULL;



void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param)
{
    switch (event) {
    case ESP_GAP_BLE_SCAN_PARAM_SET_COMPLETE_EVT:
        if (param->scan_param_cmpl.status == ESP_BT_STATUS_SUCCESS) {
            esp_ble_gap_start_scanning(0);
        } else {
            ESP_LOGE(TAG, "Set scan params failed, status %d", param->scan_param_cmpl.status);
        }
        break;

    case ESP_GAP_BLE_SCAN_START_COMPLETE_EVT:
        if (param->scan_start_cmpl.status == ESP_BT_STATUS_SUCCESS) {
            ESP_LOGI(TAG, "BLE Observer started (Filtering UUID: 0x%04X)...", TARGET_SERVICE_UUID);
        } else {
            ESP_LOGE(TAG, "Scan start failed, status %d", param->scan_start_cmpl.status);
        }
        break;

    case ESP_GAP_BLE_SCAN_RESULT_EVT:
        if (param->scan_rst.search_evt == ESP_GAP_SEARCH_INQ_RES_EVT) {
            uint8_t adv_len = param->scan_rst.adv_data_len;
            if (adv_len == 0 || adv_len > ESP_BLE_ADV_DATA_LEN_MAX || s_sensor_queue == NULL) {
                break;
            }

            sensor_msg_t msg;
            if (parse_broadcaster_adv(param->scan_rst.bda, (int8_t)param->scan_rst.rssi,
                                      param->scan_rst.ble_adv, adv_len, &msg)) {
                (void)xQueueSend(s_sensor_queue, &msg, 0);
            }
        }
        break;

    case ESP_GAP_BLE_SCAN_STOP_COMPLETE_EVT:
        ESP_LOGI(TAG, "BLE Observer scanning stopped");
        break;

    default:
        break;
    }
}

/**
 * Task duy nhất: Chỉ thức dậy khi s_sensor_queue có dữ liệu để log và gửi MIN qua UART1
 */
static void min_uart_tx_task(void *args)
{
    (void)args;
    sensor_msg_t msg;
    uint8_t      payload[MIN_SENSOR_PAYLOAD_LEN];
    char         mqtt_json[160];
    uint8_t      seq = 0;

    while (1) {
        xQueueReceive(s_sensor_queue, &msg, portMAX_DELAY);

        float   temp    = msg.raw_temp / 10.0f;
        float   humi    = msg.raw_humi / 10.0f;
        uint8_t cur_seq = seq++;

        ESP_LOGI(TAG, "[" ESP_BD_ADDR_STR "] RSSI: %d dBm | Temp: %.1f C | Humi: %.1f %% | Status: %d",
                 ESP_BD_ADDR_HEX(msg.bda), msg.rssi, temp, humi, (int8_t)msg.status);

        memcpy(&payload[0], msg.bda, ESP_BD_ADDR_LEN);
        payload[6]  = (uint8_t)msg.rssi;
        payload[7]  = (uint8_t)(msg.raw_temp & 0xFF);
        payload[8]  = (uint8_t)(((uint16_t)msg.raw_temp >> 8) & 0xFF);
        payload[9]  = (uint8_t)(msg.raw_humi & 0xFF);
        payload[10] = (uint8_t)((msg.raw_humi >> 8) & 0xFF);
        payload[11] = msg.status;
        payload[12] = cur_seq;
        min_send_frame(&min_ctx, MIN_ID_SENSOR_DATA, payload, sizeof(payload));

        // Publisher data JSON lên Mosquitto (Pi 4) nếu MQTTS đang kết nối
        if (mqtt_app_is_connected()) {
            int len = snprintf(mqtt_json, sizeof(mqtt_json),
                               "{\"mac\":\"" ESP_BD_ADDR_STR "\",\"rssi\":%d,"
                               "\"temp\":%.1f,\"humi\":%.1f,\"status\":%u,\"seq\":%u}",
                               ESP_BD_ADDR_HEX(msg.bda), msg.rssi,
                               temp, humi, msg.status, cur_seq);
            if (len > 0 && len < (int)sizeof(mqtt_json)) {
                ESP_LOGI("MQTT", "pulish success");
                mqtt_app_publish(MQTT_PUB_TOPIC_DATA, mqtt_json, len, 0, 0);
            }
        }
    }
}



void app_main(void)
{
    // 1. Khởi tạo NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    //Start wifi and mqtt client
    wifi_sta_start();
    mqtt_app_start();

    // 2. Tạo 1 Queue duy nhất
    s_sensor_queue = xQueueCreate(16, sizeof(sensor_msg_t));
    configASSERT(s_sensor_queue != NULL);

    // 3. Khởi tạo UART1/MIN và BLE
    min_uart_init();
    min_init_context(&min_ctx, MIN_PORT);
    ble_stack_init(gap_event_handler);

    xTaskCreate(min_uart_tx_task, "min_uart_tx", 6144, NULL, 5, NULL);
}