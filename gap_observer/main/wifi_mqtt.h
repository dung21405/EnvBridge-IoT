#pragma once

#include <stdint.h>

/**
 * Noi Wi-Fi (station) vao mang do broker phat ra, roi ket noi MQTT broker.
 * Tu dong noi lai khi mat ket noi. Goi 1 lan sau khi da khoi tao NVS.
 */
void wifi_mqtt_start(void);

/**
 * Gui 1 mau cam bien len broker (JSON). Khong block, bo qua neu chua ket noi
 * hoac chua den thoi gian gui tiep theo (CONFIG_OBS_PUBLISH_MIN_MS).
 *
 * @param bda       dia chi BLE cua broadcaster (6 byte)
 * @param raw_temp  nhiet do x10 (do C)
 * @param raw_humi  do am x10 (%RH)
 */
void mqtt_publish_sensor(const uint8_t bda[6], int8_t rssi,
                         int16_t raw_temp, uint16_t raw_humi,
                         uint8_t status, uint8_t seq);
