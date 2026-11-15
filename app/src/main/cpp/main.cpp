
#include <android/log.h>
#include <android_native_app_glue.h>
#include <vulkan/vulkan.h>

#define LOG_TAG "FH_PORT_LAB"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

static void handle_cmd(android_app* app, int32_t cmd) {
    switch (cmd) {
        case APP_CMD_INIT_WINDOW:
            LOGI("Native window initialized");
            break;

        case APP_CMD_TERM_WINDOW:
            LOGI("Native window released");
            break;

        default:
            break;
    }
}

void android_main(android_app* app) {
    app->onAppCmd = handle_cmd;

    LOGI("FH Android Port Lab started");
    LOGI("ARM64 native runtime initialized");
    LOGI("Vulkan headers loaded");

    while (true) {
        int events;
        android_poll_source* source = nullptr;

        int result = ALooper_pollOnce(
            -1,
            nullptr,
            &events,
            reinterpret_cast<void**>(&source)
        );

        if (result >= 0 && source != nullptr) {
            source->process(app, source);
        }

        if (app->destroyRequested) {
            break;
        }
    }

    LOGI("Native application stopped");
}
