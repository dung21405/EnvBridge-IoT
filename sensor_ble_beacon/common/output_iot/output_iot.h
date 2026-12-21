#ifndef _OUTPUT_IOT_H_
#define _OUTPUT_IOT_H_

#include <stdint.h>
#include "esp_attr.h"
#include "driver/gpio.h"

void output_io_create(gpio_num_t gpio_num);

/**
 * @brief Tao chan open-drain (input + output) co pull-up noi.
 *        Dung cho bus 1 day (DHT11, 1-Wire...): set 0 = keo LOW, set 1 = nha bus.
 *        Van doc duoc muc chan bang input_io_get_level().
 */
void output_io_create_od(gpio_num_t gpio_num);

void output_io_set_level(gpio_num_t gpio_num, uint8_t level);

void output_io_toggle(gpio_num_t gpio_num);

#endif
