# For more information about build system see
# https://docs.espressif.com/projects/esp-idf/en/latest/api-guides/build-system.html
# The following five lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

# Versión del firmware: un entero. La OTA la compara con version.txt del servidor; subirla en cada versión publicada
set(PROJECT_VER "7")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(template-app)