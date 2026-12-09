#ifndef _DHT_11_H_
#define _DHT_11_H_

#include <stdint.h>
#include <stdbool.h>
#include "driver/gpio.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#ifdef __cplusplus
extern "C" {
#endif

/* DHT11 khong cho phep doc lien tuc, toi thieu ~1s giua 2 lan doc */
#define DHT11_MIN_INTERVAL_MS       1000

/* Cau hinh mac dinh cho task */
#define DHT11_TASK_STACK_SIZE       4096
#define DHT11_TASK_PRIORITY         5
#define DHT11_DEFAULT_PERIOD_MS     2000

/* Kich thuoc payload dong goi de gui BLE (xem dht11_pack()) */
#define DHT11_PACKED_SIZE           5

typedef enum {
    DHT11_OK            =  0,   /* Doc thanh cong */
    DHT11_TIMEOUT_ERROR = -1,   /* Sensor khong phan hoi / sai timing */
    DHT11_CRC_ERROR     = -2,   /* Sai checksum */
    DHT11_NOT_INIT      = -3,   /* Chua goi dht11_init() */
} dht11_status_t;

typedef struct {
    dht11_status_t status;
    float    temperature;       /* Do C */
    float    humidity;          /* % RH */
    uint32_t timestamp_ms;      /* Thoi diem doc (ms ke tu khi boot) */
} dht11_data_t;

/* Callback duoc goi trong context cua task DHT11 moi khi co du lieu moi.
 * Khong block lau trong callback (chi copy data / gui queue / set event). */
typedef void (*dht11_callback_t)(const dht11_data_t *data, void *arg);

/* ======================= API co ban (dong bo) ======================= */

/**
 * @brief Khoi tao DHT11 tren chan GPIO (open-drain, pull-up noi).
 *        Nen dung them dien tro keo len 4.7k-10k ben ngoai.
 */
esp_err_t dht11_init(gpio_num_t gpio_num);

/**
 * @brief Doc truc tiep tu sensor (thread-safe, co mutex).
 *        Neu goi lien tuc < DHT11_MIN_INTERVAL_MS thi tra ve gia tri lan doc truoc.
 *        Khi da chay dht11_task_start() thi nen dung dht11_get_latest() thay the.
 */
dht11_data_t dht11_read(void);

/* ======================= API FreeRTOS task ======================= */

/**
 * @brief Tao task doc DHT11 dinh ky. Phai goi dht11_init() truoc.
 * @param period_ms  Chu ky doc (>= DHT11_MIN_INTERVAL_MS)
 * @param priority   Uu tien task (vd: DHT11_TASK_PRIORITY)
 */
esp_err_t dht11_task_start(uint32_t period_ms, UBaseType_t priority);

/**
 * @brief Dung va xoa task doc DHT11.
 */
void dht11_task_stop(void);

/**
 * @brief Doi chu ky doc khi task dang chay.
 */
void dht11_set_period(uint32_t period_ms);

/**
 * @brief Lay du lieu moi nhat (khong xoa khoi mailbox) - dung cho nhieu task doc.
 *        Vi du: task BLE lay data de cap nhat goi advertising.
 * @param timeout  So tick cho neu chua co du lieu nao (0 = khong cho)
 * @return true neu co du lieu
 */
bool dht11_get_latest(dht11_data_t *out, TickType_t timeout);

/**
 * @brief Cho den khi co du lieu MOI (block). Moi task goi ham nay se nhan
 *        du lieu theo kieu queue (chi 1 consumer nen dung ham nay).
 * @return true neu nhan duoc, false neu timeout
 */
bool dht11_wait_new_data(dht11_data_t *out, TickType_t timeout);

/**
 * @brief Dang ky callback khi co du lieu moi (NULL de huy).
 */
void dht11_register_callback(dht11_callback_t cb, void *arg);

/* ======================= Tien ich ======================= */

/**
 * @brief Dong goi du lieu thanh mang byte gon de dua vao BLE advertising
 *        (Manufacturer Specific Data / Service Data).
 *        Format (little-endian, DHT11_PACKED_SIZE byte):
 *          [0..1] int16  temperature * 10  (vd 25.3C -> 253)
 *          [2..3] uint16 humidity * 10     (vd 60.0% -> 600)
 *          [4]    int8   status
 * @return So byte da ghi (DHT11_PACKED_SIZE) hoac 0 neu buf qua nho
 */
size_t dht11_pack(const dht11_data_t *data, uint8_t *buf, size_t buf_len);

/**
 * @brief Chuyen ma loi sang chuoi de in log.
 */
const char *dht11_status_to_str(dht11_status_t status);

#ifdef __cplusplus
}
#endif

#endif
