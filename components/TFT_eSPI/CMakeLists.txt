# TFT_eSPI component for ESP-IDF
# Modified for ST7735R support on ESP32-C6

idf_component_register(
    SRCS
        "TFT_eSPI.cpp"
    INCLUDE_DIRS
        "."
    REQUIRES
        freertos
        esp_driver_spi
        esp_driver_gpio
        hal
    PRIV_REQUIRES
        esp_common
        esp_hw_support
        heap
        log
)

target_compile_options(${COMPONENT_LIB} PRIVATE
    -Wno-unused-parameter
    -Wno-missing-field-initializers
    -Wno-sign-compare
)

# Enable C++ exceptions if needed
# target_compile_options(${COMPONENT_LIB} PRIVATE -fexceptions)
