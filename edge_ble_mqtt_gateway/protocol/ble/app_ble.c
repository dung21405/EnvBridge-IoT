#include "app_ble.h"

static esp_ble_scan_params_t s_ble_scan_params = {
    .scan_type          = BLE_SCAN_TYPE_PASSIVE,
    .own_addr_type      = BLE_ADDR_TYPE_PUBLIC,
    .scan_filter_policy = BLE_SCAN_FILTER_ALLOW_ALL,
    .scan_interval      = 0x50, // 50ms
    .scan_window        = 0x30, // 30ms
    .scan_duplicate     = BLE_SCAN_DUPLICATE_DISABLE,
};

void ble_stack_init(esp_gap_ble_cb_t gap_callback)
{
    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));

    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bt_controller_init(&bt_cfg));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_BLE));

    ESP_ERROR_CHECK(esp_bluedroid_init());
    ESP_ERROR_CHECK(esp_bluedroid_enable());

    ESP_ERROR_CHECK(esp_ble_gap_register_callback(gap_callback));

    ESP_ERROR_CHECK(esp_ble_gap_set_scan_params(&s_ble_scan_params));
}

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
        uint16_t uuid = ((uint16_t)uuid_list[i + 1] << 8) | uuid_list[i];
        if (uuid == target_uuid) {
            return true;
        }
    }
    return false;
}


bool parse_broadcaster_adv(const uint8_t *bda, int8_t rssi,
                                  const uint8_t *adv_data, uint8_t adv_len,
                                  sensor_msg_t *out_msg)
{
    if (!has_target_service_uuid16(adv_data, adv_len, TARGET_SERVICE_UUID)) {
        return false;
    }

    uint8_t mfg_len = 0;
    const uint8_t *mfg_data = esp_ble_resolve_adv_data_by_type(
        (uint8_t *)adv_data, adv_len, ESP_BLE_AD_MANUFACTURER_SPECIFIC_TYPE, &mfg_len);

    // Tối thiểu 2 byte Company ID + 5 byte dữ liệu DHT11
    if (mfg_data == NULL || mfg_len < 7) {
        return false;
    }

    uint16_t company_id = ((uint16_t)mfg_data[1] << 8) | mfg_data[0];
    if (company_id != TARGET_COMPANY_ID) {
        return false;
    }

    const uint8_t *p = &mfg_data[2];
    memcpy(out_msg->bda, bda, ESP_BD_ADDR_LEN);
    out_msg->rssi     = rssi;
    out_msg->raw_temp = (int16_t)(((uint16_t)p[1] << 8) | p[0]);
    out_msg->raw_humi = ((uint16_t)p[3] << 8) | p[2];
    out_msg->status   = p[4];

    return true;
}