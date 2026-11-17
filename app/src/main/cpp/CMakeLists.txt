cmake_minimum_required(VERSION 3.22.1)

project(FHAndroidPortLab LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(NATIVE_APP_GLUE_DIR
    "${CMAKE_ANDROID_NDK}/sources/android/native_app_glue"
)

# 原有 NativeActivity Vulkan 渲染库
add_library(
    fh_port
    SHARED
    main.cpp
    "${NATIVE_APP_GLUE_DIR}/android_native_app_glue.c"
)

target_include_directories(
    fh_port
    PRIVATE
    "${NATIVE_APP_GLUE_DIR}"
)

target_link_libraries(
    fh_port
    android
    log
    vulkan
)

# 独立 Vulkan 设备检测 JNI 库
add_library(
    fh_vulkan_probe
    SHARED
    vulkan_probe.cpp
)

target_link_libraries(
    fh_vulkan_probe
    log
    vulkan
)
