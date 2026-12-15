idf_component_register(
    SRCS
        "main.c"
        "protocol.c"
        "ble_service.c"
        "display.c"
        "battery.c"
        "vibration.c"
        "buttons.c"
    INCLUDE_DIRS
        "."
        "/Users/shaouryan/components/TFT_eSPI"
        "/Users/shaouryan/esp/esp-idf/components/bt/host/nimble/esp-hci/include"
    REQUIRES
        nvs_flash
        esp_common
        esp_hw_support
        esp_system
        freertos
        log
        bt
        esp_bt
        esp_driver_gpio
        esp_driver_i2c
        esp_driver_spi
        esp_lcd
        esp_driver_uart
        esp_adc
        esp_driver_ledc
        esp_timer
        heap
        hal
        driver
)

# Compile definitions
target_compile_definitions(${COMPONENT_LIB} PRIVATE
    QU_NAV_VERSION_MAJOR=1
    QU_NAV_VERSION_MINOR=0
    QU_NAV_VERSION_PATCH=0
    QU_NAV_PROTOCOL_VERSION=2
)

# Compiler warnings
target_compile_options(${COMPONENT_LIB} PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-missing-field-initializers
)
