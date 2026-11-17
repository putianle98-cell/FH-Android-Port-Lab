
#include <jni.h>
#include <vulkan/vulkan.h>

#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

static std::string versionString(uint32_t version) {
    std::ostringstream out;
    out << VK_VERSION_MAJOR(version) << "."
        << VK_VERSION_MINOR(version) << "."
        << VK_VERSION_PATCH(version);
    return out.str();
}

static std::string deviceTypeString(VkPhysicalDeviceType type) {
    switch (type) {
        case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
            return "Integrated GPU";
        case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
            return "Discrete GPU";
        case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
            return "Virtual GPU";
        case VK_PHYSICAL_DEVICE_TYPE_CPU:
            return "CPU Vulkan device";
        default:
            return "Other / Unknown";
    }
}

static std::string memoryFlags(VkMemoryPropertyFlags flags) {
    std::string result;

    if (flags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)
        result += "DEVICE_LOCAL ";

    if (flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)
        result += "HOST_VISIBLE ";

    if (flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)
        result += "HOST_COHERENT ";

    if (flags & VK_MEMORY_PROPERTY_HOST_CACHED_BIT)
        result += "HOST_CACHED ";

    if (flags & VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT)
        result += "LAZILY_ALLOCATED ";

    if (result.empty())
        result = "NONE";

    return result;
}

static std::string formatSupport(
    VkPhysicalDevice gpu,
    VkFormat format
) {
    VkFormatProperties properties{};
    vkGetPhysicalDeviceFormatProperties(
        gpu, format, &properties
    );

    VkFormatFeatureFlags flags =
        properties.optimalTilingFeatures;

    std::string result;

    if (flags & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT)
        result += "SAMPLED_IMAGE ";

    if (flags & VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT)
        result += "STORAGE_IMAGE ";

    if (flags & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT)
        result += "COLOR_ATTACHMENT ";

    if (flags & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)
        result += "DEPTH_STENCIL ";

    if (flags & VK_FORMAT_FEATURE_BLIT_SRC_BIT)
        result += "BLIT_SRC ";

    if (flags & VK_FORMAT_FEATURE_BLIT_DST_BIT)
        result += "BLIT_DST ";

    if (result.empty())
        result = "No reported optimal-tiling features";

    return result;
}

static std::string collectVulkanInfo() {
    std::ostringstream out;

    VkApplicationInfo appInfo{
        VK_STRUCTURE_TYPE_APPLICATION_INFO
    };

    appInfo.pApplicationName = "FH Android Port Lab";
    appInfo.applicationVersion = 1;
    appInfo.pEngineName = "FH Device Probe";
    appInfo.engineVersion = 1;
    appInfo.apiVersion = VK_API_VERSION_1_0;

    VkInstanceCreateInfo createInfo{
        VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO
    };

    createInfo.pApplicationInfo = &appInfo;

    VkInstance instance = VK_NULL_HANDLE;

    VkResult result = vkCreateInstance(
        &createInfo,
        nullptr,
        &instance
    );

    if (result != VK_SUCCESS) {
        out << "Vulkan instance creation failed: "
            << result << "\n";

        out << "The Vulkan loader or driver may be unavailable.";
        return out.str();
    }

    uint32_t gpuCount = 0;

    result = vkEnumeratePhysicalDevices(
        instance,
        &gpuCount,
        nullptr
    );

    if (result != VK_SUCCESS || gpuCount == 0) {
        out << "No Vulkan physical device found.";

        vkDestroyInstance(instance, nullptr);
        return out.str();
    }

    std::vector<VkPhysicalDevice> devices(gpuCount);

    result = vkEnumeratePhysicalDevices(
        instance,
        &gpuCount,
        devices.data()
    );

    if (result != VK_SUCCESS) {
        out << "Physical device enumeration failed: "
            << result;

        vkDestroyInstance(instance, nullptr);
        return out.str();
    }

    out << "Vulkan physical devices: "
        << gpuCount << "\n";

    for (uint32_t deviceIndex = 0;
         deviceIndex < gpuCount;
         ++deviceIndex) {

        VkPhysicalDevice gpu = devices[deviceIndex];

        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(
            gpu,
            &properties
        );

        VkPhysicalDeviceFeatures features{};
        vkGetPhysicalDeviceFeatures(
            gpu,
            &features
        );

        VkPhysicalDeviceMemoryProperties memory{};
        vkGetPhysicalDeviceMemoryProperties(
            gpu,
            &memory
        );

        out << "\n================================\n";
        out << "GPU #" << deviceIndex + 1 << "\n";
        out << "================================\n";

        out << "Name: "
            << properties.deviceName << "\n";

        out << "Vendor ID: 0x"
            << std::hex << properties.vendorID << "\n";

        out << "Device ID: 0x"
            << properties.deviceID << "\n";

        out << std::dec;

        out << "Device type: "
            << deviceTypeString(properties.deviceType)
            << "\n";

        out << "Vulkan API: "
            << versionString(properties.apiVersion)
            << "\n";

        out << "Driver version (raw): 0x"
            << std::hex << properties.driverVersion
            << std::dec << "\n";

        out << "Max 2D image dimension: "
            << properties.limits.maxImageDimension2D
            << "\n";

        out << "Max uniform buffer range: "
            << properties.limits.maxUniformBufferRange
            << " bytes\n";

        out << "Max push constants: "
            << properties.limits.maxPushConstantsSize
            << " bytes\n";

        out << "\n[GPU FEATURES]\n";

        out << "Geometry shader: "
            << (features.geometryShader ? "YES" : "NO")
            << "\n";

        out << "Tessellation shader: "
            << (features.tessellationShader ? "YES" : "NO")
            << "\n";

        out << "Compute shader: YES (Vulkan core)\n";

        out << "Sampler anisotropy: "
            << (features.samplerAnisotropy ? "YES" : "NO")
            << "\n";

        out << "Multi viewport: "
            << (features.multiViewport ? "YES" : "NO")
            << "\n";

        out << "Shader int64: "
            << (features.shaderInt64 ? "YES" : "NO")
            << "\n";

        out << "Shader float64: "
            << (features.shaderFloat64 ? "YES" : "NO")
            << "\n";

        out << "Texture compression BC: "
            << (features.textureCompressionBC ? "YES" : "NO")
            << "\n";

        out << "Texture compression ETC2: "
            << (features.textureCompressionETC2 ? "YES" : "NO")
            << "\n";

        out << "Texture compression ASTC LDR: "
            << (features.textureCompressionASTC_LDR ? "YES" : "NO")
            << "\n";

        out << "\n[QUEUE FAMILIES]\n";

        uint32_t queueCount = 0;

        vkGetPhysicalDeviceQueueFamilyProperties(
            gpu,
            &queueCount,
            nullptr
        );

        std::vector<VkQueueFamilyProperties> queues(
            queueCount
        );

        vkGetPhysicalDeviceQueueFamilyProperties(
            gpu,
            &queueCount,
            queues.data()
        );

        for (uint32_t i = 0; i < queueCount; ++i) {
            out << "Queue #" << i
                << ": count=" << queues[i].queueCount
                << " graphics="
                << ((queues[i].queueFlags &
                     VK_QUEUE_GRAPHICS_BIT) ? "YES" : "NO")
                << " compute="
                << ((queues[i].queueFlags &
                     VK_QUEUE_COMPUTE_BIT) ? "YES" : "NO")
                << " transfer="
                << ((queues[i].queueFlags &
                     VK_QUEUE_TRANSFER_BIT) ? "YES" : "NO")
                << "\n";
        }

        out << "\n[MEMORY HEAPS]\n";

        uint64_t deviceLocalBytes = 0;

        for (uint32_t i = 0;
             i < memory.memoryHeapCount;
             ++i) {

            const VkMemoryHeap& heap = memory.memoryHeaps[i];

            double mb =
                static_cast<double>(heap.size) /
                (1024.0 * 1024.0);

            out << "Heap #" << i
                << ": " << std::fixed
                << std::setprecision(2)
                << mb << " MB ";

            if (heap.flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) {
                out << "[DEVICE_LOCAL]";
                deviceLocalBytes += heap.size;
            }

            out << "\n";
        }

        out << "Total device-local heap: "
            << std::fixed << std::setprecision(2)
            << (static_cast<double>(deviceLocalBytes) /
                (1024.0 * 1024.0))
            << " MB\n";

        out << "\n[MEMORY TYPES]\n";

        for (uint32_t i = 0;
             i < memory.memoryTypeCount;
             ++i) {

            out << "Type #" << i
                << ": heap="
                << memory.memoryTypes[i].heapIndex
                << " flags="
                << memoryFlags(
                    memory.memoryTypes[i].propertyFlags
                )
                << "\n";
        }

        out << "\n[IMPORTANT FORMATS]\n";

        out << "RGBA8: "
            << formatSupport(
                gpu,
                VK_FORMAT_R8G8B8A8_UNORM
            ) << "\n";

        out << "D32: "
            << formatSupport(
                gpu,
                VK_FORMAT_D32_SFLOAT
            ) << "\n";

        out << "D24S8: "
            << formatSupport(
                gpu,
                VK_FORMAT_D24_UNORM_S8_UINT
            ) << "\n";

        out << "BC1: "
            << formatSupport(
                gpu,
                VK_FORMAT_BC1_RGBA_UNORM_BLOCK
            ) << "\n";

        out << "ASTC 4x4: "
            << formatSupport(
                gpu,
                VK_FORMAT_ASTC_4x4_UNORM_BLOCK
            ) << "\n";

        out << "\n[DEVICE EXTENSIONS]\n";

        uint32_t extensionCount = 0;

        VkResult extResult =
            vkEnumerateDeviceExtensionProperties(
                gpu,
                nullptr,
                &extensionCount,
                nullptr
            );

        if (extResult == VK_SUCCESS) {
            std::vector<VkExtensionProperties> extensions(
                extensionCount
            );

            extResult = vkEnumerateDeviceExtensionProperties(
                gpu,
                nullptr,
                &extensionCount,
                extensions.data()
            );

            if (extResult == VK_SUCCESS) {
                out << "Extension count: "
                    << extensionCount << "\n";

                for (const auto& extension : extensions) {
                    out << "- "
                        << extension.extensionName
                        << "\n";
                }
            } else {
                out << "Extension enumeration failed: "
                    << extResult << "\n";
            }
        } else {
            out << "Extension enumeration failed: "
                << extResult << "\n";
        }
    }

    vkDestroyInstance(instance, nullptr);

    out << "\n================================\n";
    out << "Vulkan probe completed.\n";
    out << "Surface and swapchain support were not tested.\n";
    out << "Driver compatibility with FH4 is not confirmed.\n";

    return out.str();
}

extern "C"
JNIEXPORT jstring JNICALL
Java_com_fhport_lab_launcher_MainLauncherActivity_nativeCollectVulkanInfo(
    JNIEnv* env,
    jobject
) {
    std::string result;

    try {
        result = collectVulkanInfo();
    } catch (...) {
        result = "Unexpected native Vulkan probe error.";
    }

    return env->NewStringUTF(result.c_str());
}
