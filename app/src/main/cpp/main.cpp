#include <android/native_activity.h>
#include <android/log.h>
#include <vulkan/vulkan.h>

#define LOG_TAG "FH_PORT_LAB"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

void android_main(struct android_app* app);

extern "C" void ANativeActivity_onCreate(
    ANativeActivity* activity,
    void* savedState,
    size_t savedStateSize
) {
    LOGI("FH Android Port Lab initialized");
    LOGI("Native ARM64 runtime ready");
    LOGI("Vulkan headers available");
}
