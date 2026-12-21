#include "TFT.h"

static const uint8_t u8InitCmdList[] = {
//  Command     Length      Data
    0xB1,       0x03,       0x01, 0x2C, 0x2D,                       // Frame Rate Control (Normal mode)
    0xB2,       0x03,       0x01, 0x2C, 0x2D,                       // Frame Rate Control (Idle mode)
    0xB3,       0x06,       0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D,     // Frame Rate Control (Partial mode)
    0xB4,       0x01,       0x07,                                   // Display Inversion Control
    0xC0,       0x03,       0xA2, 0x02, 0x84,                       // Power Control 1
    0xC1,       0x01,       0xC5,                                   // Power Control 2
    0xC2,       0x02,       0x0A, 0x00,                             // Power Control 3
    0xC3,       0x02,       0x8A, 0x2A,                             // Power Control 4
    0xC4,       0x02,       0x8A, 0xEE,                             // Power Control 5
    0xC5,       0x01,       0x0E,                                   // VCOM Control 1
    0xE0,       0x10,       0x02, 0x1C, 0x07, 0x12, 0x37, 0x32, 0x29, 0x2D, 0x29, 0x25, 0x2B, 0x39, 0x00, 0x01, 0x03, 0x10,
    0xE1,       0x10,       0x03, 0x1D, 0x07, 0x06, 0x2E, 0x2C, 0x29, 0x2D, 0x2E, 0x2E, 0x37, 0x3F, 0x00, 0x00, 0x02, 0x10,
    LCD_CMD_END, LCD_CMD_END
};

void writeCMDTFT(uint8_t cmd) {
    HAL_GPIO_WritePin(PORT_CS, PIN_CS, GPIO_PIN_RESET); // CS = 0
    HAL_GPIO_WritePin(PORT_A0, PIN_A0, GPIO_PIN_RESET); // A0 = 0 -> CMD
    HAL_SPI_Transmit(TFT_SPI, &cmd, 1, HAL_MAX_DELAY);
    HAL_GPIO_WritePin(PORT_CS, PIN_CS, GPIO_PIN_SET);   // CS = 1
}

void writeDataTFT(uint8_t data) {
    HAL_GPIO_WritePin(PORT_CS, PIN_CS, GPIO_PIN_RESET); // CS = 0
    HAL_GPIO_WritePin(PORT_A0, PIN_A0, GPIO_PIN_SET);   // A0 = 1 -> DATA
    HAL_SPI_Transmit(TFT_SPI, &data, 1, HAL_MAX_DELAY);
    HAL_GPIO_WritePin(PORT_CS, PIN_CS, GPIO_PIN_SET);   // CS = 1
}

void sendCMDList(const uint8_t* cmdList) {
    uint8_t index = 0;
    uint8_t cmd = 0;
    uint8_t num = 0;

    while (1) {
        cmd = *cmdList++;
        num = *cmdList++;
        if (cmd == LCD_CMD_END) {
            break;
        } else {
            writeCMDTFT(cmd);
            for (index = 0; index < num; index++) {
                writeDataTFT(*cmdList++);
            }
        }
    }
}

void setPos(uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2) {
    uint8_t data[4];

    writeCMDTFT(0x2A);
    data[0] = 0x00; data[1] = x1;
    data[2] = 0x00; data[3] = x2;
    HAL_GPIO_WritePin(PORT_CS, PIN_CS, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PORT_A0, PIN_A0, GPIO_PIN_SET);
    HAL_SPI_Transmit(TFT_SPI, data, 4, HAL_MAX_DELAY);
    HAL_GPIO_WritePin(PORT_CS, PIN_CS, GPIO_PIN_SET);

    writeCMDTFT(0x2B);
    data[0] = 0x00; data[1] = y1;
    data[2] = 0x00; data[3] = y2;
    HAL_GPIO_WritePin(PORT_CS, PIN_CS, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PORT_A0, PIN_A0, GPIO_PIN_SET);
    HAL_SPI_Transmit(TFT_SPI, data, 4, HAL_MAX_DELAY);
    HAL_GPIO_WritePin(PORT_CS, PIN_CS, GPIO_PIN_SET);
}

// RGB 16bit 565
void fullDisplay(uint16_t color) {
    uint8_t data[2] = { (uint8_t)(color & 0xFF), (uint8_t)(color >> 8) };

    setPos(0, 0, 127, 159);
    writeCMDTFT(0x2C);

    HAL_GPIO_WritePin(PORT_CS, PIN_CS, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PORT_A0, PIN_A0, GPIO_PIN_SET);
    for (uint32_t i = 0; i < 128 * 160; i++) {
        HAL_SPI_Transmit(TFT_SPI, data, 2, HAL_MAX_DELAY);
    }
    HAL_GPIO_WritePin(PORT_CS, PIN_CS, GPIO_PIN_SET);
}

void drawPixel(uint8_t x, uint8_t y, uint16_t color) {
    if (x >= 128 || y >= 160) {
        return;
    }
    uint8_t data[2] = { (uint8_t)(color & 0xFF), (uint8_t)(color >> 8) };

    setPos(x, y, x, y);
    writeCMDTFT(0x2C);

    HAL_GPIO_WritePin(PORT_CS, PIN_CS, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PORT_A0, PIN_A0, GPIO_PIN_SET);
    HAL_SPI_Transmit(TFT_SPI, data, 2, HAL_MAX_DELAY);
    HAL_GPIO_WritePin(PORT_CS, PIN_CS, GPIO_PIN_SET);
}

void initTFT(void) {
    // HW RESET
    HAL_GPIO_WritePin(PORT_RESET, PIN_RESET, GPIO_PIN_RESET);
    HAL_Delay(20);
    HAL_GPIO_WritePin(PORT_RESET, PIN_RESET, GPIO_PIN_SET);
    HAL_Delay(150);

    // SW RESET
    writeCMDTFT(0x01);
    HAL_Delay(150);

    // Sleep out
    writeCMDTFT(0x11);
    HAL_Delay(255);

    sendCMDList(u8InitCmdList);

    writeCMDTFT(0x36); // Memory Data Access Control
    writeDataTFT(0x08);

    writeCMDTFT(0x3A); // Interface Pixel Format
    writeDataTFT(0x05);

    writeCMDTFT(0x20); // Display inversion off

    setPos(0, 0, 127, 159);

    // EN DISPLAY
    writeCMDTFT(0x29);
    HAL_Delay(100);
}

void drawChar(uint8_t x, uint8_t y, char ch, FontDef font, uint16_t color, uint16_t bg) {
    uint8_t i, j;
    uint16_t pixelData;
    for (i = 0; i < font.height; i++) {
        pixelData = font.data[(ch - 32) * font.height + i];
        for (j = 0; j < font.width; j++) {
            if ((pixelData << j) & 0x8000) {
                drawPixel(x + j, y + i, color);
            } else {
                drawPixel(x + j, y + i, bg);
            }
        }
    }
}

void drawString(uint8_t x, uint8_t y, char *str, FontDef font, uint16_t color, uint16_t bg) {
    while (*str) {
        drawChar(x, y, *str, font, color, bg);
        x += font.width;
        str++;
    }
}
