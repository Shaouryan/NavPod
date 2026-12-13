# QuNav ESP32-C6 Firmware
# ESP-IDF Project Configuration

cmake_minimum_required(VERSION 3.16)

# Set the target chip
set(IDF_TARGET esp32c6)

# Include ESP-IDF build system
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Project name and version
project(QuNav VERSION 1.0.0 LANGUAGES C)

# Set C standard
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Compiler warnings
add_compile_options(
    -Wall
    -Wextra
    -Werror=implicit-function-declaration
    -Werror=return-type
    -Wno-unused-parameter
)

# Optimization for size
add_compile_options(-Os)

# Enable link-time optimization
set_property(TARGET ${PROJECT_NAME} PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
