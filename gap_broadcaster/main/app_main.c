/*
 * SPDX-FileCopyrightText: 2021-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */

/****************************************************************************
*
* This demo showcases BLE GATT server. It can send adv data, be connected by client.
* Run the gatt_client demo, the client demo will automatically connect to the gatt_server demo.
* Client demo will enable gatt_server's notify after connection. The two devices will then exchange
* data.
*
****************************************************************************/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_bt_main.h"

#include "dht11.h"

#include "sdkconfig.h"

#define TAG "BLE_BROADCASTER"

// Service UUID 16-bit
#define ENV_SENSING_UUID_LSB 0x1A
#define ENV_SENSING_UUID_MSB 0x18

//phần đầu của gói quảng bá BLE
static uint8_t adv_header[] = {
    /* Flags */
    0x02, ESP_BLE_AD_TYPE_FLAG, 0x06,               // Length 2, Data Type ESP_BLE_AD_TYPE_FLAG, Data 1 (LE General Discoverable Mode, BR/EDR Not Supported)
    
    0x03, ESP_BLE_AD_TYPE_16SRV_CMPL, ENV_SENSING_UUID_LSB, ENV_SENSING_UUID_MSB,
    /* Complete 16-bit Service UUIDs */
    (uint8_t)(3 + DHT11_PACKED_SIZE), ESP_BLE_AD_MANUFACTURER_SPECIFIC_TYPE, 0xFF, 0xFF
};

_Static_assert(sizeof(adv_header) + DHT11_PACKED_SIZE <= 31,
               "Total BLE Legacy Advertising data exceeds 31 bytes!");

static uint8_t raw_adv_data[sizeof(adv_header) + DHT11_PACKED_SIZE];

// Vị trí (index) của nhiệt độ và độ ẩm trong mảng raw_adv_data để dễ cập nhật
#define TEMP_DATA_INDEX (sizeof(raw_adv_data) - 2)
#define HUMI_DATA_INDEX (sizeof(raw_adv_data) - 1)

static esp_ble_adv_params_t adv_params = {
    .adv_int_min        = ESP_BLE_GAP_ADV_ITVL_MS(500),      // Advertising Interval
    .adv_int_max        = ESP_BLE_GAP_ADV_ITVL_MS(1000),
    .adv_type           = ADV_TYPE_NONCONN_IND,             // Mode Broadcaster no connection
    .own_addr_type      = BLE_ADDR_TYPE_PUBLIC,             
    //.peer_addr            =
    //.peer_addr_type       =
    .channel_map        = ADV_CHNL_ALL,                     // All channel (37, 38, 39)
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

static bool is_advertising = false;

static void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param)
{
    switch (event) {
    case ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT:
        if (param->adv_data_raw_cmpl.status == ESP_BT_STATUS_SUCCESS) {
            if (!is_advertising) {
                esp_ble_gap_start_advertising(&adv_params);
            }
        } else {
            ESP_LOGE(TAG, "Set raw adv data failed, status %d", param->adv_data_raw_cmpl.status);
        }
        break;

    case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
        if (param->adv_start_cmpl.status == ESP_BT_STATUS_SUCCESS) {
            is_advertising = true;
            ESP_LOGI(TAG, "Broadcaster started successfully");
        } else {
            ESP_LOGE(TAG, "Advertising start failed, status %d", param->adv_start_cmpl.status);
        }
        break;

    case ESP_GAP_BLE_ADV_STOP_COMPLETE_EVT:
        if (param->adv_stop_cmpl.status == ESP_BT_STATUS_SUCCESS) {
            is_advertising = false;
            ESP_LOGI(TAG, "Advertising stopped");
        }
        break;

    default:
        break;
    }
}

void ble_update_dht11_payload(const uint8_t *payload, size_t len)
{
    if (payload == NULL || len > DHT11_PACKED_SIZE) {
        ESP_LOGE(TAG, "Invalid payload length: %u", (unsigned)len);
        return;
    }

    // Chép dữ liệu mới vào ngay sau phần adv_header
    memcpy(&raw_adv_data[sizeof(adv_header)], payload, len);

    esp_err_t ret = esp_ble_gap_config_adv_data_raw(raw_adv_data, sizeof(adv_header) + len);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Update adv data failed: %s", esp_err_to_name(ret));
    }
}

void dht11_consumer_task(void *pvParameters)
{
    dht11_data_t data;
    uint8_t payload[DHT11_PACKED_SIZE];

    for (;;) {
        /* Block cho đến khi task DHT11 đọc xong lần mới */
        if (dht11_wait_new_data(&data, portMAX_DELAY)) {
            size_t len = dht11_pack(&data, payload, sizeof(payload));
            ESP_LOGI(TAG, "DHT11: T=%.1f C, H=%.1f %% (packed %u bytes)",
                     data.temperature, data.humidity, (unsigned)len);

            ble_update_dht11_payload(payload, len);
        }
    }
}

void app_main(void)
{
    esp_err_t ret;

    memset(raw_adv_data, 0, sizeof(raw_adv_data));
    memcpy(raw_adv_data, adv_header, sizeof(adv_header));

    // Initialize NVS.
    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK( ret );

    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));

    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ret = esp_bt_controller_init(&bt_cfg);
    if (ret) {
        ESP_LOGE(TAG, "%s initialize controller failed: %s", __func__, esp_err_to_name(ret));
        return;
    }

    ret = esp_bt_controller_enable(ESP_BT_MODE_BLE);
    if (ret) {
        ESP_LOGE(TAG, "%s enable controller failed: %s", __func__, esp_err_to_name(ret));
        return;
    }

    ret = esp_bluedroid_init();
    if (ret) {
        ESP_LOGE(TAG, "%s init bluetooth failed: %s", __func__, esp_err_to_name(ret));
        return;
    }

    ret = esp_bluedroid_enable();
    if (ret) {
        ESP_LOGE(TAG, "%s enable bluetooth failed: %s", __func__, esp_err_to_name(ret));
        return;
    }
    // Note: Avoid performing time-consuming operations within callback functions.

    
    ret = esp_ble_gap_register_callback(gap_event_handler);
    if (ret){
        ESP_LOGE(TAG, "gap register error, error code = %x", ret);
        return;
    }
    ret = esp_ble_gap_config_adv_data_raw(raw_adv_data, sizeof(raw_adv_data));
    if (ret){
        ESP_LOGE(TAG, "Initial adv config failed, error code = %x", ret);
        return;
    }

    dht11_init(GPIO_NUM_4);
    dht11_task_start(DHT11_DEFAULT_PERIOD_MS, DHT11_TASK_PRIORITY);
    xTaskCreate(dht11_consumer_task, "dht11_consumer", 4096, NULL, 4, NULL);

    return;
}
