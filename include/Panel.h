#pragma once
#define USER_SETUP_LOADED
#ifdef CYD_ILI
#define ILI9341_DRIVER
#define PANEL_NAME "ILI9341"
#else
#define ST7789_DRIVER
#define TFT_WIDTH 240
#define TFT_HEIGHT 320
#define PANEL_NAME "ST7789"
#endif
#define PANEL_ROTATION 1
#define TFT_RGB_ORDER TFT_BGR
#define TFT_INVERSION_OFF
#define TFT_SCLK 14
#define TFT_MOSI 13
#define TFT_MISO 12
#define TFT_CS 15
#define TFT_DC 2
#define TFT_RST -1
#define TFT_BL 21
#define TFT_BACKLIGHT_ON HIGH
#define USE_HSPI_PORT
#define SPI_FREQUENCY 27000000
#define DISABLE_ALL_LIBRARY_WARNINGS

#ifdef CYD_CREW
#define LOAD_GLCD
#define CREW_SETUP_BUTTON 0
#endif
