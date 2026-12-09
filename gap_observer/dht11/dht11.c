#include "dht11.h"

#include <string.h>
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include "esp_log.h"

#include "input_iot.h"     /* input_io_get_level()  */
#include "output_iot.h"    /* output_io_create_od(), output_io_set_level() */

static const char *TAG = "DHT11";

/* ---------- Trang thai sensor ---------- */
static gpio_num_t        s_gpio = GPIO_NUM_NC;
static int64_t           s_last_read_us = 0;
static dht11_data_t      s_last_data = { .status = DHT11_NOT_INIT };
static portMUX_TYPE      s_timing_mux = portMUX_INITIALIZER_UNLOCKED;
static SemaphoreHandle_t s_mutex = NULL;      /* Bao ve viec truy cap bus */

/* ---------- FreeRTOS objects ---------- */
static TaskHandle_t      s_task = NULL;
static volatile bool     s_running = false;
static volatile uint32_t s_period_ms = DHT11_DEFAULT_PERIOD_MS;
static QueueHandle_t     s_mailbox = NULL;    /* len 1, peek  -> nhieu task doc */
static QueueHandle_t     s_new_data_q = NULL; /* len 1, receive -> 1 task cho data moi */

static portMUX_TYPE      s_cb_mux = portMUX_INITIALIZER_UNLOCKED;
static dht11_callback_t  s_cb = NULL;
static void             *s_cb_arg = NULL;

/* =================================================================== */
/*                         Low-level driver                            */
/* =================================================================== */

/* Cho chan data roi khoi muc 'level'. Tra ve so us o muc do, -1 neu timeout */
static int wait_while_level(int level, int timeout_us)
{
    int us = 0;
    while (input_io_get_level(s_gpio) == level) {
        if (us++ > timeout_us) {
            return -1;
        }
        esp_rom_delay_us(1);
    }
    return us;
}

/*
 * Giao thuc DHT11:
 *  MCU : keo LOW >= 18ms, sau do nha (HIGH) 20-40us
 *  DHT : LOW 80us, HIGH 80us
 *  40 bit: moi bit = LOW 50us + HIGH (26-28us -> 0, ~70us -> 1)
 *  Du lieu: RH_int, RH_dec, T_int, T_dec, checksum
 */
static dht11_status_t dht11_read_raw(uint8_t data[5])
{
    memset(data, 0, 5);

    /* Start signal - dung vTaskDelay de nhuong CPU cho task khac */
    output_io_set_level(s_gpio, 0);
    vTaskDelay(pdMS_TO_TICKS(20));

    dht11_status_t ret = DHT11_OK;

    /* Doan timing ~4ms, khoa ngat tren core hien tai de khong sai bit */
    portENTER_CRITICAL(&s_timing_mux);

    output_io_set_level(s_gpio, 1);
    esp_rom_delay_us(30);

    if (wait_while_level(1, 60) < 0)  { ret = DHT11_TIMEOUT_ERROR; goto exit; }
    if (wait_while_level(0, 100) < 0) { ret = DHT11_TIMEOUT_ERROR; goto exit; }
    if (wait_while_level(1, 100) < 0) { ret = DHT11_TIMEOUT_ERROR; goto exit; }

    for (int i = 0; i < 40; i++) {
        if (wait_while_level(0, 70) < 0) { ret = DHT11_TIMEOUT_ERROR; goto exit; }
        int high_us = wait_while_level(1, 100);
        if (high_us < 0) { ret = DHT11_TIMEOUT_ERROR; goto exit; }

        data[i / 8] <<= 1;
        if (high_us > 40) {
            data[i / 8] |= 1;
        }
    }

exit:
    portEXIT_CRITICAL(&s_timing_mux);
    output_io_set_level(s_gpio, 1);

    if (ret != DHT11_OK) {
        return ret;
    }
    if ((uint8_t)(data[0] + data[1] + data[2] + data[3]) != data[4]) {
        return DHT11_CRC_ERROR;
    }
    return DHT11_OK;
}


esp_err_t dht11_init(gpio_num_t gpio_num)
{
    if (!GPIO_IS_VALID_OUTPUT_GPIO(gpio_num)) {
        ESP_LOGE(TAG, "GPIO %d khong hop le", gpio_num);
        return ESP_ERR_INVALID_ARG;
    }
    //create gpio mode open-drain 
    output_io_create_od(gpio_num);

    // Create Mutex and Queue
    if (s_mutex == NULL)      
        s_mutex = xSemaphoreCreateMutex();
    if (s_mailbox == NULL)
        s_mailbox = xQueueCreate(1, sizeof(dht11_data_t));
    if (s_new_data_q == NULL) 
        s_new_data_q = xQueueCreate(1, sizeof(dht11_data_t));
    if (!s_mutex || !s_mailbox || !s_new_data_q) {
        ESP_LOGE(TAG, "Khong du bo nho tao FreeRTOS objects");
        return ESP_ERR_NO_MEM;
    }

    s_gpio = gpio_num;
    s_last_read_us = 0;
    s_last_data.status = DHT11_TIMEOUT_ERROR;

    ESP_LOGI(TAG, "Init DHT11 tai GPIO %d", gpio_num);
    return ESP_OK;
}

dht11_data_t dht11_read(void)
{
    if (s_gpio == GPIO_NUM_NC || s_mutex == NULL) {
        dht11_data_t d = { .status = DHT11_NOT_INIT };
        return d;
    }

    xSemaphoreTake(s_mutex, portMAX_DELAY);

    int64_t now = esp_timer_get_time();
    if (s_last_read_us != 0 &&
        (now - s_last_read_us) < (int64_t)DHT11_MIN_INTERVAL_MS * 1000) {
        dht11_data_t d = s_last_data;      /* Doc qua nhanh -> tra ket qua cu */
        xSemaphoreGive(s_mutex);
        return d;
    }
    s_last_read_us = now;

    uint8_t raw[5];
    dht11_status_t st = dht11_read_raw(raw);

    s_last_data.status       = st;
    s_last_data.timestamp_ms = (uint32_t)(now / 1000);
    if (st == DHT11_OK) {
        s_last_data.humidity    = raw[0] + raw[1] * 0.1f;
        s_last_data.temperature = (raw[2] & 0x7F) + raw[3] * 0.1f;
        if (raw[2] & 0x80) {
            s_last_data.temperature = -s_last_data.temperature;
        }
    } else {
        /* Giu gia tri cu, chi cap nhat status */
        ESP_LOGW(TAG, "Doc loi: %s", dht11_status_to_str(st));
    }

    dht11_data_t d = s_last_data;
    xSemaphoreGive(s_mutex);
    return d;
}

/* =================================================================== */
/*                           FreeRTOS task                             */
/* =================================================================== */

static void dht11_task(void *arg)
{
    /* Sensor can ~1s on dinh sau khi cap nguon */
    vTaskDelay(pdMS_TO_TICKS(DHT11_MIN_INTERVAL_MS));

    while (s_running) {
        dht11_data_t data = dht11_read();

        if (data.status == DHT11_OK) {
            ESP_LOGD(TAG, "T=%.1fC H=%.1f%%", data.temperature, data.humidity);
            xQueueOverwrite(s_mailbox, &data);     /* luon giu ban moi nhat */
            xQueueOverwrite(s_new_data_q, &data);  /* bao co data moi */

            dht11_callback_t cb;
            void *cb_arg;
            portENTER_CRITICAL(&s_cb_mux);
            cb = s_cb;
            cb_arg = s_cb_arg;
            portEXIT_CRITICAL(&s_cb_mux);
            if (cb) {
                cb(&data, cb_arg);
            }
        }

        /* Delay nhung co the bi danh thuc som boi dht11_task_stop() */
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(s_period_ms));
    }

    ESP_LOGI(TAG, "Task stopped");
    s_task = NULL;
    vTaskDelete(NULL);
}

esp_err_t dht11_task_start(uint32_t period_ms, UBaseType_t priority)
{
    if (s_gpio == GPIO_NUM_NC) {
        ESP_LOGE(TAG, "Goi dht11_init() truoc");
        return ESP_ERR_INVALID_STATE;
    }
    if (s_task != NULL) {
        return ESP_ERR_INVALID_STATE;          /* Da chay roi */
    }

    dht11_set_period(period_ms);
    s_running = true;

    BaseType_t ok = xTaskCreate(dht11_task, "dht11_task", DHT11_TASK_STACK_SIZE,
                                NULL, priority, &s_task);
    if (ok != pdPASS) {
        s_running = false;
        s_task = NULL;
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "Task started, period %lu ms", (unsigned long)s_period_ms);
    return ESP_OK;
}

void dht11_task_stop(void)
{
    if (s_task == NULL) {
        return;
    }
    s_running = false;
    xTaskNotifyGive(s_task);
    while (s_task != NULL) {                   /* Cho task tu ket thuc an toan */
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void dht11_set_period(uint32_t period_ms)
{
    if (period_ms < DHT11_MIN_INTERVAL_MS) {
        period_ms = DHT11_MIN_INTERVAL_MS;
    }
    s_period_ms = period_ms;
}

bool dht11_get_latest(dht11_data_t *out, TickType_t timeout)
{
    if (out == NULL || s_mailbox == NULL) {
        return false;
    }
    return xQueuePeek(s_mailbox, out, timeout) == pdTRUE;
}

bool dht11_wait_new_data(dht11_data_t *out, TickType_t timeout)
{
    if (out == NULL || s_new_data_q == NULL) {
        return false;
    }
    return xQueueReceive(s_new_data_q, out, timeout) == pdTRUE;
}

void dht11_register_callback(dht11_callback_t cb, void *arg)
{
    portENTER_CRITICAL(&s_cb_mux);
    s_cb = cb;
    s_cb_arg = arg;
    portEXIT_CRITICAL(&s_cb_mux);
}

/* =================================================================== */
/*                              Utilities                              */
/* =================================================================== */

size_t dht11_pack(const dht11_data_t *data, uint8_t *buf, size_t buf_len)
{
    if (data == NULL || buf == NULL || buf_len < DHT11_PACKED_SIZE) {
        return 0;
    }
    int16_t  t = (int16_t)(data->temperature * 10.0f);
    uint16_t h = (uint16_t)(data->humidity * 10.0f);

    buf[0] = (uint8_t)(t & 0xFF);
    buf[1] = (uint8_t)((t >> 8) & 0xFF);
    buf[2] = (uint8_t)(h & 0xFF);
    buf[3] = (uint8_t)((h >> 8) & 0xFF);
    buf[4] = (uint8_t)(int8_t)data->status;
    return DHT11_PACKED_SIZE;
}

const char *dht11_status_to_str(dht11_status_t status)
{
    switch (status) {
    case DHT11_OK:            return "OK";
    case DHT11_TIMEOUT_ERROR: return "TIMEOUT";
    case DHT11_CRC_ERROR:     return "CRC_ERROR";
    case DHT11_NOT_INIT:      return "NOT_INIT";
    default:                  return "UNKNOWN";
    }
}
