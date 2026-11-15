
cmake_minimum_required(VERSION 3.22.1)

project(FHAndroidPortLab LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(
    fh_port
    SHARED
    main.cpp
)

find_library(
    android-lib
    android
)

find_library(
    log-lib
    log
)

find_library(
    vulkan-lib
    vulkan
)

target_link_libraries(
    fh_port
    ${android-lib}
    ${log-lib}
    ${vulkan-lib}
)
