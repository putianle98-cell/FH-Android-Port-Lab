cmake_minimum_required(VERSION 3.22.1)

project(FHAndroidPortLab LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(NATIVE_APP_GLUE_DIR
    "${CMAKE_ANDROID_NDK}/sources/android/native_app_glue"
)

add_library(
    android_native_app_glue
    STATIC
    "${NATIVE_APP_GLUE_DIR}/android_native_app_glue.c"
)

target_include_directories(
    android_native_app_glue
    PUBLIC
    "${NATIVE_APP_GLUE_DIR}"
)

add_library(
    fh_port
    SHARED
    main.cpp
)

target_link_libraries(
    fh_port
    android_native_app_glue
    android
    log
    vulkan
)
