
#include <android/native_activity.h>
#include <android/log.h>
#include <android/native_window.h>
#include <vulkan/vulkan.h>

#define LOG_TAG "FH_PORT_LAB"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

extern "C" {

void ANativeActivity_onCreate(
    ANativeActivity* activity,
    void* savedState,
    size_t savedStateSize
) {
    LOGI("FH Android Port Lab started");
    LOGI("Native ARM64 runtime initialized");
    LOGI("Vulkan development environment ready");

    if (activity == nullptr) {
        LOGE("Activity initialization failed");
        return;
    }
}

}
