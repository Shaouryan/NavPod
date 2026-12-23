/**
 * @file battery.c
 * @brief QuNav Battery Management using MAX17048 Fuel Gauge
 */

#include "battery.h"
#include "board_config.h"
#include <string.h>
#include <driver/i2c.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static const char *TAG = "BATTERY";

// ============================================================================
// I2C CONFIGURATION
// ============================================================================

static i2c_config_t s_i2c_config = {
    .mode = I2C_MODE_MASTER,
    .sda_io_num = PIN_I2C_SDA,
    .scl_io_num = PIN_I2C_SCL,
    .sda_pullup_en = GPIO_PULLUP_ENABLE,
    .scl_pullup_en = GPIO_PULLUP_ENABLE,
    .master.clk_speed = I2C_FREQ_HZ,
};

// ============================================================================
// GLOBAL STATE
// ============================================================================

static bool s_initialized = false;
static battery_state_t s_state = {
    .percentage = 100,
    .voltage_mv = 4200,
    .current_ma = 0,
    .charging = false,
    .connected = false,
    .low_battery = false,
    .critical = false,
    .health_pct = 100,
    .temperature_c = 25.0f,
};
static battery_callback_t s_callback = NULL;
static SemaphoreHandle_t s_mutex = NULL;

// ============================================================================
// I2C HELPER FUNCTIONS
// ============================================================================

static esp_err_t i2c_write_register(uint8_t device_addr, uint8_t reg, uint16_t value) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_write_byte(cmd, (value >> 8) & 0xFF, true);  // MSB first
    i2c_master_write_byte(cmd, value & 0xFF, true);
    i2c_master_stop(cmd);
    esp_err_t rc = i2c_master_cmd_begin(I2C_PORT_NUM, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    return rc;
}

static esp_err_t i2c_read_register(uint8_t device_addr, uint8_t reg, uint16_t *value) {
    if (!value) return ESP_ERR_INVALID_ARG;

    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_READ, true);
    uint8_t msb, lsb;
    i2c_master_read_byte(cmd, &msb, I2C_MASTER_ACK);
    i2c_master_read_byte(cmd, &lsb, I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    esp_err_t rc = i2c_master_cmd_begin(I2C_PORT_NUM, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);

    if (rc == ESP_OK) {
        *value = (msb << 8) | lsb;
    }
    return rc;
}

static esp_err_t i2c_read_byte(uint8_t device_addr, uint8_t reg, uint8_t *value) {
    if (!value) return ESP_ERR_INVALID_ARG;

    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_READ, true);
    i2c_master_read_byte(cmd, value, I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    esp_err_t rc = i2c_master_cmd_begin(I2C_PORT_NUM, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    return rc;
}

// ============================================================================
// MAX17048 FUNCTIONS
// ============================================================================

static esp_err_t max17048_read_vcell(uint16_t *voltage_mv) {
    uint16_t raw;
    esp_err_t rc = i2c_read_register(MAX17048_ADDR, MAX17048_REG_VCELL, &raw);
    if (rc != ESP_OK) return rc;

    // VCELL register: 78.125 µV per bit
    *voltage_mv = (raw * 78125) / 1000000;
    return ESP_OK;
}

static esp_err_t max17048_read_soc(uint8_t *soc) {
    uint16_t raw;
    esp_err_t rc = i2c_read_register(MAX17048_ADDR, MAX17048_REG_SOC, &raw);
    if (rc != ESP_OK) return rc;

    // SOC register: 1% per 256 (high byte), 1/256% per bit (low byte)
    *soc = (uint8_t)(raw >> 8);
    if (*soc > 100) *soc = 100;
    return ESP_OK;
}

static esp_err_t max17048_read_crate(int16_t *crate) {
    uint16_t raw;
    esp_err_t rc = i2c_read_register(MAX17048_ADDR, MAX17048_REG_CRATE, &raw);
    if (rc != ESP_OK) return rc;

    // C/RATE register: 0.208% per bit, signed 16-bit
    *crate = (int16_t)raw;
    return ESP_OK;
}

static esp_err_t max17048_read_config(uint16_t *config) {
    return i2c_read_register(MAX17048_ADDR, MAX17048_REG_CONFIG, config);
}

static esp_err_t max17048_write_config(uint16_t config) {
    return i2c_write_register(MAX17048_ADDR, MAX17048_REG_CONFIG, config);
}

static esp_err_t max17048_reset(void) {
    return i2c_write_register(MAX17048_ADDR, MAX17048_REG_COMMAND, 0x5400);
}

static esp_err_t max17048_hibernate(bool enable) {
    if (enable) {
        // Set HIBRT register to maximum to enable hibernate
        return i2c_write_register(MAX17048_ADDR, MAX17048_REG_HIBRT, 0xFFFF);
    } else {
        // Clear HIBRT register to disable hibernate
        return i2c_write_register(MAX17048_ADDR, MAX17048_REG_HIBRT, 0x0000);
    }
}

// ============================================================================
// IP5306 FUNCTIONS
// ============================================================================

static esp_err_t ip5306_read_status(uint8_t *status) {
    return i2c_read_byte(IP5306_ADDR, IP5306_REG_READ0, status);
}

static esp_err_t ip5306_read_level(uint8_t *level) {
    return i2c_read_byte(IP5306_ADDR, IP5306_REG_READ1, level);
}

static esp_err_t ip5306_read_charging(uint8_t *charging) {
    return i2c_read_byte(IP5306_ADDR, IP5306_REG_READ2, charging);
}

// ============================================================================
// PUBLIC API IMPLEMENTATION
// ============================================================================

esp_err_t battery_init(battery_callback_t callback) {
    if (s_initialized) {
        return ESP_OK;
    }

    s_callback = callback;

    // Create mutex
    s_mutex = xSemaphoreCreateMutex();
    if (!s_mutex) {
        return ESP_ERR_NO_MEM;
    }

    if (!BATTERY_GAUGE_ENABLED) {
        ESP_LOGW(TAG, "Fuel gauge disabled in board_config.h, using simulated battery");
        s_initialized = true;
        return ESP_OK;
    }

    // Initialize I2C
    esp_err_t rc = i2c_param_config(I2C_PORT_NUM, &s_i2c_config);
    if (rc != ESP_OK) {
        ESP_LOGE(TAG, "I2C param config failed: %d", rc);
        return rc;
    }

    rc = i2c_driver_install(I2C_PORT_NUM, I2C_MODE_MASTER, 0, 0, 0);
    if (rc != ESP_OK) {
        ESP_LOGE(TAG, "I2C driver install failed: %d", rc);
        return rc;
    }

    // Test MAX17048 communication
    uint16_t version;
    rc = i2c_read_register(MAX17048_ADDR, MAX17048_REG_VERSION, &version);
    if (rc != ESP_OK) {
        ESP_LOGW(TAG, "MAX17048 not responding, using simulated battery");
        // Continue with simulated battery for development
        s_initialized = true;
        return ESP_OK;
    }

    ESP_LOGI(TAG, "MAX17048 version: 0x%04X", version);

    // Test IP5306 communication
    uint8_t ip5306_status;
    rc = i2c_read_byte(IP5306_ADDR, IP5306_REG_SYS_CTL0, &ip5306_status);
    if (rc == ESP_OK) {
        ESP_LOGI(TAG, "IP5306 detected, status: 0x%02X", ip5306_status);
    } else {
        ESP_LOGW(TAG, "IP5306 not responding");
    }

    s_initialized = true;

    // Read initial state
    battery_read_state(&s_state);

    ESP_LOGI(TAG, "Battery initialized: %u%%, %u mV", s_state.percentage, s_state.voltage_mv);
    return ESP_OK;
}

esp_err_t battery_deinit(void) {
    if (!s_initialized) {
        return ESP_OK;
    }

    i2c_driver_delete(I2C_PORT_NUM);

    if (s_mutex) {
        vSemaphoreDelete(s_mutex);
        s_mutex = NULL;
    }

    s_initialized = false;
    return ESP_OK;
}

esp_err_t battery_read_state(battery_state_t *state) {
    if (!state) return ESP_ERR_INVALID_ARG;
    if (!s_initialized) return ESP_ERR_INVALID_STATE;

    xSemaphoreTake(s_mutex, portMAX_DELAY);

    if (!BATTERY_GAUGE_ENABLED) {
        s_state.voltage_mv = 3700;
        s_state.percentage = ((s_state.voltage_mv - BATTERY_VOLTAGE_MIN_MV) * 100) /
                             (BATTERY_VOLTAGE_MAX_MV - BATTERY_VOLTAGE_MIN_MV);
        s_state.current_ma = 0;
        s_state.charging = false;
        s_state.connected = false;
        s_state.low_battery = false;
        s_state.critical = false;
        s_state.health_pct = 100;
        s_state.temperature_c = 25.0f;
        memcpy(state, &s_state, sizeof(battery_state_t));
        xSemaphoreGive(s_mutex);
        if (s_callback) {
            s_callback(state);
        }
        return ESP_OK;
    }

    // Read voltage
    uint16_t voltage_mv = 0;
    esp_err_t rc = max17048_read_vcell(&voltage_mv);
    if (rc != ESP_OK) {
        // Use simulated voltage for development
        voltage_mv = 3700;
    }

    // Read SOC
    uint8_t soc = 0;
    rc = max17048_read_soc(&soc);
    if (rc != ESP_OK) {
        // Estimate SOC from voltage
        if (voltage_mv >= BATTERY_VOLTAGE_MAX_MV) soc = 100;
        else if (voltage_mv <= BATTERY_VOLTAGE_MIN_MV) soc = 0;
        else soc = ((voltage_mv - BATTERY_VOLTAGE_MIN_MV) * 100) /
                   (BATTERY_VOLTAGE_MAX_MV - BATTERY_VOLTAGE_MIN_MV);
    }

    // Read C/RATE for current estimation
    int16_t crate = 0;
    max17048_read_crate(&crate);

    // Read IP5306 charging status
    uint8_t charging_status = 0;
    rc = ip5306_read_charging(&charging_status);
    bool charging = false;
    bool connected = false;
    if (rc == ESP_OK) {
        // IP5306 charging status bit interpretation
        // Bit 0: charging, Bit 1: fully charged, Bit 2: discharging
        charging = (charging_status & 0x01) != 0;
        connected = charging || ((charging_status & 0x04) != 0);
    } else {
        // Estimate from C/RATE (positive = charging)
        charging = crate > 0;
        connected = charging;
    }

    // Update state
    s_state.voltage_mv = voltage_mv;
    s_state.percentage = soc;
    s_state.current_ma = (crate * BATTERY_CAPACITY_MAH) / 1000;  // Approximate mA
    s_state.charging = charging;
    s_state.connected = connected;
    s_state.low_battery = soc <= BATTERY_LOW_THRESHOLD_PCT;
    s_state.critical = soc <= BATTERY_CRITICAL_PCT;
    s_state.health_pct = 100;  // Not available from MAX17048
    s_state.temperature_c = 25.0f;  // Not available from MAX17048

    memcpy(state, &s_state, sizeof(battery_state_t));

    xSemaphoreGive(s_mutex);

    // Invoke callback if registered
    if (s_callback) {
        s_callback(state);
    }

    return ESP_OK;
}

esp_err_t battery_get_state(battery_state_t *state) {
    if (!state) return ESP_ERR_INVALID_ARG;
    if (!s_initialized) return ESP_ERR_INVALID_STATE;

    xSemaphoreTake(s_mutex, portMAX_DELAY);
    memcpy(state, &s_state, sizeof(battery_state_t));
    xSemaphoreGive(s_mutex);

    return ESP_OK;
}

uint8_t battery_get_percentage(void) {
    if (!s_initialized) return 0xFF;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    uint8_t pct = s_state.percentage;
    xSemaphoreGive(s_mutex);
    return pct;
}

uint16_t battery_get_voltage_mv(void) {
    if (!s_initialized) return 0;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    uint16_t voltage = s_state.voltage_mv;
    xSemaphoreGive(s_mutex);
    return voltage;
}

bool battery_is_charging(void) {
    if (!s_initialized) return false;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    bool charging = s_state.charging;
    xSemaphoreGive(s_mutex);
    return charging;
}

bool battery_is_power_connected(void) {
    if (!s_initialized) return false;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    bool connected = s_state.connected;
    xSemaphoreGive(s_mutex);
    return connected;
}

bool battery_is_low(void) {
    if (!s_initialized) return false;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    bool low = s_state.low_battery;
    xSemaphoreGive(s_mutex);
    return low;
}

bool battery_is_critical(void) {
    if (!s_initialized) return false;
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    bool critical = s_state.critical;
    xSemaphoreGive(s_mutex);
    return critical;
}

esp_err_t battery_hibernate(void) {
    if (!s_initialized) return ESP_ERR_INVALID_STATE;
    return max17048_hibernate(true);
}

esp_err_t battery_wake(void) {
    if (!s_initialized) return ESP_ERR_INVALID_STATE;
    return max17048_hibernate(false);
}

esp_err_t battery_reset(void) {
    if (!s_initialized) return ESP_ERR_INVALID_STATE;
    return max17048_reset();
}

esp_err_t battery_calibrate(void) {
    if (!s_initialized) return ESP_ERR_INVALID_STATE;

    // Trigger calibration by writing to MODE register
    return i2c_write_register(MAX17048_ADDR, MAX17048_REG_MODE, 0x4000);
}
