/**
 * @file TFT_eSPI.h
 * @brief Minimal TFT_eSPI-compatible interface for ST7735R
 *
 * This is a lightweight implementation providing the TFT_eSPI API subset
 * needed for the QuNav project. It uses ESP-IDF's SPI driver directly.
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdarg.h>
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// COLOR DEFINITIONS (RGB565)
// ============================================================================

#define TFT_BLACK       0x0000
#define TFT_NAVY        0x000F
#define TFT_DARKGREEN   0x03E0
#define TFT_DARKCYAN    0x03EF
#define TFT_MAROON      0x7800
#define TFT_PURPLE      0x780F
#define TFT_OLIVE       0x7BE0
#define TFT_LIGHTGREY   0xC618
#define TFT_DARKGREY    0x7BEF
#define TFT_BLUE        0x001F
#define TFT_GREEN       0x07E0
#define TFT_CYAN        0x07FF
#define TFT_RED         0xF800
#define TFT_MAGENTA     0xF81F
#define TFT_YELLOW      0xFFE0
#define TFT_WHITE       0xFFFF
#define TFT_ORANGE      0xFD20
#define TFT_GREENYELLOW 0xAFE5
#define TFT_PINK        0xF81F

// ============================================================================
// ST7735R COMMANDS
// ============================================================================

#define ST7735_NOP     0x00
#define ST7735_SWRESET 0x01
#define ST7735_RDDID   0x04
#define ST7735_RDDST   0x09

#define ST7735_SLPIN   0x10
#define ST7735_SLPOUT  0x11
#define ST7735_PTLON   0x12
#define ST7735_NORON   0x13

#define ST7735_INVOFF  0x20
#define ST7735_INVON   0x21
#define ST7735_DISPOFF 0x28
#define ST7735_DISPON  0x29
#define ST7735_CASET   0x2A
#define ST7735_RASET   0x2B
#define ST7735_RAMWR   0x2C
#define ST7735_RAMRD   0x2E

#define ST7735_PTLAR   0x30
#define ST7735_TEOFF   0x34
#define ST7735_TEON    0x35
#define ST7735_MADCTL  0x36
#define ST7735_COLMOD  0x3A

#define ST7735_FRMCTR1 0xB1
#define ST7735_FRMCTR2 0xB2
#define ST7735_FRMCTR3 0xB3
#define ST7735_INVCTR  0xB4
#define ST7735_DISSET5 0xB6

#define ST7735_PWCTR1  0xC0
#define ST7735_PWCTR2  0xC1
#define ST7735_PWCTR3  0xC2
#define ST7735_PWCTR4  0xC3
#define ST7735_PWCTR5  0xC4
#define ST7735_VMCTR1  0xC5

#define ST7735_RDID1   0xDA
#define ST7735_RDID2   0xDB
#define ST7735_RDID3   0xDC
#define ST7735_RDID4   0xDD

#define ST7735_GMCTRP1 0xE0
#define ST7735_GMCTRN1 0xE1

// MADCTL bits
#define ST7735_MADCTL_MY  0x80
#define ST7735_MADCTL_MX  0x40
#define ST7735_MADCTL_MV  0x20
#define ST7735_MADCTL_ML  0x10
#define ST7735_MADCTL_RGB 0x00
#define ST7735_MADCTL_BGR 0x08
#define ST7735_MADCTL_MH  0x04

// ============================================================================
// TFT_eSPI CLASS
// ============================================================================

typedef struct TFT_eSPI TFT_eSPI;

// Forward declarations for function pointers
typedef esp_err_t (*tft_init_fn)(TFT_eSPI *);
typedef void (*tft_setRotation_fn)(TFT_eSPI *, uint8_t);
typedef void (*tft_fillScreen_fn)(TFT_eSPI *, uint16_t);
typedef void (*tft_drawPixel_fn)(TFT_eSPI *, int16_t, int16_t, uint16_t);
typedef void (*tft_drawFastHLine_fn)(TFT_eSPI *, int16_t, int16_t, int16_t, uint16_t);
typedef void (*tft_drawFastVLine_fn)(TFT_eSPI *, int16_t, int16_t, int16_t, uint16_t);
typedef void (*tft_fillRect_fn)(TFT_eSPI *, int16_t, int16_t, int16_t, int16_t, uint16_t);
typedef void (*tft_drawRect_fn)(TFT_eSPI *, int16_t, int16_t, int16_t, int16_t, uint16_t);
typedef void (*tft_drawCircle_fn)(TFT_eSPI *, int16_t, int16_t, int16_t, uint16_t);
typedef void (*tft_fillCircle_fn)(TFT_eSPI *, int16_t, int16_t, int16_t, uint16_t);
typedef void (*tft_drawTriangle_fn)(TFT_eSPI *, int16_t, int16_t, int16_t, int16_t, int16_t, int16_t, uint16_t);
typedef void (*tft_fillTriangle_fn)(TFT_eSPI *, int16_t, int16_t, int16_t, int16_t, int16_t, int16_t, uint16_t);
typedef void (*tft_setTextColor_fn)(TFT_eSPI *, uint16_t, uint16_t);
typedef void (*tft_setTextSize_fn)(TFT_eSPI *, uint8_t);
typedef void (*tft_setCursor_fn)(TFT_eSPI *, int16_t, int16_t);
typedef size_t (*tft_write_fn)(TFT_eSPI *, uint8_t);
typedef size_t (*tft_print_fn)(TFT_eSPI *, const char *);
typedef void (*tft_getTextBounds_fn)(TFT_eSPI *, const char *, int16_t, int16_t, int16_t *, int16_t *, uint16_t *, uint16_t *);
typedef int16_t (*tft_width_fn)(TFT_eSPI *);
typedef int16_t (*tft_height_fn)(TFT_eSPI *);
typedef void (*tft_pushImage_fn)(TFT_eSPI *, int16_t, int16_t, int16_t, int16_t, const uint16_t *);
typedef void (*tft_writecommand_fn)(TFT_eSPI *, uint8_t);
typedef void (*tft_writedata_fn)(TFT_eSPI *, uint8_t);

struct TFT_eSPI {
    // SPI configuration
    spi_host_device_t spi_host;
    spi_device_handle_t spi_dev;
    int spi_sck;
    int spi_mosi;
    int spi_miso;
    int spi_cs;
    int spi_dc;
    int rst_pin;

    // Display parameters
    int16_t width;
    int16_t height;
    int16_t _width;
    int16_t _height;
    uint8_t rotation;
    uint8_t text_size;
    uint16_t text_color;
    uint16_t text_bg_color;
    int16_t cursor_x;
    int16_t cursor_y;
    bool text_wrap;
    uint8_t font;
    int16_t addr_row[2];
    int16_t addr_col[2];

    // Color order
    bool rgb_order;  // true = RGB, false = BGR
    bool invert_colors;

    // Initialization state
    bool initialized;

    // Method pointers (C++-style API compatibility)
    tft_init_fn init;
    tft_setRotation_fn setRotation;
    tft_fillScreen_fn fillScreen;
    tft_drawPixel_fn drawPixel;
    tft_drawFastHLine_fn drawFastHLine;
    tft_drawFastVLine_fn drawFastVLine;
    tft_fillRect_fn fillRect;
    tft_drawRect_fn drawRect;
    tft_drawCircle_fn drawCircle;
    tft_fillCircle_fn fillCircle;
    tft_drawTriangle_fn drawTriangle;
    tft_fillTriangle_fn fillTriangle;
    tft_setTextColor_fn setTextColor;
    tft_setTextSize_fn setTextSize;
    tft_setCursor_fn setCursor;
    tft_write_fn write;
    tft_print_fn print;
    tft_getTextBounds_fn getTextBounds;
    tft_width_fn width;
    tft_height_fn height;
    tft_pushImage_fn pushImage;
    tft_writecommand_fn writecommand;
    tft_writedata_fn writedata;
};

// ============================================================================
// CONSTRUCTOR/DESTRUCTOR
// ============================================================================

/**
 * @brief Create a new TFT_eSPI instance
 * @return Pointer to TFT_eSPI instance, or NULL on failure
 */
TFT_eSPI* TFT_eSPI_new(void);

/**
 * @brief Delete a TFT_eSPI instance
 * @param tft Pointer to TFT_eSPI instance
 */
void TFT_eSPI_delete(TFT_eSPI *tft);

// ============================================================================
// INITIALIZATION
// ============================================================================

/**
 * @brief Initialize the display
 * @param tft Pointer to TFT_eSPI instance
 * @return ESP_OK on success
 */
esp_err_t TFT_eSPI_init(TFT_eSPI *tft);

// ============================================================================
// BASIC DRAWING
// ============================================================================

/**
 * @brief Draw a pixel
 */
void TFT_eSPI_drawPixel(TFT_eSPI *tft, int16_t x, int16_t y, uint16_t color);

/**
 * @brief Draw a horizontal line
 */
void TFT_eSPI_drawFastHLine(TFT_eSPI *tft, int16_t x, int16_t y, int16_t w, uint16_t color);

/**
 * @brief Draw a vertical line
 */
void TFT_eSPI_drawFastVLine(TFT_eSPI *tft, int16_t x, int16_t y, int16_t h, uint16_t color);

/**
 * @brief Fill a rectangle
 */
void TFT_eSPI_fillRect(TFT_eSPI *tft, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);

/**
 * @brief Draw a rectangle outline
 */
void TFT_eSPI_drawRect(TFT_eSPI *tft, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);

/**
 * @brief Fill the screen with a color
 */
void TFT_eSPI_fillScreen(TFT_eSPI *tft, uint16_t color);

/**
 * @brief Draw a circle outline
 */
void TFT_eSPI_drawCircle(TFT_eSPI *tft, int16_t x0, int16_t y0, int16_t r, uint16_t color);

/**
 * @brief Fill a circle
 */
void TFT_eSPI_fillCircle(TFT_eSPI *tft, int16_t x0, int16_t y0, int16_t r, uint16_t color);

/**
 * @brief Draw a triangle
 */
void TFT_eSPI_drawTriangle(TFT_eSPI *tft, int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color);

/**
 * @brief Fill a triangle
 */
void TFT_eSPI_fillTriangle(TFT_eSPI *tft, int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color);

// ============================================================================
// TEXT HANDLING
// ============================================================================

/**
 * @brief Set text color (foreground and background)
 */
void TFT_eSPI_setTextColor(TFT_eSPI *tft, uint16_t color, uint16_t bg);

/**
 * @brief Set text size
 */
void TFT_eSPI_setTextSize(TFT_eSPI *tft, uint8_t size);

/**
 * @brief Set text cursor position
 */
void TFT_eSPI_setCursor(TFT_eSPI *tft, int16_t x, int16_t y);

/**
 * @brief Write a character
 */
size_t TFT_eSPI_write(TFT_eSPI *tft, uint8_t c);

/**
 * @brief Print a string
 */
size_t TFT_eSPI_print(TFT_eSPI *tft, const char *str);

/**
 * @brief Get text bounds
 */
void TFT_eSPI_getTextBounds(TFT_eSPI *tft, const char *str, int16_t x, int16_t y, int16_t *x1, int16_t *y1, uint16_t *w, uint16_t *h);

// ============================================================================
// DISPLAY CONTROL
// ============================================================================

/**
 * @brief Set display rotation (0-3)
 */
void TFT_eSPI_setRotation(TFT_eSPI *tft, uint8_t rotation);

/**
 * @brief Invert display colors
 */
void TFT_eSPI_invertDisplay(TFT_eSPI *tft, bool invert);

/**
 * @brief Send a command byte
 */
void TFT_eSPI_writecommand(TFT_eSPI *tft, uint8_t cmd);

/**
 * @brief Send a data byte
 */
void TFT_eSPI_writedata(TFT_eSPI *tft, uint8_t data);

/**
 * @brief Push image (RGB565 bitmap)
 */
void TFT_eSPI_pushImage(TFT_eSPI *tft, int16_t x, int16_t y, int16_t w, int16_t h, const uint16_t *data);

// ============================================================================
// UTILITY
// ============================================================================

/**
 * @brief Get display width
 */
int16_t TFT_eSPI_width(TFT_eSPI *tft);

/**
 * @brief Get display height
 */
int16_t TFT_eSPI_height(TFT_eSPI *tft);

/**
 * @brief Set address window
 */
void TFT_eSPI_setAddrWindow(TFT_eSPI *tft, int16_t x0, int16_t y0, int16_t x1, int16_t y1);

// ============================================================================
// C++ COMPATIBILITY (inline methods)
// ============================================================================

#ifdef __cplusplus
inline void TFT_eSPI::drawPixel(int16_t x, int16_t y, uint16_t color) {
    TFT_eSPI_drawPixel(this, x, y, color);
}
inline void TFT_eSPI::drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) {
    TFT_eSPI_drawFastHLine(this, x, y, w, color);
}
inline void TFT_eSPI::drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) {
    TFT_eSPI_drawFastVLine(this, x, y, h, color);
}
inline void TFT_eSPI::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    TFT_eSPI_fillRect(this, x, y, w, h, color);
}
inline void TFT_eSPI::drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    TFT_eSPI_drawRect(this, x, y, w, h, color);
}
inline void TFT_eSPI::fillScreen(uint16_t color) {
    TFT_eSPI_fillScreen(this, color);
}
inline void TFT_eSPI::drawCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color) {
    TFT_eSPI_drawCircle(this, x0, y0, r, color);
}
inline void TFT_eSPI::fillCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color) {
    TFT_eSPI_fillCircle(this, x0, y0, r, color);
}
inline void TFT_eSPI::drawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color) {
    TFT_eSPI_drawTriangle(this, x0, y0, x1, y1, x2, y2, color);
}
inline void TFT_eSPI::fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color) {
    TFT_eSPI_fillTriangle(this, x0, y0, x1, y1, x2, y2, color);
}
inline void TFT_eSPI::setTextColor(uint16_t color, uint16_t bg) {
    TFT_eSPI_setTextColor(this, color, bg);
}
inline void TFT_eSPI::setTextSize(uint8_t size) {
    TFT_eSPI_setTextSize(this, size);
}
inline void TFT_eSPI::setCursor(int16_t x, int16_t y) {
    TFT_eSPI_setCursor(this, x, y);
}
inline size_t TFT_eSPI::write(uint8_t c) {
    return TFT_eSPI_write(this, c);
}
inline size_t TFT_eSPI::print(const char *str) {
    return TFT_eSPI_print(this, str);
}
inline void TFT_eSPI::getTextBounds(const char *str, int16_t x, int16_t y, int16_t *x1, int16_t *y1, uint16_t *w, uint16_t *h) {
    TFT_eSPI_getTextBounds(this, str, x, y, x1, y1, w, h);
}
inline void TFT_eSPI::setRotation(uint8_t rotation) {
    TFT_eSPI_setRotation(this, rotation);
}
inline void TFT_eSPI::invertDisplay(bool invert) {
    TFT_eSPI_invertDisplay(this, invert);
}
inline void TFT_eSPI::writecommand(uint8_t cmd) {
    TFT_eSPI_writecommand(this, cmd);
}
inline void TFT_eSPI::writedata(uint8_t data) {
    TFT_eSPI_writedata(this, data);
}
inline void TFT_eSPI::pushImage(int16_t x, int16_t y, int16_t w, int16_t h, const uint16_t *data) {
    TFT_eSPI_pushImage(this, x, y, w, h, data);
}
inline int16_t TFT_eSPI::width() {
    return TFT_eSPI_width(this);
}
inline int16_t TFT_eSPI::height() {
    return TFT_eSPI_height(this);
}
inline void TFT_eSPI::setAddrWindow(int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
    TFT_eSPI_setAddrWindow(this, x0, y0, x1, y1);
}
#endif

#ifdef __cplusplus
}
#endif