
#include <android/log.h>
#include <android_native_app_glue.h>
#include <android/asset_manager.h>

#include <vulkan/vulkan.h>
#include <vulkan/vulkan_android.h>

#include <vector>
#include <cstring>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <chrono>
#define LOG_TAG "FH_PORT_LAB"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

struct Vertex {
    float position[3];
    float color[3];
};

struct PushConstants {
    float mvp[16];
};

static const Vertex cubeVertices[] = {
    {{-1,-1,-1}, {1,0,0}},
    {{ 1,-1,-1}, {0,1,0}},
    {{ 1, 1,-1}, {0,0,1}},
    {{-1, 1,-1}, {1,1,0}},
    {{-1,-1, 1}, {1,0,1}},
    {{ 1,-1, 1}, {0,1,1}},
    {{ 1, 1, 1}, {1,1,1}},
    {{-1, 1, 1}, {0.3f,0.7f,1}}
};

static const uint16_t cubeIndices[] = {
    0,1,2, 2,3,0,
    4,6,5, 6,4,7,
    0,4,5, 5,1,0,
    3,2,6, 6,7,3,
    1,5,6, 6,2,1,
    0,3,7, 7,4,0
};

struct VulkanRenderer {
    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkPhysicalDevice gpu = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;

    VkQueue queue = VK_NULL_HANDLE;
    uint32_t queueFamily = 0;

    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkExtent2D extent{};

    std::vector<VkImage> images;
    std::vector<VkImageView> views;
    std::vector<VkFramebuffer> framebuffers;

    // Depth buffer resources
    VkImage depthImage = VK_NULL_HANDLE;
    VkDeviceMemory depthMemory = VK_NULL_HANDLE;
    VkImageView depthView = VK_NULL_HANDLE;

    VkFormat depthFormat = VK_FORMAT_UNDEFINED;

    VkRenderPass renderPass = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
    VkPipeline graphicsPipeline = VK_NULL_HANDLE;

    VkBuffer vertexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory vertexMemory = VK_NULL_HANDLE;

    VkBuffer indexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory indexMemory = VK_NULL_HANDLE;

    VkShaderModule vertexShader = VK_NULL_HANDLE;
    VkShaderModule fragmentShader = VK_NULL_HANDLE;

    AAssetManager* assetManager = nullptr;
    VkCommandPool commandPool = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> commands;

    VkSemaphore imageAvailable = VK_NULL_HANDLE;
    VkSemaphore renderFinished = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;

    bool ready = false;
    std::chrono::steady_clock::time_point startTime;

    VkFormat findDepthFormat() {
    VkFormat candidates[] = {
        VK_FORMAT_D32_SFLOAT,
        VK_FORMAT_D24_UNORM_S8_UINT,
        VK_FORMAT_D16_UNORM
    };

    for (VkFormat format : candidates) {
        VkFormatProperties properties{};

        vkGetPhysicalDeviceFormatProperties(
            gpu,
            format,
            &properties
        );

        if (properties.optimalTilingFeatures &
            VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
            return format;
        }
    }

    return VK_FORMAT_UNDEFINED;
    }

    bool createDepthResources() {
    depthFormat = findDepthFormat();

    if (depthFormat == VK_FORMAT_UNDEFINED) {
        LOGE("No supported depth format");
        return false;
    }

    VkImageCreateInfo imageInfo{
        VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO
    };

    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent = {
        extent.width,
        extent.height,
        1
    };
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.format = depthFormat;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage =
        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateImage(
        device, &imageInfo, nullptr, &depthImage
    ) != VK_SUCCESS) {
        LOGE("Depth image creation failed");
        return false;
    }

    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(
        device, depthImage, &requirements
    );

    VkMemoryAllocateInfo allocation{
        VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO
    };

    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = findMemoryType(
        requirements.memoryTypeBits,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT
    );

    if (vkAllocateMemory(
        device, &allocation, nullptr, &depthMemory
    ) != VK_SUCCESS) {
        LOGE("Depth memory allocation failed");
        return false;
    }

    vkBindImageMemory(
        device, depthImage, depthMemory, 0
    );

    VkImageViewCreateInfo viewInfo{
        VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO
    };

    viewInfo.image = depthImage;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = depthFormat;
    viewInfo.subresourceRange.aspectMask =
        VK_IMAGE_ASPECT_DEPTH_BIT;
    viewInfo.subresourceRange.baseMipLevel = 0;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount = 1;

    if (vkCreateImageView(
        device, &viewInfo, nullptr, &depthView
    ) != VK_SUCCESS) {
        LOGE("Depth image view creation failed");
        return false;
    }

    return true;
    }

        uint32_t findMemoryType(
        uint32_t typeFilter,
        VkMemoryPropertyFlags properties
    ) {
        VkPhysicalDeviceMemoryProperties memoryProperties{};

        vkGetPhysicalDeviceMemoryProperties(
            gpu,
            &memoryProperties
        );

        for (uint32_t i = 0;
             i < memoryProperties.memoryTypeCount;
             i++) {

            if ((typeFilter & (1u << i)) &&
                (memoryProperties.memoryTypes[i].propertyFlags
                    & properties) == properties) {
                return i;
            }
        }

        LOGE("Suitable GPU memory type not found");
        return UINT32_MAX;
    }

    bool createBuffer(
        VkDeviceSize size,
        VkBufferUsageFlags usage,
        VkMemoryPropertyFlags properties,
        VkBuffer& buffer,
        VkDeviceMemory& memory
    ) {
        VkBufferCreateInfo bufferInfo{
            VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO
        };

        bufferInfo.size = size;
        bufferInfo.usage = usage;
        bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

        if (vkCreateBuffer(
                device,
                &bufferInfo,
                nullptr,
                &buffer
            ) != VK_SUCCESS) {
            LOGE("Buffer creation failed");
            return false;
        }

        VkMemoryRequirements requirements{};

        vkGetBufferMemoryRequirements(
            device,
            buffer,
            &requirements
        );

        uint32_t memoryType = findMemoryType(
            requirements.memoryTypeBits,
            properties
        );

        if (memoryType == UINT32_MAX) {
            vkDestroyBuffer(device, buffer, nullptr);
            buffer = VK_NULL_HANDLE;
            return false;
        }

        VkMemoryAllocateInfo allocInfo{
            VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO
        };

        allocInfo.allocationSize = requirements.size;
        allocInfo.memoryTypeIndex = memoryType;

        if (vkAllocateMemory(
                device,
                &allocInfo,
                nullptr,
                &memory
            ) != VK_SUCCESS) {
            LOGE("Buffer memory allocation failed");
            vkDestroyBuffer(device, buffer, nullptr);
            buffer = VK_NULL_HANDLE;
            return false;
        }

        if (vkBindBufferMemory(
                device,
                buffer,
                memory,
                0
            ) != VK_SUCCESS) {
            LOGE("Buffer memory binding failed");
            vkFreeMemory(device, memory, nullptr);
            vkDestroyBuffer(device, buffer, nullptr);
            memory = VK_NULL_HANDLE;
            buffer = VK_NULL_HANDLE;
            return false;
        }

        return true;
    }

    bool createCubeBuffers() {
        VkDeviceSize vertexSize = sizeof(cubeVertices);
        VkDeviceSize indexSize = sizeof(cubeIndices);

        if (!createBuffer(
                vertexSize,
                VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                vertexBuffer,
                vertexMemory)) {
            return false;
        }

        void* vertexData = nullptr;

        if (vkMapMemory(
                device, vertexMemory, 0,
                vertexSize, 0, &vertexData) != VK_SUCCESS) {
            LOGE("Vertex buffer mapping failed");
            return false;
        }

        memcpy(vertexData, cubeVertices, sizeof(cubeVertices));
        vkUnmapMemory(device, vertexMemory);

        if (!createBuffer(
                indexSize,
                VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                indexBuffer,
                indexMemory)) {
            return false;
        }

        void* indexData = nullptr;

        if (vkMapMemory(
                device, indexMemory, 0,
                indexSize, 0, &indexData) != VK_SUCCESS) {
            LOGE("Index buffer mapping failed");
            return false;
        }

        memcpy(indexData, cubeIndices, sizeof(cubeIndices));
        vkUnmapMemory(device, indexMemory);

        LOGI("Cube vertex and index buffers created");
        return true;
    }

    std::vector<uint32_t> loadShader(const char* filename) {
        std::vector<uint32_t> code;

        if (assetManager == nullptr) {
            LOGE("Asset manager is null");
            return code;
        }

        AAsset* asset = AAssetManager_open(
            assetManager,
            filename,
            AASSET_MODE_BUFFER
        );

        if (asset == nullptr) {
            LOGE("Shader asset not found: %s", filename);
            return code;
        }

        off_t length = AAsset_getLength(asset);

        if (length <= 0 || length % 4 != 0) {
            LOGE("Invalid shader size: %s", filename);
            AAsset_close(asset);
            return code;
        }

        code.resize(static_cast<size_t>(length) / 4);

        int64_t bytesRead = AAsset_read(
            asset,
            code.data(),
            static_cast<size_t>(length)
        );

        AAsset_close(asset);

        if (bytesRead != length) {
            LOGE("Shader read failed: %s", filename);
            code.clear();
        }

        return code;
    }

    VkShaderModule createShaderModule(
        const std::vector<uint32_t>& code
    ) {
        if (code.empty()) {
            LOGE("Shader code is empty");
            return VK_NULL_HANDLE;
        }

        VkShaderModuleCreateInfo info{
            VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO
        };

        info.codeSize = code.size() * sizeof(uint32_t);
        info.pCode = code.data();

        VkShaderModule shader = VK_NULL_HANDLE;

        if (vkCreateShaderModule(
                device,
                &info,
                nullptr,
                &shader
            ) != VK_SUCCESS) {
            LOGE("Shader module creation failed");
            return VK_NULL_HANDLE;
        }

        return shader;
    }

        bool createPipelineLayout() {
        VkPushConstantRange pushRange{};
        pushRange.stageFlags =
            VK_SHADER_STAGE_VERTEX_BIT;
        pushRange.offset = 0;
        pushRange.size = sizeof(PushConstants);

        VkPipelineLayoutCreateInfo layoutInfo{
            VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO
        };

        layoutInfo.pushConstantRangeCount = 1;
        layoutInfo.pPushConstantRanges = &pushRange;

        if (vkCreatePipelineLayout(
                device,
                &layoutInfo,
                nullptr,
                &pipelineLayout
            ) != VK_SUCCESS) {
            LOGE("Pipeline layout creation failed");
            return false;
        }

        LOGI("Pipeline layout created");
        return true;
        }

     bool createGraphicsPipeline() {
        VkPipelineShaderStageCreateInfo stages[2]{};

        stages[0].sType =
            VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = vertexShader;
        stages[0].pName = "main";

        stages[1].sType =
            VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = fragmentShader;
        stages[1].pName = "main";

        VkVertexInputBindingDescription binding{};
        binding.binding = 0;
        binding.stride = sizeof(Vertex);
        binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

        VkVertexInputAttributeDescription attributes[2]{};

        attributes[0].location = 0;
        attributes[0].binding = 0;
        attributes[0].format = VK_FORMAT_R32G32B32_SFLOAT;
        attributes[0].offset = offsetof(Vertex, position);

        attributes[1].location = 1;
        attributes[1].binding = 0;
        attributes[1].format = VK_FORMAT_R32G32B32_SFLOAT;
        attributes[1].offset = offsetof(Vertex, color);

        VkPipelineVertexInputStateCreateInfo vertexInput{
            VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO
        };
        vertexInput.vertexBindingDescriptionCount = 1;
        vertexInput.pVertexBindingDescriptions = &binding;
        vertexInput.vertexAttributeDescriptionCount = 2;
        vertexInput.pVertexAttributeDescriptions = attributes;

        VkPipelineInputAssemblyStateCreateInfo assembly{
            VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO
        };
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

        VkViewport viewport{};
        viewport.width = static_cast<float>(extent.width);
        viewport.height = static_cast<float>(extent.height);
        viewport.maxDepth = 1.0f;

        VkRect2D scissor{};
        scissor.extent = extent;

        VkPipelineViewportStateCreateInfo viewportState{
            VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO
        };
        viewportState.viewportCount = 1;
        viewportState.pViewports = &viewport;
        viewportState.scissorCount = 1;
        viewportState.pScissors = &scissor;

        VkPipelineRasterizationStateCreateInfo raster{
            VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO
        };
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.cullMode = VK_CULL_MODE_NONE;
        raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        raster.lineWidth = 1.0f;

        VkPipelineMultisampleStateCreateInfo multisample{
            VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO
        };
        multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineColorBlendAttachmentState blendAttachment{};
        blendAttachment.colorWriteMask =
            VK_COLOR_COMPONENT_R_BIT |
            VK_COLOR_COMPONENT_G_BIT |
            VK_COLOR_COMPONENT_B_BIT |
            VK_COLOR_COMPONENT_A_BIT;

        VkPipelineDepthStencilStateCreateInfo depthStencil{
    VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO
};

depthStencil.depthTestEnable = VK_TRUE;
depthStencil.depthWriteEnable = VK_TRUE;
depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;
depthStencil.depthBoundsTestEnable = VK_FALSE;
depthStencil.stencilTestEnable = VK_FALSE;
         
        VkPipelineColorBlendStateCreateInfo blend{
            VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO
        };
        blend.attachmentCount = 1;
        blend.pAttachments = &blendAttachment;

        VkGraphicsPipelineCreateInfo pipelineInfo{
            VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO
        };
        pipelineInfo.stageCount = 2;
        pipelineInfo.pStages = stages;
        pipelineInfo.pVertexInputState = &vertexInput;
        pipelineInfo.pInputAssemblyState = &assembly;
        pipelineInfo.pViewportState = &viewportState;
        pipelineInfo.pRasterizationState = &raster;
        pipelineInfo.pMultisampleState = &multisample;
        pipelineInfo.pColorBlendState = &blend;
        pipelineInfo.pDepthStencilState = &depthStencil;
        pipelineInfo.layout = pipelineLayout;
        pipelineInfo.renderPass = renderPass;
        pipelineInfo.subpass = 0;

        if (vkCreateGraphicsPipelines(
                device,
                VK_NULL_HANDLE,
                1,
                &pipelineInfo,
                nullptr,
                &graphicsPipeline
            ) != VK_SUCCESS) {
            LOGE("Graphics pipeline creation failed");
            return false;
        }

        LOGI("Graphics pipeline created");
        return true;
     }

         void buildMVP(float angle, PushConstants& pc) {
        const float c = cosf(angle);
        const float s = sinf(angle);

        const float aspect =
            static_cast<float>(extent.width) /
            static_cast<float>(extent.height);

        const float f = 1.0f / tanf(45.0f * 3.14159265f / 360.0f);
        const float nearPlane = 0.1f;
        const float farPlane = 100.0f;

        float model[16] = {
             c,    0,   -s, 0,
             s*0.5f, 0.8660254f, c*0.5f, 0,
             s*0.8660254f, -0.5f, c*0.8660254f, 0,
             0,    0,    0, 1
        };

        float view[16] = {
            1,0,0,0,
            0,1,0,0,
            0,0,1,0,
            0,0,-5,1
        };

        float projection[16] = {
            f / aspect, 0, 0, 0,
            0, -f, 0, 0,
            0, 0, farPlane / (nearPlane - farPlane), -1,
            0, 0, (nearPlane * farPlane) /
                  (nearPlane - farPlane), 0
        };

        float temp[16]{};
        float result[16]{};

        auto multiply = [](const float* a, const float* b, float* out) {
            for (int col = 0; col < 4; col++) {
                for (int row = 0; row < 4; row++) {
                    out[col * 4 + row] = 0;

                    for (int k = 0; k < 4; k++) {
                        out[col * 4 + row] +=
                            a[k * 4 + row] * b[col * 4 + k];
                    }
                }
            }
        };

        multiply(view, model, temp);
        multiply(projection, temp, result);

        memcpy(pc.mvp, result, sizeof(result));
         }

     bool initialize(ANativeWindow* window) {
         ready = false;
        VkApplicationInfo appInfo{
            VK_STRUCTURE_TYPE_APPLICATION_INFO
        };
        appInfo.pApplicationName = "FH Android Port Lab";
        appInfo.apiVersion = VK_API_VERSION_1_0;

        const char* extensions[] = {
            VK_KHR_SURFACE_EXTENSION_NAME,
            VK_KHR_ANDROID_SURFACE_EXTENSION_NAME
        };

        VkInstanceCreateInfo instanceInfo{
            VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO
        };
        instanceInfo.pApplicationInfo = &appInfo;
        instanceInfo.enabledExtensionCount = 2;
        instanceInfo.ppEnabledExtensionNames = extensions;

        if (vkCreateInstance(&instanceInfo, nullptr, &instance) != VK_SUCCESS) {
            LOGE("Vulkan instance creation failed");
            return false;
        }

        VkAndroidSurfaceCreateInfoKHR surfaceInfo{
            VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR
        };
        surfaceInfo.window = window;

        if (vkCreateAndroidSurfaceKHR(
                instance, &surfaceInfo, nullptr, &surface) != VK_SUCCESS) {
            LOGE("Android surface creation failed");
            return false;
        }

        uint32_t count = 0;
        vkEnumeratePhysicalDevices(instance, &count, nullptr);

        if (count == 0) {
            LOGE("No Vulkan GPU found");
            return false;
        }

        std::vector<VkPhysicalDevice> devices(count);
        vkEnumeratePhysicalDevices(instance, &count, devices.data());

        for (auto candidate : devices) {
            uint32_t familyCount = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(
                candidate, &familyCount, nullptr);

            std::vector<VkQueueFamilyProperties> families(familyCount);
            vkGetPhysicalDeviceQueueFamilyProperties(
                candidate, &familyCount, families.data());

            for (uint32_t i = 0; i < familyCount; i++) {
                VkBool32 present = VK_FALSE;
                vkGetPhysicalDeviceSurfaceSupportKHR(
                    candidate, i, surface, &present);

                if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && present) {
                    gpu = candidate;
                    queueFamily = i;
                    break;
                }
            }

            if (gpu != VK_NULL_HANDLE) break;
        }

        if (gpu == VK_NULL_HANDLE) {
            LOGE("No compatible graphics queue");
            return false;
        }

        float priority = 1.0f;

        VkDeviceQueueCreateInfo queueInfo{
            VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO
        };
        queueInfo.queueFamilyIndex = queueFamily;
        queueInfo.queueCount = 1;
        queueInfo.pQueuePriorities = &priority;

        const char* deviceExtensions[] = {
            VK_KHR_SWAPCHAIN_EXTENSION_NAME
        };

        VkDeviceCreateInfo deviceInfo{
            VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO
        };
        deviceInfo.queueCreateInfoCount = 1;
        deviceInfo.pQueueCreateInfos = &queueInfo;
        deviceInfo.enabledExtensionCount = 1;
        deviceInfo.ppEnabledExtensionNames = deviceExtensions;

        if (vkCreateDevice(gpu, &deviceInfo, nullptr, &device) != VK_SUCCESS) {
            LOGE("Vulkan device creation failed");
            return false;
        }

        vkGetDeviceQueue(device, queueFamily, 0, &queue);
                auto vertexCode = loadShader("shaders/cube.vert.spv");
        auto fragmentCode = loadShader("shaders/cube.frag.spv");

        if (vertexCode.empty() || fragmentCode.empty()) {
            LOGE("Failed to load SPIR-V shaders");
            return false;
        }

        vertexShader = createShaderModule(vertexCode);
        fragmentShader = createShaderModule(fragmentCode);

        if (vertexShader == VK_NULL_HANDLE ||
            fragmentShader == VK_NULL_HANDLE) {
            LOGE("Failed to create shader modules");
            return false;
        }

        LOGI("SPIR-V shaders loaded successfully");

        VkSurfaceCapabilitiesKHR caps{};
        vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
            gpu, surface, &caps);

        uint32_t formatCount = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(
            gpu, surface, &formatCount, nullptr);

        if (formatCount == 0) {
            LOGE("No surface formats");
            return false;
        }

        std::vector<VkSurfaceFormatKHR> formats(formatCount);
        vkGetPhysicalDeviceSurfaceFormatsKHR(
            gpu, surface, &formatCount, formats.data());

        VkSurfaceFormatKHR selected = formats[0];

        for (const auto& f : formats) {
            if (f.format == VK_FORMAT_B8G8R8A8_UNORM) {
                selected = f;
                break;
            }
        }

        format = selected.format;

        if (caps.currentExtent.width != UINT32_MAX) {
            extent = caps.currentExtent;
        } else {
            extent.width = std::clamp(
                static_cast<uint32_t>(ANativeWindow_getWidth(window)),
                caps.minImageExtent.width,
                caps.maxImageExtent.width
            );

            extent.height = std::clamp(
                static_cast<uint32_t>(ANativeWindow_getHeight(window)),
                caps.minImageExtent.height,
                caps.maxImageExtent.height
            );
        }

        uint32_t imageCount = caps.minImageCount + 1;

        if (caps.maxImageCount > 0 && imageCount > caps.maxImageCount) {
            imageCount = caps.maxImageCount;
        }

        VkSwapchainCreateInfoKHR swapInfo{
            VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR
        };
        swapInfo.surface = surface;
        swapInfo.minImageCount = imageCount;
        swapInfo.imageFormat = format;
        swapInfo.imageColorSpace = selected.colorSpace;
        swapInfo.imageExtent = extent;
        swapInfo.imageArrayLayers = 1;
        swapInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        swapInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        swapInfo.preTransform = caps.currentTransform;
        swapInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        swapInfo.presentMode = VK_PRESENT_MODE_FIFO_KHR;
        swapInfo.clipped = VK_TRUE;

        if (vkCreateSwapchainKHR(
                device, &swapInfo, nullptr, &swapchain) != VK_SUCCESS) {
            LOGE("Swapchain creation failed");
            return false;
        }

        vkGetSwapchainImagesKHR(device, swapchain, &imageCount, nullptr);
        images.resize(imageCount);
        vkGetSwapchainImagesKHR(
            device, swapchain, &imageCount, images.data());

        views.resize(imageCount);
        framebuffers.resize(imageCount);
         for (uint32_t i = 0; i < imageCount; i++) {
    VkImageViewCreateInfo viewInfo{
        VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO
    };

    viewInfo.image = images[i];
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = format;

    viewInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
    viewInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
    viewInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
    viewInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;

    viewInfo.subresourceRange.aspectMask =
        VK_IMAGE_ASPECT_COLOR_BIT;
    viewInfo.subresourceRange.baseMipLevel = 0;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount = 1;

    if (vkCreateImageView(
            device,
            &viewInfo,
            nullptr,
            &views[i]) != VK_SUCCESS) {
        LOGE("Image view creation failed");
        return false;
    }
}

if (!createDepthResources()) {
    LOGE("Depth resources creation failed");
    return false;
}
         
LOGI("Swapchain image views created");

        VkAttachmentDescription attachments[2]{};

// Color attachment
attachments[0].format = format;
attachments[0].samples = VK_SAMPLE_COUNT_1_BIT;
attachments[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
attachments[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
attachments[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
attachments[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
attachments[0].finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

// Depth attachment
attachments[1].format = depthFormat;
attachments[1].samples = VK_SAMPLE_COUNT_1_BIT;
attachments[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
attachments[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
attachments[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
attachments[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
attachments[1].finalLayout =
    VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

VkAttachmentReference colorReference{};
colorReference.attachment = 0;
colorReference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

VkAttachmentReference depthReference{};
depthReference.attachment = 1;
depthReference.layout =
    VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

VkSubpassDescription subpass{};
subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
subpass.colorAttachmentCount = 1;
subpass.pColorAttachments = &colorReference;
subpass.pDepthStencilAttachment = &depthReference;

VkRenderPassCreateInfo renderInfo{
    VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO
};
renderInfo.attachmentCount = 2;
renderInfo.pAttachments = attachments;
renderInfo.subpassCount = 1;
renderInfo.pSubpasses = &subpass;

if (vkCreateRenderPass(
        device, &renderInfo, nullptr, &renderPass) != VK_SUCCESS) {
    LOGE("Render pass creation failed");
    return false;
}
         
        if (!createCubeBuffers()) {
            LOGE("Cube buffer initialization failed");
            return false;
        }

        if (!createPipelineLayout()) {
            LOGE("Pipeline layout initialization failed");
            return false;
        }

        if (!createGraphicsPipeline()) {
            LOGE("Graphics pipeline initialization failed");
            return false;
        }

        LOGI("Cube rendering resources initialized");

        for (uint32_t i = 0; i < imageCount; i++) {
            VkImageView framebufferAttachments[] = {
    views[i],
    depthView
};

VkFramebufferCreateInfo fbInfo{
    VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO
};

fbInfo.renderPass = renderPass;
fbInfo.attachmentCount = 2;
fbInfo.pAttachments = framebufferAttachments;
fbInfo.width = extent.width;
fbInfo.height = extent.height;
fbInfo.layers = 1;

if (vkCreateFramebuffer(
        device,
        &fbInfo,
        nullptr,
        &framebuffers[i]) != VK_SUCCESS) {
    LOGE("Framebuffer creation failed");
    return false;
            }
        }

        VkCommandPoolCreateInfo poolInfo{
            VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO
        };
        poolInfo.queueFamilyIndex = queueFamily;
        poolInfo.flags =
             VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

        if (vkCreateCommandPool(
                device, &poolInfo, nullptr, &commandPool) != VK_SUCCESS) {
            LOGE("Command pool creation failed");
            return false;
        }

        commands.resize(imageCount);

        VkCommandBufferAllocateInfo allocInfo{
            VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO
        };
        allocInfo.commandPool = commandPool;
        allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocInfo.commandBufferCount = imageCount;

        if (vkAllocateCommandBuffers(
                device, &allocInfo, commands.data()) != VK_SUCCESS) {
            LOGE("Command buffer allocation failed");
            return false;
        }

        VkSemaphoreCreateInfo semaphoreInfo{
            VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO
        };

        if (vkCreateSemaphore(
                device, &semaphoreInfo, nullptr, &imageAvailable) != VK_SUCCESS ||
            vkCreateSemaphore(
                device, &semaphoreInfo, nullptr, &renderFinished) != VK_SUCCESS) {
            LOGE("Semaphore creation failed");
            return false;
        }

        VkFenceCreateInfo fenceInfo{
            VK_STRUCTURE_TYPE_FENCE_CREATE_INFO
        };
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        if (vkCreateFence(
                device, &fenceInfo, nullptr, &fence) != VK_SUCCESS) {
            LOGE("Fence creation failed");
            return false;
        }

        startTime = std::chrono::steady_clock::now();
         
        ready = true;
        LOGI("Vulkan renderer initialized");
        LOGI("Swapchain: %u x %u", extent.width, extent.height);

        return true;
    }

        bool recordCubeCommand(uint32_t index) {
        if (vkResetCommandBuffer(commands[index], 0) != VK_SUCCESS) {
    LOGE("Command buffer reset failed");
    return false;
        }

        VkCommandBufferBeginInfo beginInfo{
            VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO
        };

        if (vkBeginCommandBuffer(
                commands[index], &beginInfo) != VK_SUCCESS) {
            LOGE("Command buffer begin failed");
            return false;
        }

        VkClearValue clearValues[2]{};

clearValues[0].color = {
    {0.04f, 0.16f, 0.30f, 1.0f}
};

clearValues[1].depthStencil = {
    1.0f, 0
};

        VkRenderPassBeginInfo rpInfo{
            VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO
        };

        rpInfo.renderPass = renderPass;
        rpInfo.framebuffer = framebuffers[index];
        rpInfo.renderArea.extent = extent;
        rpInfo.clearValueCount = 2;
rpInfo.pClearValues = clearValues;

        vkCmdBeginRenderPass(
            commands[index],
            &rpInfo,
            VK_SUBPASS_CONTENTS_INLINE
        );

        vkCmdBindPipeline(
            commands[index],
            VK_PIPELINE_BIND_POINT_GRAPHICS,
            graphicsPipeline
        );

        VkDeviceSize offset = 0;

        vkCmdBindVertexBuffers(
            commands[index], 0, 1, &vertexBuffer, &offset
        );

        vkCmdBindIndexBuffer(
            commands[index], indexBuffer, 0, VK_INDEX_TYPE_UINT16
        );

        const auto now = std::chrono::steady_clock::now();

        const float elapsed =
            std::chrono::duration<float>(now - startTime).count();

        PushConstants pc{};
        buildMVP(elapsed, pc);

        vkCmdPushConstants(
            commands[index],
            pipelineLayout,
            VK_SHADER_STAGE_VERTEX_BIT,
            0,
            sizeof(PushConstants),
            &pc
        );

        vkCmdDrawIndexed(
            commands[index],
            sizeof(cubeIndices) / sizeof(cubeIndices[0]),
            1, 0, 0, 0
        );

        vkCmdEndRenderPass(commands[index]);

        return vkEndCommandBuffer(commands[index]) == VK_SUCCESS;
        }

    void draw() {
        if (!ready) return;

        if (vkWaitForFences(
        device, 1, &fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
    LOGE("Fence wait failed");
    return;
        }

        uint32_t index = 0;

        VkResult result = vkAcquireNextImageKHR(
            device, swapchain, UINT64_MAX,
            imageAvailable, VK_NULL_HANDLE, &index);

        if (result != VK_SUCCESS &&
    result != VK_SUBOPTIMAL_KHR) {
    LOGE("Acquire image failed: %d", result);
    return;
        }

        if (index >= commands.size() ||
    index >= framebuffers.size()) {
    LOGE("Invalid swapchain image index: %u", index);
    return;
}
        
        if (!recordCubeCommand(index)) {
     LOGE("Cube command recording failed"); 
     return;
                }
        vkResetFences(device, 1, &fence);

        VkPipelineStageFlags stage =
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;

        VkSubmitInfo submit{
            VK_STRUCTURE_TYPE_SUBMIT_INFO
        };
        submit.waitSemaphoreCount = 1;
        submit.pWaitSemaphores = &imageAvailable;
        submit.pWaitDstStageMask = &stage;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &commands[index];
        submit.signalSemaphoreCount = 1;
        submit.pSignalSemaphores = &renderFinished;

        VkResult submitResult =
    vkQueueSubmit(queue, 1, &submit, fence);

if (submitResult != VK_SUCCESS) {
    LOGE("Queue submit failed: %d", submitResult);
    ready = false;
    return;
}

        VkPresentInfoKHR present{
            VK_STRUCTURE_TYPE_PRESENT_INFO_KHR
        };
        present.waitSemaphoreCount = 1;
        present.pWaitSemaphores = &renderFinished;
        present.swapchainCount = 1;
        present.pSwapchains = &swapchain;
        present.pImageIndices = &index;

        result = vkQueuePresentKHR(queue, &present);

        if (result != VK_SUCCESS &&
            result != VK_SUBOPTIMAL_KHR) {
            LOGE("Present failed: %d", result);
        }
    }

    void shutdown() {
        if (device != VK_NULL_HANDLE) {
            vkDeviceWaitIdle(device);
            if (graphicsPipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, graphicsPipeline, nullptr);
        }

        if (pipelineLayout != VK_NULL_HANDLE) {
            vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        }

        if (vertexBuffer != VK_NULL_HANDLE) {
            vkDestroyBuffer(device, vertexBuffer, nullptr);
        }

        if (vertexMemory != VK_NULL_HANDLE) {
            vkFreeMemory(device, vertexMemory, nullptr);
        }

        if (indexBuffer != VK_NULL_HANDLE) {
            vkDestroyBuffer(device, indexBuffer, nullptr);
        }

        if (indexMemory != VK_NULL_HANDLE) {
            vkFreeMemory(device, indexMemory, nullptr);
        }

        if (vertexShader != VK_NULL_HANDLE) {
            vkDestroyShaderModule(device, vertexShader, nullptr);
        }

        if (fragmentShader != VK_NULL_HANDLE) {
            vkDestroyShaderModule(device, fragmentShader, nullptr);
        }

            if (fence) vkDestroyFence(device, fence, nullptr);
            if (imageAvailable) vkDestroySemaphore(device, imageAvailable, nullptr);
            if (renderFinished) vkDestroySemaphore(device, renderFinished, nullptr);

            if (commandPool) vkDestroyCommandPool(device, commandPool, nullptr);

            for (auto fb : framebuffers) {
                vkDestroyFramebuffer(device, fb, nullptr);
            }

            if (depthView != VK_NULL_HANDLE) {
                vkDestroyImageView(device, depthView, nullptr);
                depthView = VK_NULL_HANDLE;
            }

            if (depthImage != VK_NULL_HANDLE) {
                vkDestroyImage(device, depthImage, nullptr);
                depthImage = VK_NULL_HANDLE;
            }

            if (depthMemory != VK_NULL_HANDLE) {
                vkFreeMemory(device, depthMemory, nullptr);
                depthMemory = VK_NULL_HANDLE;
            }

            depthFormat = VK_FORMAT_UNDEFINED;
            
            if (renderPass) vkDestroyRenderPass(device, renderPass, nullptr);

            for (auto view : views) {
                vkDestroyImageView(device, view, nullptr);
            }

            if (swapchain) vkDestroySwapchainKHR(device, swapchain, nullptr);

            vkDestroyDevice(device, nullptr);
            device = VK_NULL_HANDLE;
            gpu = VK_NULL_HANDLE;
            queue = VK_NULL_HANDLE;
            graphicsPipeline = VK_NULL_HANDLE;
            pipelineLayout = VK_NULL_HANDLE;

            vertexBuffer = VK_NULL_HANDLE;
            vertexMemory = VK_NULL_HANDLE;

            indexBuffer = VK_NULL_HANDLE;
            indexMemory = VK_NULL_HANDLE;

            vertexShader = VK_NULL_HANDLE;
            fragmentShader = VK_NULL_HANDLE;
            fence = VK_NULL_HANDLE;
            imageAvailable = VK_NULL_HANDLE;
            renderFinished = VK_NULL_HANDLE;

            commandPool = VK_NULL_HANDLE;

            framebuffers.clear();
            views.clear();
            commands.clear();
            images.clear();
            renderPass = VK_NULL_HANDLE;
            swapchain = VK_NULL_HANDLE;
        }

        if (surface != VK_NULL_HANDLE && instance != VK_NULL_HANDLE) {
    vkDestroySurfaceKHR(instance, surface, nullptr);
    surface = VK_NULL_HANDLE;
}

if (instance != VK_NULL_HANDLE) {
    vkDestroyInstance(instance, nullptr);
    instance = VK_NULL_HANDLE;
}
        ready = false;
    }
};

static VulkanRenderer renderer;

static void handle_cmd(android_app* app, int32_t cmd) {
    switch (cmd) {
                case APP_CMD_INIT_WINDOW:
            LOGI("Android window created");

            renderer.assetManager = app->activity->assetManager;

            if (!renderer.initialize(app->window)) {
    LOGE("Vulkan initialization failed");
    renderer.shutdown();
}

break;

        case APP_CMD_TERM_WINDOW:
            LOGI("Android window destroyed");
            renderer.shutdown();
            break;

        default:
            break;
    }
}

void android_main(android_app* app) {
    app->onAppCmd = handle_cmd;

    LOGI("FH Android Port Lab started");

    while (!app->destroyRequested) {
        int events = 0;
        android_poll_source* source = nullptr;

        int result = ALooper_pollOnce(
            renderer.ready ? 16 : -1,
            nullptr,
            &events,
            reinterpret_cast<void**>(&source)
        );

        if (result >= 0 && source != nullptr) {
            source->process(app, source);
        }

        renderer.draw();
    }

    renderer.shutdown();
    LOGI("Application stopped");
}
