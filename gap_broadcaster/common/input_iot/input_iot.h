#ifndef _INPUT_IOT_H_
#define _INPUT_IOT_H_

#include <stdio.h>
#include <esp_log.h>
#include <driver/gpio.h>
#include "esp_rom_gpio.h"
#include "esp_attr.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#define BUTTON0     GPIO_NUM_0

typedef enum{
    LO_TO_HI = 1,
    HI_TO_LO = 2,
    ANY_EDLE = 3
} interrupt_type_edle_t;

typedef void (*input_callback_t) (int, uint64_t);

typedef void (*timeoutButton_t) (int);

void input_io_create(gpio_num_t gpio_num, interrupt_type_edle_t type);

int input_io_get_level(gpio_num_t gpio_num);

void input_set_callback(void * cb);

void input_set_timeout_callback(void * cb);


#endif