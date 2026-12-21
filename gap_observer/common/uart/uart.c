#include "uart.h"

static const char *TAG = "MIN_UART";

void min_uart_init(void)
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

    ESP_LOGI(TAG, "UART1 MIN TX ready: TX=GPIO%d @%d baud", MIN_UART_TX_PIN, MIN_UART_BAUD);
}