# QuNav Host-Runnable Unit Tests
# Build with: cmake -B build && cmake --build build

cmake_minimum_required(VERSION 3.16)
project(qunav_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Enable testing
enable_testing()

# Compiler warnings
add_compile_options(
    -Wall
    -Wextra
    -Werror
    -Wno-unused-parameter
)

# Debug build
set(CMAKE_BUILD_TYPE Debug)

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/../main ${CMAKE_CURRENT_SOURCE_DIR}/host_stubs)

# Test executable
add_executable(test_protocol
    test_protocol.c
    ../main/protocol.c
)

# Link libraries
target_link_libraries(test_protocol PRIVATE m)

# Define for host compilation
target_compile_definitions(test_protocol PRIVATE HOST_BUILD=1)

# Add tests
add_test(NAME protocol_tests COMMAND test_protocol)

# Custom target to run tests
add_custom_target(run_tests
    COMMAND test_protocol
    DEPENDS test_protocol
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)
