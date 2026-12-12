cmake_minimum_required(VERSION 3.16)
# All cloud dependencies are vendored from the book's working setup.
set(ENV{IDF_COMPONENT_MANAGER} "0")

# Classroom OTA demonstration variants. Select with, for example:
# idf.py -B build_ota_1_1_7 -D SL_OTA_DEMO_VERSION=1.1.7 build
# The embedded application version is validated by RainMaker before an OTA.
set(SL_OTA_DEMO_VERSION "1.1.6" CACHE STRING "Smart Light OTA demo firmware version")
set_property(CACHE SL_OTA_DEMO_VERSION PROPERTY STRINGS 1.1.6;1.1.7;1.1.8)
set(_sl_supported_ota_versions 1.1.6 1.1.7 1.1.8)
list(FIND _sl_supported_ota_versions "${SL_OTA_DEMO_VERSION}" _sl_ota_version_index)
if(_sl_ota_version_index EQUAL -1)
    message(FATAL_ERROR
        "Unsupported SL_OTA_DEMO_VERSION='${SL_OTA_DEMO_VERSION}'. Use 1.1.6, 1.1.7, or 1.1.8.")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(smart_light_project VERSION "${SL_OTA_DEMO_VERSION}")
