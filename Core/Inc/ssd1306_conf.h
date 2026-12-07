/**
 * @file    ssd1306_conf.h
 * @brief   Configuration of the stm32-ssd1306 library (afiskon) for the
 *          OLED on the traffic light shield: STM32L4, 4-wire SPI on SPI2.
 * @author  Bryan, Josef
 * @date    2026-12-07
 */

#ifndef __SSD1306_CONF_H__
#define __SSD1306_CONF_H__

#include "main.h"   /* pin labels from CubeMX */

/* Microcontroller family */
#define STM32L4

/* Bus: 4-wire SPI (BS0-BS2 tied to GND on the shield) */
#define SSD1306_USE_SPI

/* SPI configuration */
#define SSD1306_SPI_PORT        hspi2
#define SSD1306_CS_Port         Disp_CS_GPIO_Port
#define SSD1306_CS_Pin          Disp_CS_Pin
#define SSD1306_DC_Port         Disp_Data_Instr_GPIO_Port
#define SSD1306_DC_Pin          Disp_Data_Instr_Pin
#define SSD1306_Reset_Port      Disp_Reset_GPIO_Port
#define SSD1306_Reset_Pin       Disp_Reset_Pin

/* Uncomment if the picture is mirrored or upside down on the board */
/* #define SSD1306_MIRROR_VERT */
/* #define SSD1306_MIRROR_HORIZ */

/* Only the small font is used */
#define SSD1306_INCLUDE_FONT_6x8

#endif /* __SSD1306_CONF_H__ */
