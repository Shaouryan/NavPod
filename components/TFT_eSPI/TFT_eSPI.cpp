/**
 * @file TFT_eSPI.cpp
 * @brief TFT_eSPI implementation for ST7735R on ESP32-C6
 *
 * Minimal TFT_eSPI-compatible driver using ESP-IDF SPI master driver.
 * Provides the API subset needed for QuNav navigation display.
 */

#include "TFT_eSPI.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>
#include <stdlib.h>

static const char *TAG = "TFT_eSPI";

// ============================================================================
// SPI TRANSACTION HELPERS
// ============================================================================

static esp_err_t spi_write_cmd(TFT_eSPI *tft, uint8_t cmd) {
    spi_transaction_t trans = {
        .length = 8,
        .tx_buffer = &cmd,
        .user = (void*)0,  // DC = 0 for command
    };
    gpio_set_level(tft->spi_dc, 0);
    return spi_device_polling_transmit(tft->spi_dev, &trans);
}

static esp_err_t spi_write_data(TFT_eSPI *tft, const uint8_t *data, size_t len) {
    if (len == 0) return ESP_OK;
    spi_transaction_t trans = {
        .length = len * 8,
        .tx_buffer = data,
        .user = (void*)1,  // DC = 1 for data
    };
    gpio_set_level(tft->spi_dc, 1);
    return spi_device_polling_transmit(tft->spi_dev, &trans);
}

static esp_err_t spi_write_data16(TFT_eSPI *tft, const uint16_t *data, size_t len) {
    if (len == 0) return ESP_OK;
    spi_transaction_t trans = {
        .length = len * 16,
        .tx_buffer = data,
        .user = (void*)1,
    };
    gpio_set_level(tft->spi_dc, 1);
    return spi_device_polling_transmit(tft->spi_dev, &trans);
}

// ============================================================================
// LOW-LEVEL INITIALIZATION SEQUENCE FOR ST7735R
// ============================================================================

static const uint8_t init_cmds[] = {
    // SWRESET - Software reset
    0x01, 0x80, 0x00,  // cmd, delay(128ms), no data

    // SLPOUT - Sleep out
    0x11, 0x80, 0x78,  // cmd, delay(120ms), no data

    // FRMCTR1 - Frame rate control (normal mode)
    0xB1, 0x03, 0x01, 0x2C, 0x2D,

    // FRMCTR2 - Frame rate control (idle mode)
    0xB2, 0x03, 0x01, 0x2C, 0x2D,

    // FRMCTR3 - Frame rate control (partial mode)
    0xB3, 0x06, 0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D,

    // INVCTR - Display inversion control
    0xB4, 0x01, 0x07,

    // PWCTR1 - Power control 1
    0xC0, 0x03, 0xA2, 0x02, 0x84,

    // PWCTR2 - Power control 2
    0xC1, 0x01, 0xC5,

    // PWCTR3 - Power control 3
    0xC2, 0x02, 0x0A, 0x00,

    // PWCTR4 - Power control 4
    0xC3, 0x02, 0x8A, 0x2A,

    // PWCTR5 - Power control 5
    0xC4, 0x02, 0x8A, 0xEE,

    // VMCTR1 - VCOM control 1
    0xC5, 0x01, 0x0E,

    // INVOFF - Display inversion off
    0x20, 0x00,

    // MADCTL - Memory access control
    0x36, 0x01, 0xC8,  // MY | MX | BGR (rotation 0)

    // COLMOD - Interface pixel format
    0x3A, 0x01, 0x05,  // 16-bit/pixel (RGB565)

    // GMCTRP1 - Positive gamma correction
    0xE0, 0x10, 0x02, 0x1C, 0x07, 0x12, 0x37, 0x32, 0x29, 0x2D, 0x29, 0x25, 0x2B, 0x39, 0x00, 0x01, 0x03, 0x10,

    // GMCTRN1 - Negative gamma correction
    0xE1, 0x10, 0x03, 0x1D, 0x07, 0x06, 0x2E, 0x2C, 0x29, 0x2D, 0x2E, 0x2E, 0x37, 0x3F, 0x00, 0x00, 0x02, 0x10,

    // NORON - Normal display on
    0x13, 0x80, 0x0A,  // cmd, delay(10ms), no data

    // DISPON - Display on
    0x29, 0x80, 0x64,  // cmd, delay(100ms), no data

    0xFF  // End marker
};

// ============================================================================
// FONT DATA (5x7 built-in font)
// ============================================================================

// Minimal 5x7 font for ASCII 32-126
static const uint8_t font_5x7[][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, // 32 ' '
    {0x00, 0x00, 0x5F, 0x00, 0x00}, // 33 '!'
    {0x00, 0x07, 0x00, 0x07, 0x00}, // 34 '"'
    {0x14, 0x7F, 0x14, 0x7F, 0x14}, // 35 '#'
    {0x24, 0x2A, 0x7F, 0x2A, 0x12}, // 36 '$'
    {0x23, 0x13, 0x08, 0x64, 0x62}, // 37 '%'
    {0x36, 0x49, 0x55, 0x22, 0x50}, // 38 '&'
    {0x00, 0x05, 0x03, 0x00, 0x00}, // 39 '''
    {0x00, 0x1C, 0x22, 0x41, 0x00}, // 40 '('
    {0x00, 0x41, 0x22, 0x1C, 0x00}, // 41 ')'
    {0x14, 0x08, 0x3E, 0x08, 0x14}, // 42 '*'
    {0x08, 0x08, 0x3E, 0x08, 0x08}, // 43 '+'
    {0x00, 0x50, 0x30, 0x00, 0x00}, // 44 ','
    {0x08, 0x08, 0x08, 0x08, 0x08}, // 45 '-'
    {0x00, 0x60, 0x60, 0x00, 0x00}, // 46 '.'
    {0x20, 0x10, 0x08, 0x04, 0x02}, // 47 '/'
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, // 48 '0'
    {0x00, 0x42, 0x7F, 0x40, 0x00}, // 49 '1'
    {0x42, 0x61, 0x51, 0x49, 0x46}, // 50 '2'
    {0x21, 0x41, 0x45, 0x4B, 0x31}, // 51 '3'
    {0x18, 0x14, 0x12, 0x7F, 0x10}, // 52 '4'
    {0x27, 0x45, 0x45, 0x45, 0x39}, // 53 '5'
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, // 54 '6'
    {0x01, 0x71, 0x09, 0x05, 0x03}, // 55 '7'
    {0x36, 0x49, 0x49, 0x49, 0x36}, // 56 '8'
    {0x06, 0x49, 0x49, 0x29, 0x1E}, // 57 '9'
    {0x00, 0x36, 0x36, 0x00, 0x00}, // 58 ':'
    {0x00, 0x56, 0x36, 0x00, 0x00}, // 59 ';'
    {0x08, 0x14, 0x22, 0x41, 0x00}, // 60 '<'
    {0x14, 0x14, 0x14, 0x14, 0x14}, // 61 '='
    {0x00, 0x41, 0x22, 0x14, 0x08}, // 62 '>'
    {0x02, 0x01, 0x51, 0x09, 0x06}, // 63 '?'
    {0x32, 0x49, 0x79, 0x41, 0x3E}, // 64 '@'
    {0x7E, 0x11, 0x11, 0x11, 0x7E}, // 65 'A'
    {0x7F, 0x49, 0x49, 0x49, 0x36}, // 66 'B'
    {0x3E, 0x41, 0x41, 0x41, 0x22}, // 67 'C'
    {0x7F, 0x41, 0x41, 0x22, 0x1C}, // 68 'D'
    {0x7F, 0x49, 0x49, 0x49, 0x41}, // 69 'E'
    {0x7F, 0x09, 0x09, 0x09, 0x01}, // 70 'F'
    {0x3E, 0x41, 0x49, 0x49, 0x7A}, // 71 'G'
    {0x7F, 0x08, 0x08, 0x08, 0x7F}, // 72 'H'
    {0x00, 0x41, 0x7F, 0x41, 0x00}, // 73 'I'
    {0x20, 0x40, 0x41, 0x3F, 0x01}, // 74 'J'
    {0x7F, 0x08, 0x14, 0x22, 0x41}, // 75 'K'
    {0x7F, 0x40, 0x40, 0x40, 0x40}, // 76 'L'
    {0x7F, 0x02, 0x0C, 0x02, 0x7F}, // 77 'M'
    {0x7F, 0x04, 0x08, 0x10, 0x7F}, // 78 'N'
    {0x3E, 0x41, 0x41, 0x41, 0x3E}, // 79 'O'
    {0x7F, 0x09, 0x09, 0x09, 0x06}, // 80 'P'
    {0x3E, 0x41, 0x51, 0x21, 0x5E}, // 81 'Q'
    {0x7F, 0x09, 0x19, 0x29, 0x46}, // 82 'R'
    {0x46, 0x49, 0x49, 0x49, 0x31}, // 83 'S'
    {0x01, 0x01, 0x7F, 0x01, 0x01}, // 84 'T'
    {0x3F, 0x40, 0x40, 0x40, 0x3F}, // 85 'U'
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, // 86 'V'
    {0x3F, 0x40, 0x38, 0x40, 0x3F}, // 87 'W'
    {0x63, 0x14, 0x08, 0x14, 0x63}, // 88 'X'
    {0x07, 0x08, 0x70, 0x08, 0x07}, // 89 'Y'
    {0x61, 0x51, 0x49, 0x45, 0x43}, // 90 'Z'
    {0x00, 0x7F, 0x41, 0x41, 0x00}, // 91 '['
    {0x02, 0x04, 0x08, 0x10, 0x20}, // 92 '\'
    {0x00, 0x41, 0x41, 0x7F, 0x00}, // 93 ']'
    {0x04, 0x02, 0x01, 0x02, 0x04}, // 94 '^'
    {0x40, 0x40, 0x40, 0x40, 0x40}, // 95 '_'
    {0x00, 0x01, 0x02, 0x04, 0x00}, // 96 '`'
    {0x20, 0x54, 0x54, 0x54, 0x78}, // 97 'a'
    {0x7F, 0x48, 0x44, 0x44, 0x38}, // 98 'b'
    {0x38, 0x44, 0x44, 0x44, 0x20}, // 99 'c'
    {0x38, 0x44, 0x44, 0x48, 0x7F}, // 100 'd'
    {0x38, 0x54, 0x54, 0x54, 0x18}, // 101 'e'
    {0x08, 0x7E, 0x09, 0x01, 0x02}, // 102 'f'
    {0x0C, 0x52, 0x52, 0x52, 0x3E}, // 103 'g'
    {0x7F, 0x08, 0x04, 0x04, 0x78}, // 104 'h'
    {0x00, 0x44, 0x7D, 0x40, 0x00}, // 105 'i'
    {0x20, 0x40, 0x44, 0x3D, 0x00}, // 106 'j'
    {0x7F, 0x10, 0x28, 0x44, 0x00}, // 107 'k'
    {0x00, 0x41, 0x7F, 0x40, 0x00}, // 108 'l'
    {0x7C, 0x04, 0x18, 0x04, 0x78}, // 109 'm'
    {0x7C, 0x08, 0x04, 0x04, 0x78}, // 110 'n'
    {0x38, 0x44, 0x44, 0x44, 0x38}, // 111 'o'
    {0x7C, 0x14, 0x14, 0x14, 0x08}, // 112 'p'
    {0x08, 0x14, 0x14, 0x18, 0x7C}, // 113 'q'
    {0x7C, 0x08, 0x04, 0x04, 0x08}, // 114 'r'
    {0x48, 0x54, 0x54, 0x54, 0x20}, // 115 's'
    {0x04, 0x3F, 0x44, 0x40, 0x20}, // 116 't'
    {0x3C, 0x40, 0x40, 0x20, 0x7C}, // 117 'u'
    {0x1C, 0x20, 0x40, 0x20, 0x1C}, // 118 'v'
    {0x3C, 0x40, 0x30, 0x40, 0x3C}, // 119 'w'
    {0x44, 0x28, 0x10, 0x28, 0x44}, // 120 'x'
    {0x0C, 0x50, 0x50, 0x50, 0x3C}, // 121 'y'
    {0x44, 0x64, 0x54, 0x4C, 0x44}, // 122 'z'
    {0x00, 0x08, 0x36, 0x41, 0x00}, // 123 '{'
    {0x00, 0x00, 0x7F, 0x00, 0x00}, // 124 '|'
    {0x00, 0x41, 0x36, 0x08, 0x00}, // 125 '}'
    {0x10, 0x08, 0x08, 0x10, 0x08}, // 126 '~'
};

// ============================================================================
// CONSTRUCTOR / DESTRUCTOR
// ============================================================================

TFT_eSPI* TFT_eSPI_new(void) {
    TFT_eSPI *tft = (TFT_eSPI*)heap_caps_calloc(1, sizeof(TFT_eSPI), MALLOC_CAP_DEFAULT);
    if (!tft) {
        ESP_LOGE(TAG, "Failed to allocate TFT_eSPI struct");
        return NULL;
    }

    // Default pin assignments (will be overridden by board_config.h values)
    tft->spi_host = SPI2_HOST;
    tft->spi_sck = GPIO_NUM_NC;
    tft->spi_mosi = GPIO_NUM_NC;
    tft->spi_miso = GPIO_NUM_NC;
    tft->spi_cs = GPIO_NUM_NC;
    tft->spi_dc = GPIO_NUM_NC;
    tft->rst_pin = GPIO_NUM_NC;

    tft->width = 128;
    tft->height = 160;
    tft->_width = 128;
    tft->_height = 160;
    tft->rotation = 0;
    tft->text_size = 1;
    tft->text_color = TFT_WHITE;
    tft->text_bg_color = TFT_BLACK;
    tft->cursor_x = 0;
    tft->cursor_y = 0;
    tft->text_wrap = true;
    tft->font = 1;
    tft->rgb_order = false;  // BGR for ST7735R
    tft->invert_colors = false;
    tft->initialized = false;

    // Initialize method pointers
    tft->init = TFT_eSPI_init;
    tft->setRotation = TFT_eSPI_setRotation;
    tft->fillScreen = TFT_eSPI_fillScreen;
    tft->drawPixel = TFT_eSPI_drawPixel;
    tft->drawFastHLine = TFT_eSPI_drawFastHLine;
    tft->drawFastVLine = TFT_eSPI_drawFastVLine;
    tft->fillRect = TFT_eSPI_fillRect;
    tft->drawRect = TFT_eSPI_drawRect;
    tft->drawCircle = TFT_eSPI_drawCircle;
    tft->fillCircle = TFT_eSPI_fillCircle;
    tft->drawTriangle = TFT_eSPI_drawTriangle;
    tft->fillTriangle = TFT_eSPI_fillTriangle;
    tft->setTextColor = TFT_eSPI_setTextColor;
    tft->setTextSize = TFT_eSPI_setTextSize;
    tft->setCursor = TFT_eSPI_setCursor;
    tft->write = TFT_eSPI_write;
    tft->print = TFT_eSPI_print;
    tft->getTextBounds = TFT_eSPI_getTextBounds;
    tft->width = TFT_eSPI_width;
    tft->height = TFT_eSPI_height;
    tft->pushImage = TFT_eSPI_pushImage;
    tft->writecommand = TFT_eSPI_writecommand;
    tft->writedata = TFT_eSPI_writedata;

    return tft;
}

void TFT_eSPI_delete(TFT_eSPI *tft) {
    if (tft) {
        if (tft->spi_dev) {
            spi_bus_remove_device(tft->spi_dev);
        }
        free(tft);
    }
}

// ============================================================================
// INITIALIZATION
// ============================================================================

esp_err_t TFT_eSPI_init(TFT_eSPI *tft) {
    if (!tft) return ESP_ERR_INVALID_ARG;
    if (tft->initialized) return ESP_OK;

    // Validate required pins
    if (tft->spi_sck == GPIO_NUM_NC || tft->spi_mosi == GPIO_NUM_NC ||
        tft->spi_cs == GPIO_NUM_NC || tft->spi_dc == GPIO_NUM_NC) {
        ESP_LOGE(TAG, "Required SPI pins not configured (SCK, MOSI, CS, DC)");
        return ESP_ERR_INVALID_STATE;
    }

    // Configure GPIOs
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << tft->spi_dc) | (1ULL << tft->spi_cs),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io_conf));

    if (tft->rst_pin != GPIO_NUM_NC) {
        gpio_config_t rst_conf = {
            .pin_bit_mask = (1ULL << tft->rst_pin),
            .mode = GPIO_MODE_OUTPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_ERROR_CHECK(gpio_config(&rst_conf));
        gpio_set_level(tft->rst_pin, 0);
        vTaskDelay(pdMS_TO_TICKS(10));
        gpio_set_level(tft->rst_pin, 1);
        vTaskDelay(pdMS_TO_TICKS(120));
    }

    // Initialize SPI bus
    spi_bus_config_t bus_cfg = {
        .mosi_io_num = tft->spi_mosi,
        .miso_io_num = tft->spi_miso,
        .sclk_io_num = tft->spi_sck,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 128 * 160 * 2 + 8,  // Full screen + overhead
        .flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_IOMUX_PINS,
    };
    esp_err_t ret = spi_bus_initialize(tft->spi_host, &bus_cfg, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI bus init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    // Configure SPI device
    spi_device_interface_config_t dev_cfg = {
        .clock_speed_hz = 40 * 1000 * 1000,  // 40 MHz
        .mode = 0,
        .spics_io_num = tft->spi_cs,
        .queue_size = 7,
        .pre_cb = NULL,
        .post_cb = NULL,
        .flags = SPI_DEVICE_HALFDUPLEX,
    };
    ret = spi_bus_add_device(tft->spi_host, &dev_cfg, &tft->spi_dev);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI device add failed: %s", esp_err_to_name(ret));
        spi_bus_free(tft->spi_host);
        return ret;
    }

    // Run initialization sequence
    const uint8_t *cmd_ptr = init_cmds;
    while (*cmd_ptr != 0xFF) {
        uint8_t cmd = *cmd_ptr++;
        uint8_t flags = *cmd_ptr++;
        uint8_t data_len = flags & 0x7F;
        bool has_delay = (flags & 0x80) != 0;

        spi_write_cmd(tft, cmd);

        if (data_len > 0) {
            spi_write_data(tft, cmd_ptr, data_len);
            cmd_ptr += data_len;
        }

        if (has_delay) {
            uint8_t delay_ms = *cmd_ptr++;
            vTaskDelay(pdMS_TO_TICKS(delay_ms));
        }
    }

    // Set initial rotation
    TFT_eSPI_setRotation(tft, tft->rotation);

    tft->initialized = true;
    ESP_LOGI(TAG, "ST7735R initialized successfully (%dx%d)", tft->width, tft->height);
    return ESP_OK;
}

// ============================================================================
// BASIC DRAWING
// ============================================================================

void TFT_eSPI_drawPixel(TFT_eSPI *tft, int16_t x, int16_t y, uint16_t color) {
    if (!tft || !tft->initialized) return;
    if (x < 0 || x >= tft->width || y < 0 || y >= tft->height) return;

    TFT_eSPI_setAddrWindow(tft, x, y, x, y);
    uint16_t c = color;
    spi_write_data16(tft, &c, 1);
}

void TFT_eSPI_drawFastHLine(TFT_eSPI *tft, int16_t x, int16_t y, int16_t w, uint16_t color) {
    if (!tft || !tft->initialized || w <= 0) return;
    if (y < 0 || y >= tft->height) return;
    if (x < 0) { w += x; x = 0; }
    if (x + w > tft->width) w = tft->width - x;
    if (w <= 0) return;

    TFT_eSPI_setAddrWindow(tft, x, y, x + w - 1, y);

    // Create line buffer
    uint16_t *line = (uint16_t*)heap_caps_malloc(w * sizeof(uint16_t), MALLOC_CAP_DMA);
    if (line) {
        for (int i = 0; i < w; i++) line[i] = color;
        spi_write_data16(tft, line, w);
        free(line);
    }
}

void TFT_eSPI_drawFastVLine(TFT_eSPI *tft, int16_t x, int16_t y, int16_t h, uint16_t color) {
    if (!tft || !tft->initialized || h <= 0) return;
    if (x < 0 || x >= tft->width) return;
    if (y < 0) { h += y; y = 0; }
    if (y + h > tft->height) h = tft->height - y;
    if (h <= 0) return;

    TFT_eSPI_setAddrWindow(tft, x, y, x, y + h - 1);

    uint16_t *line = (uint16_t*)heap_caps_malloc(h * sizeof(uint16_t), MALLOC_CAP_DMA);
    if (line) {
        for (int i = 0; i < h; i++) line[i] = color;
        spi_write_data16(tft, line, h);
        free(line);
    }
}

void TFT_eSPI_fillRect(TFT_eSPI *tft, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    if (!tft || !tft->initialized || w <= 0 || h <= 0) return;

    // Clipping
    if (x >= tft->width || y >= tft->height) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > tft->width) w = tft->width - x;
    if (y + h > tft->height) h = tft->height - y;
    if (w <= 0 || h <= 0) return;

    TFT_eSPI_setAddrWindow(tft, x, y, x + w - 1, y + h - 1);

    // Fill in chunks to avoid large DMA allocations
    const int CHUNK_SIZE = 1024;
    uint16_t *chunk = (uint16_t*)heap_caps_malloc(CHUNK_SIZE * sizeof(uint16_t), MALLOC_CAP_DMA);
    if (!chunk) return;

    for (int i = 0; i < CHUNK_SIZE; i++) chunk[i] = color;

    int total_pixels = w * h;
    int remaining = total_pixels;

    while (remaining > 0) {
        int send = (remaining > CHUNK_SIZE) ? CHUNK_SIZE : remaining;
        spi_write_data16(tft, chunk, send);
        remaining -= send;
    }

    free(chunk);
}

void TFT_eSPI_drawRect(TFT_eSPI *tft, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    if (!tft || !tft->initialized) return;
    TFT_eSPI_drawFastHLine(tft, x, y, w, color);
    TFT_eSPI_drawFastHLine(tft, x, y + h - 1, w, color);
    TFT_eSPI_drawFastVLine(tft, x, y, h, color);
    TFT_eSPI_drawFastVLine(tft, x + w - 1, y, h, color);
}

void TFT_eSPI_fillScreen(TFT_eSPI *tft, uint16_t color) {
    if (!tft || !tft->initialized) return;
    TFT_eSPI_fillRect(tft, 0, 0, tft->width, tft->height, color);
}

void TFT_eSPI_drawCircle(TFT_eSPI *tft, int16_t x0, int16_t y0, int16_t r, uint16_t color) {
    if (!tft || !tft->initialized || r <= 0) return;

    int16_t f = 1 - r;
    int16_t ddF_x = 1;
    int16_t ddF_y = -2 * r;
    int16_t x = 0;
    int16_t y = r;

    TFT_eSPI_drawPixel(tft, x0, y0 + r, color);
    TFT_eSPI_drawPixel(tft, x0, y0 - r, color);
    TFT_eSPI_drawPixel(tft, x0 + r, y0, color);
    TFT_eSPI_drawPixel(tft, x0 - r, y0, color);

    while (x < y) {
        if (f >= 0) {
            y--;
            ddF_y += 2;
            f += ddF_y;
        }
        x++;
        ddF_x += 2;
        f += ddF_x;

        TFT_eSPI_drawPixel(tft, x0 + x, y0 + y, color);
        TFT_eSPI_drawPixel(tft, x0 - x, y0 + y, color);
        TFT_eSPI_drawPixel(tft, x0 + x, y0 - y, color);
        TFT_eSPI_drawPixel(tft, x0 - x, y0 - y, color);
        TFT_eSPI_drawPixel(tft, x0 + y, y0 + x, color);
        TFT_eSPI_drawPixel(tft, x0 - y, y0 + x, color);
        TFT_eSPI_drawPixel(tft, x0 + y, y0 - x, color);
        TFT_eSPI_drawPixel(tft, x0 - y, y0 - x, color);
    }
}

void TFT_eSPI_fillCircle(TFT_eSPI *tft, int16_t x0, int16_t y0, int16_t r, uint16_t color) {
    if (!tft || !tft->initialized || r <= 0) return;

    TFT_eSPI_drawFastVLine(tft, x0, y0 - r, 2 * r + 1, color);

    int16_t f = 1 - r;
    int16_t ddF_x = 1;
    int16_t ddF_y = -2 * r;
    int16_t x = 0;
    int16_t y = r;

    while (x < y) {
        if (f >= 0) {
            y--;
            ddF_y += 2;
            f += ddF_y;
        }
        x++;
        ddF_x += 2;
        f += ddF_x;

        TFT_eSPI_drawFastVLine(tft, x0 + x, y0 - y, 2 * y + 1, color);
        TFT_eSPI_drawFastVLine(tft, x0 - x, y0 - y, 2 * y + 1, color);
        TFT_eSPI_drawFastVLine(tft, x0 + y, y0 - x, 2 * x + 1, color);
        TFT_eSPI_drawFastVLine(tft, x0 - y, y0 - x, 2 * x + 1, color);
    }
}

void TFT_eSPI_drawTriangle(TFT_eSPI *tft, int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color) {
    if (!tft || !tft->initialized) return;
    // Draw three lines
    // Using Bresenham line algorithm would be better, but for simplicity:
    // We'll use the line drawing from TFT_eSPI - but we don't have drawLine yet
    // For now, skip or implement basic line
    (void)x0; (void)y0; (void)x1; (void)y1; (void)x2; (void)y2; (void)color;
}

void TFT_eSPI_fillTriangle(TFT_eSPI *tft, int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color) {
    if (!tft || !tft->initialized) return;
    // Sort vertices by y coordinate
    if (y0 > y1) { int16_t t = y0; y0 = y1; y1 = t; t = x0; x0 = x1; x1 = t; }
    if (y1 > y2) { int16_t t = y1; y1 = y2; y2 = t; t = x1; x1 = x2; x2 = t; }
    if (y0 > y1) { int16_t t = y0; y0 = y1; y1 = t; t = x0; x0 = x1; x1 = t; }

    int16_t dx01 = x1 - x0;
    int16_t dy01 = y1 - y0;
    int16_t dx02 = x2 - x0;
    int16_t dy02 = y2 - y0;
    int16_t dx12 = x2 - x1;
    int16_t dy12 = y2 - y1;

    int16_t sa = 0;
    int16_t sb = 0;

    if (y1 == y2) {
        // Flat bottom triangle
        for (int16_t y = y0; y <= y1; y++) {
            int16_t x_start = x0 + (dx01 * (y - y0)) / dy01;
            int16_t x_end = x0 + (dx02 * (y - y0)) / dy02;
            if (x_start > x_end) { int16_t t = x_start; x_start = x_end; x_end = t; }
            TFT_eSPI_drawFastHLine(tft, x_start, y, x_end - x_start + 1, color);
        }
    } else if (y0 == y1) {
        // Flat top triangle
        for (int16_t y = y0; y <= y2; y++) {
            int16_t x_start = x2 + (dx12 * (y - y2)) / dy12;
            int16_t x_end = x2 + (dx02 * (y - y2)) / dy02;
            if (x_start > x_end) { int16_t t = x_start; x_start = x_end; x_end = t; }
            TFT_eSPI_drawFastHLine(tft, x_start, y, x_end - x_start + 1, color);
        }
    } else {
        // General triangle - split at y1
        for (int16_t y = y0; y <= y1; y++) {
            int16_t x_start = x0 + (dx01 * (y - y0)) / dy01;
            int16_t x_end = x0 + (dx02 * (y - y0)) / dy02;
            if (x_start > x_end) { int16_t t = x_start; x_start = x_end; x_end = t; }
            TFT_eSPI_drawFastHLine(tft, x_start, y, x_end - x_start + 1, color);
        }
        for (int16_t y = y1; y <= y2; y++) {
            int16_t x_start = x2 + (dx12 * (y - y2)) / dy12;
            int16_t x_end = x2 + (dx02 * (y - y2)) / dy02;
            if (x_start > x_end) { int16_t t = x_start; x_start = x_end; x_end = t; }
            TFT_eSPI_drawFastHLine(tft, x_start, y, x_end - x_start + 1, color);
        }
    }
}

// ============================================================================
// TEXT HANDLING
// ============================================================================

void TFT_eSPI_setTextColor(TFT_eSPI *tft, uint16_t color, uint16_t bg) {
    if (!tft) return;
    tft->text_color = color;
    tft->text_bg_color = bg;
}

void TFT_eSPI_setTextSize(TFT_eSPI *tft, uint8_t size) {
    if (!tft) return;
    tft->text_size = (size > 0) ? size : 1;
}

void TFT_eSPI_setCursor(TFT_eSPI *tft, int16_t x, int16_t y) {
    if (!tft) return;
    tft->cursor_x = x;
    tft->cursor_y = y;
}

size_t TFT_eSPI_write(TFT_eSPI *tft, uint8_t c) {
    if (!tft || !tft->initialized) return 0;

    if (c == '\n') {
        tft->cursor_y += 8 * tft->text_size;
        tft->cursor_x = 0;
        return 1;
    }
    if (c == '\r') {
        tft->cursor_x = 0;
        return 1;
    }

    if (c < 32 || c > 126) c = '?';

    const uint8_t *glyph = font_5x7[c - 32];
    int16_t char_w = 5 * tft->text_size;
    int16_t char_h = 8 * tft->text_size;

    // Check bounds and wrap
    if (tft->text_wrap && (tft->cursor_x + char_w > tft->width)) {
        tft->cursor_x = 0;
        tft->cursor_y += char_h;
    }

    if (tft->cursor_y + char_h > tft->height) {
        // Scroll or clamp - for now clamp
        tft->cursor_y = tft->height - char_h;
    }

    // Draw character
    for (int col = 0; col < 5; col++) {
        uint8_t line = glyph[col];
        for (int row = 0; row < 8; row++) {
            if (line & (1 << row)) {
                if (tft->text_size == 1) {
                    TFT_eSPI_drawPixel(tft, tft->cursor_x + col, tft->cursor_y + row, tft->text_color);
                } else {
                    TFT_eSPI_fillRect(tft,
                        tft->cursor_x + col * tft->text_size,
                        tft->cursor_y + row * tft->text_size,
                        tft->text_size, tft->text_size, tft->text_color);
                }
            } else if (tft->text_bg_color != tft->text_color) {
                if (tft->text_size == 1) {
                    TFT_eSPI_drawPixel(tft, tft->cursor_x + col, tft->cursor_y + row, tft->text_bg_color);
                } else {
                    TFT_eSPI_fillRect(tft,
                        tft->cursor_x + col * tft->text_size,
                        tft->cursor_y + row * tft->text_size,
                        tft->text_size, tft->text_size, tft->text_bg_color);
                }
            }
        }
    }

    // Inter-character spacing (1 pixel)
    if (tft->text_bg_color != tft->text_color) {
        TFT_eSPI_drawFastVLine(tft, tft->cursor_x + 5 * tft->text_size, tft->cursor_y, 8 * tft->text_size, tft->text_bg_color);
    }

    tft->cursor_x += 6 * tft->text_size;
    return 1;
}

size_t TFT_eSPI_print(TFT_eSPI *tft, const char *str) {
    if (!tft || !str) return 0;
    size_t count = 0;
    while (*str) {
        count += TFT_eSPI_write(tft, *str++);
    }
    return count;
}

void TFT_eSPI_getTextBounds(TFT_eSPI *tft, const char *str, int16_t x, int16_t y, int16_t *x1, int16_t *y1, uint16_t *w, uint16_t *h) {
    if (!tft || !str) return;

    int16_t cur_x = x;
    int16_t cur_y = y;
    int16_t min_x = x, max_x = x;
    int16_t min_y = y, max_y = y;

    while (*str) {
        uint8_t c = *str++;
        if (c == '\n') {
            cur_y += 8 * tft->text_size;
            cur_x = x;
            continue;
        }
        if (c == '\r') {
            cur_x = x;
            continue;
        }
        if (c < 32 || c > 126) c = '?';

        int16_t char_w = 6 * tft->text_size;
        int16_t char_h = 8 * tft->text_size;

        if (tft->text_wrap && (cur_x + char_w > tft->width)) {
            cur_x = x;
            cur_y += char_h;
        }

        min_x = (cur_x < min_x) ? cur_x : min_x;
        max_x = (cur_x + char_w > max_x) ? cur_x + char_w : max_x;
        min_y = (cur_y < min_y) ? cur_y : min_y;
        max_y = (cur_y + char_h > max_y) ? cur_y + char_h : max_y;

        cur_x += char_w;
    }

    if (x1) *x1 = min_x;
    if (y1) *y1 = min_y;
    if (w) *w = max_x - min_x;
    if (h) *h = max_y - min_y;
}

// ============================================================================
// DISPLAY CONTROL
// ============================================================================

void TFT_eSPI_setRotation(TFT_eSPI *tft, uint8_t rotation) {
    if (!tft || !tft->initialized) return;
    rotation &= 3;
    tft->rotation = rotation;

    uint8_t madctl = 0;
    switch (rotation) {
        case 0:  // Portrait
            madctl = ST7735_MADCTL_MX | ST7735_MADCTL_MY | ST7735_MADCTL_BGR;
            tft->width = 128;
            tft->height = 160;
            break;
        case 1:  // Landscape
            madctl = ST7735_MADCTL_MY | ST7735_MADCTL_MV | ST7735_MADCTL_BGR;
            tft->width = 160;
            tft->height = 128;
            break;
        case 2:  // Portrait inverted
            madctl = ST7735_MADCTL_BGR;
            tft->width = 128;
            tft->height = 160;
            break;
        case 3:  // Landscape inverted
            madctl = ST7735_MADCTL_MX | ST7735_MADCTL_MV | ST7735_MADCTL_BGR;
            tft->width = 160;
            tft->height = 128;
            break;
    }

    spi_write_cmd(tft, ST7735_MADCTL);
    spi_write_data(tft, &madctl, 1);

    tft->_width = tft->width;
    tft->_height = tft->height;
    tft->cursor_x = 0;
    tft->cursor_y = 0;
}

void TFT_eSPI_invertDisplay(TFT_eSPI *tft, bool invert) {
    if (!tft || !tft->initialized) return;
    tft->invert_colors = invert;
    spi_write_cmd(tft, invert ? ST7735_INVON : ST7735_INVOFF);
}

void TFT_eSPI_writecommand(TFT_eSPI *tft, uint8_t cmd) {
    if (!tft || !tft->initialized) return;
    spi_write_cmd(tft, cmd);
}

void TFT_eSPI_writedata(TFT_eSPI *tft, uint8_t data) {
    if (!tft || !tft->initialized) return;
    spi_write_data(tft, &data, 1);
}

void TFT_eSPI_pushImage(TFT_eSPI *tft, int16_t x, int16_t y, int16_t w, int16_t h, const uint16_t *data) {
    if (!tft || !tft->initialized || !data) return;

    if (x >= tft->width || y >= tft->height) return;
    if (x + w > tft->width) w = tft->width - x;
    if (y + h > tft->height) h = tft->height - y;
    if (w <= 0 || h <= 0) return;

    TFT_eSPI_setAddrWindow(tft, x, y, x + w - 1, y + h - 1);
    spi_write_data16(tft, data, w * h);
}

// ============================================================================
// UTILITY
// ============================================================================

int16_t TFT_eSPI_width(TFT_eSPI *tft) {
    return tft ? tft->width : 0;
}

int16_t TFT_eSPI_height(TFT_eSPI *tft) {
    return tft ? tft->height : 0;
}

void TFT_eSPI_setAddrWindow(TFT_eSPI *tft, int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
    if (!tft || !tft->initialized) return;

    uint8_t caset[4] = {
        (uint8_t)(x0 >> 8), (uint8_t)(x0 & 0xFF),
        (uint8_t)(x1 >> 8), (uint8_t)(x1 & 0xFF)
    };
    uint8_t raset[4] = {
        (uint8_t)(y0 >> 8), (uint8_t)(y0 & 0xFF),
        (uint8_t)(y1 >> 8), (uint8_t)(y1 & 0xFF)
    };

    spi_write_cmd(tft, ST7735_CASET);
    spi_write_data(tft, caset, 4);

    spi_write_cmd(tft, ST7735_RASET);
    spi_write_data(tft, raset, 4);

    spi_write_cmd(tft, ST7735_RAMWR);
}
