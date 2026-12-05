#pragma once

#include <Arduino.h>

#if defined(BOARD_JC3248W535)
// Guition JC3248W535 / JC3248W535C / JC3248W535EN pin mapping.
constexpr uint8_t NEXTION_IIC_SCL_PIN = 8;
constexpr uint8_t NEXTION_IIC_SDA_PIN = 4;

constexpr uint16_t LCD_H_RES = 320;
constexpr uint16_t LCD_V_RES = 480;

constexpr uint8_t LCD_QSPI_CS_PIN = 45;
constexpr uint8_t LCD_QSPI_CLK_PIN = 47;
constexpr uint8_t LCD_QSPI_D0_PIN = 21;
constexpr uint8_t LCD_QSPI_D1_PIN = 48;
constexpr uint8_t LCD_QSPI_D2_PIN = 40;
constexpr uint8_t LCD_QSPI_D3_PIN = 39;
constexpr uint8_t LCD_BL_PIN = 1;
constexpr uint8_t AXS15231B_TOUCH_ADDR = 0x3B;
#else
// Official ONX3248G035 Arduino example pin mapping.
constexpr uint8_t NEXTION_IIC_SCL_PIN = 7;
constexpr uint8_t NEXTION_IIC_SDA_PIN = 8;

constexpr uint16_t LCD_H_RES = 320;
constexpr uint16_t LCD_V_RES = 480;

constexpr int8_t LCD_SCLK_PIN = 5;
constexpr int8_t LCD_MOSI_PIN = 1;
constexpr int8_t LCD_MISO_PIN = -1;
constexpr uint8_t LCD_DC_PIN = 3;
constexpr uint8_t LCD_CS_PIN = 2;
constexpr uint8_t LCD_BL_PIN = 6;

constexpr uint8_t CST826_ADDR = 0x15;
constexpr uint8_t PCF8574_ADDR = 0x38;
constexpr uint8_t PCF8574_PIN_LCD_RST = 6;
#endif
