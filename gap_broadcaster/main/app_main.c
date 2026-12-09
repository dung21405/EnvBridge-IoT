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

static const char *TAG = "BLE_RECV";

/* ---------------- BLE ---------------- */
#define TARGET_SERVICE_UUID     0x181A      // Environmental Sensing
#define TARGET_COMPANY_ID       0xFFFF

/* ---------------- UART1 ---------------- */
#define MIN_UART_NUM            UART_NUM_1
#define MIN_UART_BAUD           115200
#define MIN_UART_TX_PIN         17
#define UART_TX_BUF_SIZE        1024
#define UART_RX_BUF_SIZE        256

/* ---------------- MIN ---------------- */
#define MIN_PORT                MIN_UART_NUM
#define MIN_ID_SENSOR_DATA      0x01

/* ---------------- FreeRTOS ---------------- */
#define SENSOR_QUEUE_LEN        16
#define MIN_TX_TASK_STACK       4096
#define MIN_TX_TASK_PRIO        5

typedef struct {
    uint8_t  bda[6];
    int8_t   rssi;
    int16_t  raw_temp;
    uint16_t raw_humi;
    uint8_t  status;
} sensor_msg_t;

static struct min_context min;
static uint8_t            s_sensor_seq = 0;
static QueueHandle_t      s_sensor_queue = NULL;

static esp_ble_scan_params_t ble_scan_params = {
    .scan_type          = BLE_SCAN_TYPE_PASSIVE,
    .own_addr_type      = BLE_ADDR_TYPE_PUBLIC,
    .scan_filter_policy = BLE_SCAN_FILTER_ALLOW_ALL,
    .scan_interval      = 0x50, // 50ms
    .scan_window        = 0x30, // 30ms
    .scan_duplicate     = BLE_SCAN_DUPLICATE_DISABLE
};

/**
 * Kiểm tra gói quảng bá có chứa Service UUID 16-bit mục tiêu không
 */
static bool has_target_service_uuid16(const uint8_t *adv_data, uint8_t adv_len, uint16_t target_uuid)
{
    uint8_t uuid_len = 0;
    const uint8_t *uuid_list = esp_ble_resolve_adv_data_by_type(
        (uint8_t *)adv_data, adv_len, ESP_BLE_AD_TYPE_16SRV_CMPL, &uuid_len);

    if (uuid_list == NULL) {
        uuid_list = esp_ble_resolve_adv_data_by_type(
            (uint8_t *)adv_data, adv_len, ESP_BLE_AD_TYPE_16SRV_PART, &uuid_len);
    }

    if (uuid_list == NULL || uuid_len < 2) {
        return false;
    }

    for (uint8_t i = 0; i + 1 < uuid_len; i += 2) {
        uint16_t uuid = (uint16_t)(uuid_list[i + 1] << 8) | uuid_list[i];
        if (uuid == target_uuid) {
            return true;
        }
    }
    return false;
}

/**
 * Producer: Phân tích nhanh gói quảng bá và đẩy vào FreeRTOS Queue
 */
static void parse_broadcaster_adv(const uint8_t *bda, const uint8_t *adv_data, uint8_t adv_len, int rssi)
{
    if (!has_target_service_uuid16(adv_data, adv_len, TARGET_SERVICE_UUID)) {
        return;
    }

    uint8_t mfg_len = 0;
    const uint8_t *mfg_data = esp_ble_resolve_adv_data_by_type(
        (uint8_t *)adv_data, adv_len, ESP_BLE_AD_MANUFACTURER_SPECIFIC_TYPE, &mfg_len);

    if (mfg_data == NULL || mfg_len < 7) {
        return;
    }

    uint16_t company_id = (uint16_t)(mfg_data[1] << 8) | mfg_data[0];
    if (company_id != TARGET_COMPANY_ID) {
        return;
    }

    const uint8_t *p = &mfg_data[2];
    sensor_msg_t msg;
    memcpy(msg.bda, bda, 6);
    msg.rssi     = (int8_t)rssi;
    msg.raw_temp = (int16_t)((p[1] << 8) | p[0]);
    msg.raw_humi = (uint16_t)((p[3] << 8) | p[2]);
    msg.status   = p[4];

    // Đẩy vào queue không block (timeout = 0) để không làm chậm BLE callback
    if (s_sensor_queue != NULL) {
        if (xQueueSend(s_sensor_queue, &msg, 0) != pdTRUE) {
            ESP_LOGW(TAG, "Sensor queue full, dropping packet");
        }
    }
}

/**
 * Consumer Task: Nhận dữ liệu từ Queue, đóng gói MIN frame và gửi qua UART1
 */
static void min_tx_task(void *pvParameters)
{
    sensor_msg_t msg;
    uint8_t payload[13];

    while (1) {
        // Chờ dữ liệu mới từ queue (không tốn CPU khi không có gói tin)
        if (xQueueReceive(s_sensor_queue, &msg, portMAX_DELAY) == pdTRUE) {
            ESP_LOGI(TAG, "[" ESP_BD_ADDR_STR "] RSSI: %d dBm | Temp: %.1f C | Humi: %.1f %% | Status: %u",
                     ESP_BD_ADDR_HEX(msg.bda), msg.rssi,
                     msg.raw_temp / 10.0f, msg.raw_humi / 10.0f, msg.status);

            memcpy(&payload[0], msg.bda, 6);
            payload[6]  = (uint8_t)msg.rssi;
            payload[7]  = (uint8_t)(msg.raw_temp & 0xFF);
            payload[8]  = (uint8_t)((msg.raw_temp >> 8) & 0xFF);
            payload[9]  = (uint8_t)(msg.raw_humi & 0xFF);
            payload[10] = (uint8_t)((msg.raw_humi >> 8) & 0xFF);
            payload[11] = msg.status;
            payload[12] = s_sensor_seq++;

            min_send_frame(&min, MIN_ID_SENSOR_DATA, payload, sizeof(payload));
        }
    }
}

static void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param)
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
            parse_broadcaster_adv(param->scan_rst.bda,
                                  param->scan_rst.ble_adv,
                                  param->scan_rst.adv_data_len,
                                  param->scan_rst.rssi);
        }
        break;

    case ESP_GAP_BLE_SCAN_STOP_COMPLETE_EVT:
        ESP_LOGI(TAG, "BLE Observer scanning stopped");
        break;

    default:
        break;
    }
}

static void min_uart_init(void)
{
    const uart_config_t uart_config = {
        .baud_rate  = MIN_UART_BAUD,
        .data_bits  = UART_DATA_8_BITS,
        .parity     = UART_PARITY_DISABLE,
        .stop_bits  = UART_STOP_BITS_1,
        .flow_ctrl  = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    ESP_ERROR_CHECK(uart_driver_install(MIN_UART_NUM, UART_RX_BUF_SIZE, UART_TX_BUF_SIZE, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(MIN_UART_NUM, &uart_config));
    ESP_ERROR_CHECK(uart_set_pin(MIN_UART_NUM, MIN_UART_TX_PIN, UART_PIN_NO_CHANGE,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    min_init_context(&min, MIN_PORT);

    ESP_LOGI(TAG, "UART1 MIN TX ready: TX=GPIO%d @%d baud", MIN_UART_TX_PIN, MIN_UART_BAUD);
}

void app_main(void)
{
    min_uart_init();

    // 1. Khởi tạo Queue và Task gửi MIN trước khi bật BLE
    s_sensor_queue = xQueueCreate(SENSOR_QUEUE_LEN, sizeof(sensor_msg_t));
    configASSERT(s_sensor_queue != NULL);

    BaseType_t task_ok = xTaskCreate(
        min_tx_task,
        "min_tx_task",
        MIN_TX_TASK_STACK,
        NULL,
        MIN_TX_TASK_PRIO,
        NULL
    );
    configASSERT(task_ok == pdPASS);

    // 2. Khởi tạo NVS và BLE stack
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));

    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bt_controller_init(&bt_cfg));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_BLE));

    ESP_ERROR_CHECK(esp_bluedroid_init());
    ESP_ERROR_CHECK(esp_bluedroid_enable());

    ESP_ERROR_CHECK(esp_ble_gap_register_callback(gap_event_handler));
    ESP_ERROR_CHECK(esp_ble_gap_set_scan_params(&ble_scan_params));
}