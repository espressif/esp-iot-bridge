cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Current host driver is unchanged. On IDF 6 it does not build for these chips:
# ESP32 still uses HSPI_HOST, which driver/spi_master.h no longer exposes.
# ESP32-C2 and ESP32-C61 have no RTC memory, and RTC_DATA_ATTR is a compile error.
if(IDF_VERSION_MAJOR GREATER_EQUAL 6 AND IDF_TARGET MATCHES "^(esp32|esp32c2|esp32c61)$")
    message(FATAL_ERROR
        "examples/host_mcu does not support ${IDF_TARGET} on ESP-IDF ${IDF_VERSION_MAJOR}.${IDF_VERSION_MINOR} or later. "
        "Use ESP-IDF v5.5.3 for this chip. C3, C5, C6, S2, S3, S31 and P4 still build on IDF 6.")
endif()

string(REGEX REPLACE ".*/\(.*\)" "\\1" CURDIR ${CMAKE_CURRENT_SOURCE_DIR})
project(${CURDIR})
