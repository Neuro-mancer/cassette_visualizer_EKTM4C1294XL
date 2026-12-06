#ifndef ST7789_H_
#define ST7789_H_

#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "driverlib/gpio.h"

// Defined in main.c
extern void delayMs(uint32_t ui32SysClock, uint32_t ui32Ms);

// Control and SPI pins
#define TFT_CTRL_BASE GPIO_PORTM_BASE
#define TFT_DC_PIN GPIO_PIN_0
#define TFT_RST_PIN GPIO_PIN_1

#define TFT_SPI_BASE GPIO_PORTA_BASE
#define TFT_SCLK_PIN GPIO_PIN_2
#define TFT_CS_BASE GPIO_PORTA_BASE
#define TFT_CS_PIN GPIO_PIN_3
#define TFT_MOSI_PIN GPIO_PIN_4

// Common RGB565 colors
#define ST7789_BLACK    0x0000u
#define ST7789_WHITE    0xFFFFu
#define ST7789_RED      0xF800u
#define ST7789_GREEN    0x07E0u
#define ST7789_BLUE     0x001Fu
#define ST7789_YELLOW   0xFFE0u
#define ST7789_CYAN     0x07FFu
#define ST7789_MAGENTA  0xF81Fu
#define ST7789_AMBER    0xFD40u

void st7789_init(uint32_t sys_clk_hz, uint32_t spi_clk_hz,
                 uint16_t width, uint16_t height,
                 uint16_t x_offset, uint16_t y_offset);

void st7789_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
void st7789_fill_rect(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t rgb565);
void st7789_fill_screen(uint16_t rgb565);
void st7789_clear_black(void);

#endif