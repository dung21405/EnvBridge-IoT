#ifndef APP_MQTT_H
#define APP_MQTT_H

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

/* ---------------- MQTTS MUTUAL AUTH CONFIG ---------------- */
#ifndef MQTT_BROKER_URI
#define MQTT_BROKER_URI  "mqtts://192.168.77.213:8884"
#endif

#ifndef MQTT_PUB_TOPIC_DATA
#define MQTT_PUB_TOPIC_DATA         "/Nhom4/dht11/data"
#endif

#ifndef MQTT_DEFAULT_SUB_TOPIC
#define MQTT_DEFAULT_SUB_TOPIC      "/Nhom4/dht11/cmd"
#endif

/**
 * @brief Callback nhận dữ liệu khi có bản tin từ topic đã subscribe.
 *        Lưu ý: topic và data không kết thúc bằng '\0', cần dựa theo topic_len và data_len.
 */
typedef void (*mqtt_data_cb_t)(const char *topic, int topic_len,
                               const char *data, int data_len);

/**
 * @brief Khởi tạo và bắt đầu kết nối MQTTS Mutual Auth (cổng 8884).
 *        Gọi sau khi đã khởi chạy wifi_sta_start().
 */
esp_err_t mqtt_app_start(void);

/**
 * @brief Dừng và giải phóng MQTT client.
 */
esp_err_t mqtt_app_stop(void);

/**
 * @brief Kiểm tra MQTT client hiện đã kết nối tới Broker hay chưa.
 */
bool mqtt_app_is_connected(void);

/**
 * @brief Publish dữ liệu lên một topic.
 * @param topic Tên topic (chuỗi kết thúc bằng '\0').
 * @param data  Con trỏ dữ liệu cần gửi.
 * @param len   Độ dài dữ liệu (truyền 0 nếu data là chuỗi ký tự kết thúc bằng '\0').
 * @param qos   Mức QoS (0, 1 hoặc 2).
 * @param retain Cờ retain (0 hoặc 1).
 * @return msg_id (>= 0) nếu thành công, -1 nếu chưa kết nối hoặc lỗi.
 */
int mqtt_app_publish(const char *topic, const char *data, int len, int qos, int retain);

/**
 * @brief Đăng ký nhận dữ liệu từ một topic.
 * @return msg_id (>= 0) nếu thành công, -1 nếu chưa kết nối hoặc lỗi.
 */
int mqtt_app_subscribe(const char *topic, int qos);

/**
 * @brief Hủy đăng ký một topic.
 * @return msg_id (>= 0) nếu thành công, -1 nếu chưa kết nối hoặc lỗi.
 */
int mqtt_app_unsubscribe(const char *topic);

/**
 * @brief Đăng ký hàm callback xử lý khi nhận được bản tin MQTT_EVENT_DATA.
 */
void mqtt_app_set_data_callback(mqtt_data_cb_t cb);

#endif // APP_MQTT_H
