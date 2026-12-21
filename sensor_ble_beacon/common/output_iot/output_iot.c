#include <stdio.h>
#include <esp_log.h>
#include <driver/gpio.h>
    #include "esp_rom_gpio.h"
#include "output_iot.h"

void output_io_create(gpio_num_t gpio_num)
{
    esp_rom_gpio_pad_select_gpio(gpio_num);
    /* Set the GPIO as a push/pull output */
    gpio_set_direction(gpio_num, GPIO_MODE_INPUT_OUTPUT);
}

void output_io_create_od(gpio_num_t gpio_num)
{
    esp_rom_gpio_pad_select_gpio(gpio_num);
    /* Open-drain: chi keo LOW, muc HIGH do dien tro pull-up */
    gpio_set_direction(gpio_num, GPIO_MODE_INPUT_OUTPUT_OD);
    gpio_set_pull_mode(gpio_num, GPIO_PULLUP_ONLY);
    gpio_set_intr_type(gpio_num, GPIO_INTR_DISABLE);
    gpio_set_level(gpio_num, 1);    /* Nha bus */
}

void output_io_set_level(gpio_num_t gpio_num, uint8_t level)
{
    gpio_set_level(gpio_num, level);

}


void output_io_toggle(gpio_num_t gpio_num)
{
    uint8_t old_level = (uint8_t)gpio_get_level(gpio_num);
    gpio_set_level(gpio_num, 1 - old_level);

}


