#ifndef _TFT_H
#define _TFT_H

#include "main.h"
#include "FONT.h"
#include <stdint.h>

extern SPI_HandleTypeDef hspi1;
#define TFT_SPI &hspi1

#define LCD_CMD_END 0xFF

#define PORT_LED    GPIOB
#define PIN_LED     GPIO_PIN_3

#define PORT_RESET  GPIOB
#define PORT_CS     GPIOB
#define PORT_A0     GPIOB // DATA OR CMD
#define PIN_RESET   GPIO_PIN_10
#define PIN_CS      GPIO_PIN_0
#define PIN_A0      GPIO_PIN_1

void writeCMDTFT(uint8_t cmd);
void writeDataTFT(uint8_t data);
void sendCMDList(const uint8_t* cmdList);
void setPos(uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2);
void fullDisplay(uint16_t color);
void drawPixel(uint8_t x, uint8_t y, uint16_t color);
void initTFT(void);
void drawChar(uint8_t x, uint8_t y, char ch, FontDef font, uint16_t color, uint16_t bg);
void drawString(uint8_t x, uint8_t y, char *str, FontDef font, uint16_t color, uint16_t bg);

#endif
