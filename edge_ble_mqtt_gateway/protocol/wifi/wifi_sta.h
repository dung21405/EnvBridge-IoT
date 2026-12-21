#ifndef WIFI_STA_H
#define WIFI_STA_H

#include <stdbool.h>
#include "esp_err.h"

/* ---------------- WIFI STA CONFIG ---------------- */
#ifndef WIFI_STA_SSID
#define WIFI_STA_SSID                       "96/6 LAU 2"
#endif

#ifndef WIFI_STA_PASS
#define WIFI_STA_PASS                       "09136343652"
#endif

#define WIFI_STA_MAX_RETRY                  5
#define WIFI_STA_RECONNECT_INTERVAL_MS      10000

/**
 * @brief Khởi tạo và kết nối Wi-Fi chế độ Station (dựa trên ESP-IDF station example).
 *        Đã bao gồm esp_netif_init() và esp_event_loop_create_default() cần cho MQTT.
 *        Chờ đến khi nhận được IP (ESP_OK) hoặc hết số lần thử đầu tiên (ESP_FAIL),
 *        sau đó tự động kết nối lại định kỳ ở nền nếu rớt mạng.
 */
esp_err_t wifi_sta_start(void);

/**
 * @brief Kiểm tra Wi-Fi STA đã kết nối và được cấp IP hay chưa.
 */
bool wifi_sta_is_connected(void);

#endif // WIFI_STA_H
