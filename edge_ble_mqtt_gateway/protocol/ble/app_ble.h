#ifndef APP_BLE_H
#define APP_BLE_H


#include <stdint.h>
#include <string.h>
#include "esp_system.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_bt_main.h"
#include <stdbool.h>


/* ---------------- BLE ---------------- */
#define TARGET_SERVICE_UUID         0x181A
#define TARGET_COMPANY_ID           0xFFFF

typedef struct {
    uint8_t  bda[ESP_BD_ADDR_LEN];
    int8_t   rssi;
    int16_t  raw_temp;
    uint16_t raw_humi;
    uint8_t  status;
} sensor_msg_t;


void ble_stack_init(esp_gap_ble_cb_t gap_callback);

bool parse_broadcaster_adv(const uint8_t *bda, int8_t rssi,
                                const uint8_t *adv_data, uint8_t adv_len,
                                sensor_msg_t *out_msg);
#endif // APP_BLE_H