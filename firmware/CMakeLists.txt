# Moonboy firmware (ESP32-C6). Build with ESP-IDF 5.5.x:  idf.py build
cmake_minimum_required(VERSION 3.16)
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/components")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(moonboy_fw)
