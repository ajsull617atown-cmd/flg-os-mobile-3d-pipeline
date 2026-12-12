#include <cstdlib>
#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <json/json.h>
#include <stdexcept>
#include <cstdint>
#include <algorithm>
#include <array>

#include <SDL.h>
#include <SDL_vulkan.h>
#include <vulkan/vulkan.h>
#include "flg_scene_config.hpp"

static void check(VkResult r, const char* label) {
    if (r != VK_SUCCESS) {
        std::cerr << label << " failed: " << r << "\n";
        throw std::runtime_error(label);
    }
}

static std::vector<char> readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) throw std::runtime_error("Cannot open shader: " + path);

    size_t size = static_cast<size_t>(f.tellg());
    std::vector<char> data(size);
    f.seekg(0);
    f.read(data.data(), static_cast<std::streamsize>(size));
    return data;
}

struct QueueChoice {
    uint32_t graphics = UINT32_MAX;
    uint32_t present = UINT32_MAX;
};

static uint32_t flgFindMemoryType(
    VkPhysicalDevice physical,
    uint32_t typeBits,
    VkMemoryPropertyFlags properties
) {
    VkPhysicalDeviceMemoryProperties memoryProperties{};
    vkGetPhysicalDeviceMemoryProperties(physical, &memoryProperties);

    for (uint32_t i = 0; i < memoryProperties.memoryTypeCount; ++i) {
        if ((typeBits & (1u << i)) &&
            (memoryProperties.memoryTypes[i].propertyFlags & properties)
                == properties) {
            return i;
        }
    }

    throw std::runtime_error("FLG: no compatible Vulkan memory type");
}

int main() {
    try {
        std::cout << "FLG-OS LIVE VULKAN GAME RUNTIME\n";

        if (SDL_Init(SDL_INIT_VIDEO) != 0)
            throw std::runtime_error(SDL_GetError());

        SDL_Window* window = SDL_CreateWindow(
            "FLG-OS | Vulkan Game Forge",
            SDL_WINDOWPOS_CENTERED,
            SDL_WINDOWPOS_CENTERED,
            1280, 720,
            SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE
        );

        if (!window)
            throw std::runtime_error(SDL_GetError());

        unsigned int extensionCount = 0;
        if (!SDL_Vulkan_GetInstanceExtensions(
                window, &extensionCount, nullptr))
            throw std::runtime_error("SDL Vulkan extension query failed");

        std::vector<const char*> extensions(extensionCount);
        if (!SDL_Vulkan_GetInstanceExtensions(
                window, &extensionCount, extensions.data()))
            throw std::runtime_error("SDL Vulkan extension retrieval failed");

        VkApplicationInfo app{};
        app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        app.pApplicationName = "FLG-OS";
        app.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
        app.pEngineName = "FLG Game Forge";
        app.engineVersion = VK_MAKE_VERSION(1, 0, 0);
        app.apiVersion = VK_API_VERSION_1_0;

        VkInstanceCreateInfo instanceInfo{};
        instanceInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        instanceInfo.pApplicationInfo = &app;
        instanceInfo.enabledExtensionCount =
            static_cast<uint32_t>(extensions.size());
        instanceInfo.ppEnabledExtensionNames = extensions.data();

        VkInstance instance = VK_NULL_HANDLE;
        check(vkCreateInstance(&instanceInfo, nullptr, &instance),
              "vkCreateInstance");

        VkSurfaceKHR surface = VK_NULL_HANDLE;
        if (!SDL_Vulkan_CreateSurface(window, instance, &surface))
            throw std::runtime_error(SDL_GetError());

        uint32_t deviceCount = 0;
        check(vkEnumeratePhysicalDevices(
            instance, &deviceCount, nullptr), "enumerate devices");

        if (!deviceCount)
            throw std::runtime_error("No Vulkan physical devices found");

        std::vector<VkPhysicalDevice> devices(deviceCount);
        check(vkEnumeratePhysicalDevices(
            instance, &deviceCount, devices.data()), "get devices");

        VkPhysicalDevice physical = VK_NULL_HANDLE;
        QueueChoice chosen;

        for (auto device : devices) {
            uint32_t count = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(device, &count, nullptr);

            std::vector<VkQueueFamilyProperties> families(count);
            vkGetPhysicalDeviceQueueFamilyProperties(
                device, &count, families.data());

            QueueChoice candidate;

            for (uint32_t i = 0; i < count; ++i) {
                if (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)
                    candidate.graphics = i;

                VkBool32 supported = VK_FALSE;
                vkGetPhysicalDeviceSurfaceSupportKHR(
                    device, i, surface, &supported);

                if (supported) candidate.present = i;
            }

            if (candidate.graphics != UINT32_MAX &&
                candidate.present != UINT32_MAX) {
                physical = device;
                chosen = candidate;
                break;
            }
        }

        if (physical == VK_NULL_HANDLE)
            throw std::runtime_error(
                "No device supports graphics and window presentation");

        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(physical, &properties);
        std::cout << "GPU: " << properties.deviceName << "\n";

        float priority = 1.0f;
        std::vector<VkDeviceQueueCreateInfo> queueInfos;

        std::vector<uint32_t> uniqueQueues = {
            chosen.graphics, chosen.present
        };

        std::sort(uniqueQueues.begin(), uniqueQueues.end());
        uniqueQueues.erase(
            std::unique(uniqueQueues.begin(), uniqueQueues.end()),
            uniqueQueues.end());

        for (uint32_t index : uniqueQueues) {
            VkDeviceQueueCreateInfo q{};
            q.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
            q.queueFamilyIndex = index;
            q.queueCount = 1;
            q.pQueuePriorities = &priority;
            queueInfos.push_back(q);
        }

        const char* deviceExtensions[] = {
            VK_KHR_SWAPCHAIN_EXTENSION_NAME
        };

        VkPhysicalDeviceFeatures features{};

        VkDeviceCreateInfo deviceInfo{};
        deviceInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        deviceInfo.queueCreateInfoCount =
            static_cast<uint32_t>(queueInfos.size());
        deviceInfo.pQueueCreateInfos = queueInfos.data();
        deviceInfo.enabledExtensionCount = 1;
        deviceInfo.ppEnabledExtensionNames = deviceExtensions;
        deviceInfo.pEnabledFeatures = &features;

        VkDevice device = VK_NULL_HANDLE;
        check(vkCreateDevice(
            physical, &deviceInfo, nullptr, &device), "vkCreateDevice");

        VkQueue graphicsQueue = VK_NULL_HANDLE;
        VkQueue presentQueue = VK_NULL_HANDLE;

        vkGetDeviceQueue(
            device, chosen.graphics, 0, &graphicsQueue);
        vkGetDeviceQueue(
            device, chosen.present, 0, &presentQueue);

        uint32_t formatCount = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(
            physical, surface, &formatCount, nullptr);

        if (!formatCount)
            throw std::runtime_error("No surface formats available");

        std::vector<VkSurfaceFormatKHR> formats(formatCount);
        vkGetPhysicalDeviceSurfaceFormatsKHR(
            physical, surface, &formatCount, formats.data());

        VkSurfaceFormatKHR surfaceFormat = formats[0];

        for (const auto& f : formats) {
            if (f.format == VK_FORMAT_B8G8R8A8_UNORM &&
                f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                surfaceFormat = f;
                break;
            }
        }

        VkSurfaceCapabilitiesKHR capabilities{};
        check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
            physical, surface, &capabilities), "surface capabilities");

        uint32_t imageCount = capabilities.minImageCount + 1;
        if (capabilities.maxImageCount &&
            imageCount > capabilities.maxImageCount)
            imageCount = capabilities.maxImageCount;

        VkExtent2D extent = capabilities.currentExtent;

        if (extent.width == UINT32_MAX) {
            int width = 0, height = 0;
            SDL_Vulkan_GetDrawableSize(window, &width, &height);

            extent.width = std::clamp(
                static_cast<uint32_t>(std::max(width, 1)),
                capabilities.minImageExtent.width,
                capabilities.maxImageExtent.width);

            extent.height = std::clamp(
                static_cast<uint32_t>(std::max(height, 1)),
                capabilities.minImageExtent.height,
                capabilities.maxImageExtent.height);
        }

        VkSwapchainCreateInfoKHR swapInfo{};
        swapInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        swapInfo.surface = surface;
        swapInfo.minImageCount = imageCount;
        swapInfo.imageFormat = surfaceFormat.format;
        swapInfo.imageColorSpace = surfaceFormat.colorSpace;
        swapInfo.imageExtent = extent;
        swapInfo.imageArrayLayers = 1;
        swapInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        swapInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        swapInfo.preTransform = capabilities.currentTransform;
        swapInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        swapInfo.presentMode = VK_PRESENT_MODE_FIFO_KHR;
        swapInfo.clipped = VK_TRUE;

        VkSwapchainKHR swapchain = VK_NULL_HANDLE;
        check(vkCreateSwapchainKHR(
            device, &swapInfo, nullptr, &swapchain), "create swapchain");

        uint32_t actualCount = 0;
        vkGetSwapchainImagesKHR(
            device, swapchain, &actualCount, nullptr);

        std::vector<VkImage> images(actualCount);
        vkGetSwapchainImagesKHR(
            device, swapchain, &actualCount, images.data());

        VkFormat depthFormat = VK_FORMAT_UNDEFINED;
        const VkFormat depthCandidates[] = {
            VK_FORMAT_D32_SFLOAT,
            VK_FORMAT_D24_UNORM_S8_UINT,
            VK_FORMAT_D16_UNORM
        };

        for (VkFormat candidate : depthCandidates) {
            VkFormatProperties properties{};
            vkGetPhysicalDeviceFormatProperties(
                physical, candidate, &properties);

            if (properties.optimalTilingFeatures &
                VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
                depthFormat = candidate;
                break;
            }
        }

        if (depthFormat == VK_FORMAT_UNDEFINED)
            throw std::runtime_error("FLG: no supported depth format");

        std::cout << "FLG depth format: " << depthFormat << "\n";

        VkAttachmentDescription attachment{};
        attachment.format = surfaceFormat.format;
        attachment.samples = VK_SAMPLE_COUNT_1_BIT;
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

        VkAttachmentDescription attachments[2]{};
        attachments[0] = attachment;

        attachments[1].format = depthFormat;
        attachments[1].samples = VK_SAMPLE_COUNT_1_BIT;
        attachments[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachments[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachments[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachments[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        attachments[1].finalLayout =
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

        VkAttachmentReference colorRef{};
        colorRef.attachment = 0;
        colorRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

        VkAttachmentReference depthRef{};
        depthRef.attachment = 1;
        depthRef.layout =
            VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

        VkSubpassDescription subpass{};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &colorRef;
        subpass.pDepthStencilAttachment = &depthRef;

        VkSubpassDependency dependency{};
        dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
        dependency.dstSubpass = 0;
        dependency.srcStageMask =
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
            VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        dependency.dstStageMask =
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
            VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        dependency.dstAccessMask =
            VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
            VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

        VkRenderPassCreateInfo renderInfo{};
        renderInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
        renderInfo.attachmentCount = 2;
        renderInfo.pAttachments = attachments;
        renderInfo.subpassCount = 1;
        renderInfo.pSubpasses = &subpass;
        renderInfo.dependencyCount = 1;
        renderInfo.pDependencies = &dependency;

        VkRenderPass renderPass = VK_NULL_HANDLE;
        check(vkCreateRenderPass(
            device, &renderInfo, nullptr, &renderPass), "render pass");

        std::vector<VkImageView> views;
        std::vector<VkFramebuffer> framebuffers;
        std::vector<VkImage> depthImages;
        std::vector<VkDeviceMemory> depthMemories;
        std::vector<VkImageView> depthViews;

        for (VkImage image : images) {
            VkImageViewCreateInfo viewInfo{};
            viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            viewInfo.image = image;
            viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
            viewInfo.format = surfaceFormat.format;
            viewInfo.subresourceRange.aspectMask =
                VK_IMAGE_ASPECT_COLOR_BIT;
            viewInfo.subresourceRange.levelCount = 1;
            viewInfo.subresourceRange.layerCount = 1;

            VkImageView view = VK_NULL_HANDLE;
            check(vkCreateImageView(
                device, &viewInfo, nullptr, &view), "image view");
            views.push_back(view);

            VkImageCreateInfo depthImageInfo{};
            depthImageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
            depthImageInfo.imageType = VK_IMAGE_TYPE_2D;
            depthImageInfo.extent = {extent.width, extent.height, 1};
            depthImageInfo.mipLevels = 1;
            depthImageInfo.arrayLayers = 1;
            depthImageInfo.format = depthFormat;
            depthImageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
            depthImageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            depthImageInfo.usage =
                VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
            depthImageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
            depthImageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

            VkImage depthImage = VK_NULL_HANDLE;
            check(vkCreateImage(
                device, &depthImageInfo, nullptr, &depthImage),
                "create FLG depth image");
            depthImages.push_back(depthImage);

            VkMemoryRequirements depthRequirements{};
            vkGetImageMemoryRequirements(
                device, depthImage, &depthRequirements);

            VkMemoryAllocateInfo depthAllocation{};
            depthAllocation.sType =
                VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            depthAllocation.allocationSize = depthRequirements.size;
            depthAllocation.memoryTypeIndex = flgFindMemoryType(
                physical,
                depthRequirements.memoryTypeBits,
                VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

            VkDeviceMemory depthMemory = VK_NULL_HANDLE;
            check(vkAllocateMemory(
                device, &depthAllocation, nullptr, &depthMemory),
                "allocate FLG depth memory");
            depthMemories.push_back(depthMemory);

            check(vkBindImageMemory(
                device, depthImage, depthMemory, 0),
                "bind FLG depth image");

            VkImageViewCreateInfo depthViewInfo{};
            depthViewInfo.sType =
                VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            depthViewInfo.image = depthImage;
            depthViewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
            depthViewInfo.format = depthFormat;
            depthViewInfo.subresourceRange.aspectMask =
                VK_IMAGE_ASPECT_DEPTH_BIT;
            depthViewInfo.subresourceRange.baseMipLevel = 0;
            depthViewInfo.subresourceRange.levelCount = 1;
            depthViewInfo.subresourceRange.baseArrayLayer = 0;
            depthViewInfo.subresourceRange.layerCount = 1;

            VkImageView depthView = VK_NULL_HANDLE;
            check(vkCreateImageView(
                device, &depthViewInfo, nullptr, &depthView),
                "create FLG depth view");
            depthViews.push_back(depthView);

            VkImageView framebufferAttachments[] = {
                views.back(), depthView
            };

            VkFramebufferCreateInfo fbInfo{};
            fbInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            fbInfo.renderPass = renderPass;
            fbInfo.attachmentCount = 2;
            fbInfo.pAttachments = framebufferAttachments;
            fbInfo.width = extent.width;
            fbInfo.height = extent.height;
            fbInfo.layers = 1;

            VkFramebuffer fb = VK_NULL_HANDLE;
            check(vkCreateFramebuffer(
                device, &fbInfo, nullptr, &fb), "framebuffer");
            framebuffers.push_back(fb);
        }

        VkCommandPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        poolInfo.queueFamilyIndex = chosen.graphics;
        poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

        VkCommandPool pool = VK_NULL_HANDLE;
        check(vkCreateCommandPool(
            device, &poolInfo, nullptr, &pool), "command pool");

        VkCommandBufferAllocateInfo alloc{};
        alloc.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        alloc.commandPool = pool;
        alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        alloc.commandBufferCount = actualCount;

        std::vector<VkCommandBuffer> commands(actualCount);
        check(vkAllocateCommandBuffers(
            device, &alloc, commands.data()), "command buffers");


        // FLG_GRAPHICS_PIPELINE_BUILD10
        const std::string shaderRoot =
            std::string(std::getenv("HOME")) +
            "/FLG-OS/flg-vulkan-forge/build18/shaders/";

        auto vertCode = readFile(shaderRoot + "flg_live_build16.vert.spv");
        auto fragCode = readFile(shaderRoot + "flg_live.frag.spv");

        auto makeShader = [&](const std::vector<char>& code) {
            VkShaderModuleCreateInfo info{};
            info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
            info.codeSize = code.size();
            info.pCode = reinterpret_cast<const uint32_t*>(code.data());

            VkShaderModule module = VK_NULL_HANDLE;
            check(vkCreateShaderModule(
                device, &info, nullptr, &module), "create shader module");
            return module;
        };

        VkShaderModule vertModule = makeShader(vertCode);
        VkShaderModule fragModule = makeShader(fragCode);

        VkPipelineShaderStageCreateInfo stages[2]{};

        stages[0].sType =
            VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = vertModule;
        stages[0].pName = "main";

        stages[1].sType =
            VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = fragModule;
        stages[1].pName = "main";

        VkPipelineVertexInputStateCreateInfo vertexInput{};
        vertexInput.sType =
            VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

        VkPipelineInputAssemblyStateCreateInfo assembly{};
        assembly.sType =
            VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

        VkViewport viewport{};
        viewport.x = 0.0f;
        viewport.y = 0.0f;
        viewport.width = static_cast<float>(extent.width);
        viewport.height = static_cast<float>(extent.height);
        viewport.minDepth = 0.0f;
        viewport.maxDepth = 1.0f;

        VkRect2D scissor{};
        scissor.offset = {0, 0};
        scissor.extent = extent;

        VkPipelineViewportStateCreateInfo viewportState{};
        viewportState.sType =
            VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewportState.viewportCount = 1;
        viewportState.pViewports = &viewport;
        viewportState.scissorCount = 1;
        viewportState.pScissors = &scissor;

        VkPipelineRasterizationStateCreateInfo raster{};
        raster.sType =
            VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        raster.depthClampEnable = VK_FALSE;
        raster.rasterizerDiscardEnable = VK_FALSE;
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.cullMode = VK_CULL_MODE_NONE;
        raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        raster.depthBiasEnable = VK_FALSE;
        raster.lineWidth = 1.0f;

        VkPipelineMultisampleStateCreateInfo multisample{};
        multisample.sType =
            VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineDepthStencilStateCreateInfo depthState{};
        depthState.sType =
            VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depthState.depthTestEnable = VK_TRUE;
        depthState.depthWriteEnable = VK_TRUE;
        depthState.depthCompareOp = VK_COMPARE_OP_LESS;
        depthState.depthBoundsTestEnable = VK_FALSE;
        depthState.stencilTestEnable = VK_FALSE;

        VkPipelineColorBlendAttachmentState blendAttachment{};
        blendAttachment.colorWriteMask =
            VK_COLOR_COMPONENT_R_BIT |
            VK_COLOR_COMPONENT_G_BIT |
            VK_COLOR_COMPONENT_B_BIT |
            VK_COLOR_COMPONENT_A_BIT;
        blendAttachment.blendEnable = VK_FALSE;

        VkPipelineColorBlendStateCreateInfo blend{};
        blend.sType =
            VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        blend.logicOpEnable = VK_FALSE;
        blend.attachmentCount = 1;
        blend.pAttachments = &blendAttachment;


        // BUILD 16: Load editable scene JSON.
        const char* flgSceneEnv = std::getenv("FLG_SCENE_PATH");
        const std::string scenePath = flgSceneEnv
            ? std::string(flgSceneEnv)
            : std::string(std::getenv("HOME")) +
              "/FLG-OS/flg-vulkan-forge/build11-tests/scene-edit-test.flgscene.json";

        Json::Value sceneRoot;
        Json::CharReaderBuilder sceneReader;
        std::string sceneErrors;
        std::ifstream sceneFile(scenePath);

        if (!sceneFile)
            throw std::runtime_error("Cannot open FLG scene JSON");

        if (!Json::parseFromStream(
                sceneReader, sceneFile, &sceneRoot, &sceneErrors))
            throw std::runtime_error("Scene JSON parse failed: " + sceneErrors);

        if (!sceneRoot["objects"].isArray())
            throw std::runtime_error("Scene objects array missing");

        const Json::Value sceneObjects = sceneRoot["objects"];
        const Json::Value sceneMaterials = sceneRoot["materials"];

        struct alignas(16) FlgGpuTransform {
            float position[4];
            float rotation[4];
            float scale[4];
            float color[4];
        };

        static_assert(sizeof(FlgGpuTransform) == 64,
                      "FLG push constants must be 64 bytes");

        std::cout << "FLG JSON scene: "
                  << sceneRoot["name"].asString() << "\n";
        std::cout << "FLG JSON objects: "
                  << sceneObjects.size() << "\n";

        VkPipelineLayoutCreateInfo layoutInfo{};
        layoutInfo.sType =
            VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;

        VkPushConstantRange transformRange{};
        transformRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
        transformRange.offset = 0;
        transformRange.size = sizeof(FlgGpuTransform);

        layoutInfo.pushConstantRangeCount = 1;
        layoutInfo.pPushConstantRanges = &transformRange;

        VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
        check(vkCreatePipelineLayout(
            device, &layoutInfo, nullptr, &pipelineLayout),
            "create pipeline layout");

        VkGraphicsPipelineCreateInfo graphicsInfo{};
        graphicsInfo.sType =
            VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        graphicsInfo.stageCount = 2;
        graphicsInfo.pStages = stages;
        graphicsInfo.pVertexInputState = &vertexInput;
        graphicsInfo.pInputAssemblyState = &assembly;
        graphicsInfo.pViewportState = &viewportState;
        graphicsInfo.pRasterizationState = &raster;
        graphicsInfo.pMultisampleState = &multisample;
        graphicsInfo.pDepthStencilState = &depthState;
        graphicsInfo.pColorBlendState = &blend;
        graphicsInfo.layout = pipelineLayout;
        graphicsInfo.renderPass = renderPass;
        graphicsInfo.subpass = 0;

        VkPipeline graphicsPipeline = VK_NULL_HANDLE;
        check(vkCreateGraphicsPipelines(
            device, VK_NULL_HANDLE, 1, &graphicsInfo,
            nullptr, &graphicsPipeline), "create graphics pipeline");

        std::cout << "FLG graphics pipeline: READY\n";

        for (uint32_t i = 0; i < actualCount; ++i) {
            VkCommandBufferBeginInfo begin{};
            begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            check(vkBeginCommandBuffer(commands[i], &begin), "begin command");

            VkClearValue clears[2]{};
            clears[0].color = {{0.015f, 0.002f, 0.008f, 1.0f}};
            clears[1].depthStencil = {1.0f, 0};

            VkRenderPassBeginInfo rp{};
            rp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            rp.renderPass = renderPass;
            rp.framebuffer = framebuffers[i];
            rp.renderArea.extent = extent;
            rp.clearValueCount = 2;
            rp.pClearValues = clears;

            vkCmdBeginRenderPass(
                commands[i], &rp, VK_SUBPASS_CONTENTS_INLINE);

            vkCmdBindPipeline(
                commands[i],
                VK_PIPELINE_BIND_POINT_GRAPHICS,
                graphicsPipeline);


            // BUILD 16: One GPU draw per visible JSON object.
            for (const auto& object : sceneObjects) {
                if (!object.get("visible", true).asBool())
                    continue;

                const auto& pos = object["position"];
                const auto& rot = object["rotation"];
                const auto& scl = object["scale"];

                if (!pos.isArray() || pos.size() != 3 ||
                    !rot.isArray() || rot.size() != 3 ||
                    !scl.isArray() || scl.size() != 3)
                    throw std::runtime_error("Invalid object transform");

                FlgGpuTransform transform{};

                transform.position[0] = pos[0].asFloat();
                transform.position[1] = pos[1].asFloat();
                transform.position[2] = pos[2].asFloat();

                const bool isPlane =
                    object["type"].asString() == "plane";
                transform.position[3] = isPlane ? 1.0f : 0.0f;

                transform.rotation[0] = rot[0].asFloat();
                transform.rotation[1] = rot[1].asFloat();
                transform.rotation[2] = rot[2].asFloat();

                transform.scale[0] = scl[0].asFloat();
                transform.scale[1] = scl[1].asFloat();
                transform.scale[2] = scl[2].asFloat();

                transform.color[0] = 1.0f;
                transform.color[1] = 1.0f;
                transform.color[2] = 1.0f;
                transform.color[3] = 1.0f;

                const std::string materialId =
                    object["material"].asString();

                for (const auto& material : sceneMaterials) {
                    if (material["id"].asString() == materialId) {
                        const auto& color = material["base_color"];
                        if (color.isArray() && color.size() >= 3) {
                            transform.color[0] = color[0].asFloat();
                            transform.color[1] = color[1].asFloat();
                            transform.color[2] = color[2].asFloat();
                            if (color.size() >= 4)
                                transform.color[3] = color[3].asFloat();
                        }
                        break;
                    }
                }

                vkCmdPushConstants(
                    commands[i],
                    pipelineLayout,
                    VK_SHADER_STAGE_VERTEX_BIT,
                    0,
                    sizeof(FlgGpuTransform),
                    &transform);

                vkCmdDraw(
                    commands[i],
                    isPlane ? 6u : 36u,
                    1,
                    0,
                    0);
            }


            vkCmdEndRenderPass(commands[i]);

            check(vkEndCommandBuffer(commands[i]), "end command");
        }

        VkSemaphoreCreateInfo semInfo{};
        semInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        VkSemaphore acquired = VK_NULL_HANDLE;
        VkSemaphore rendered = VK_NULL_HANDLE;

        check(vkCreateSemaphore(
            device, &semInfo, nullptr, &acquired), "acquire semaphore");
        check(vkCreateSemaphore(
            device, &semInfo, nullptr, &rendered), "render semaphore");

        VkFenceCreateInfo fenceInfo{};
        fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        VkFence fence = VK_NULL_HANDLE;
        check(vkCreateFence(
            device, &fenceInfo, nullptr, &fence), "frame fence");

        std::cout << "Swapchain: " << extent.width
                  << "x" << extent.height << "\n";
        std::cout << "Live FLG Vulkan window active. Close window to exit.\n";

        bool running = true;
        uint64_t frames = 0;

        while (running) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                if (event.type == SDL_QUIT)
                    running = false;
                if (event.type == SDL_KEYDOWN &&
                    event.key.keysym.sym == SDLK_ESCAPE)
                    running = false;
            }

            if (!running) break;

            check(vkWaitForFences(
                device, 1, &fence, VK_TRUE, UINT64_MAX), "wait fence");
            check(vkResetFences(device, 1, &fence), "reset fence");

            uint32_t imageIndex = 0;
            VkResult acquireResult = vkAcquireNextImageKHR(
                device, swapchain, UINT64_MAX,
                acquired, VK_NULL_HANDLE, &imageIndex);

            if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR)
                break;

            if (acquireResult != VK_SUCCESS &&
                acquireResult != VK_SUBOPTIMAL_KHR)
                check(acquireResult, "acquire image");

            VkPipelineStageFlags waitStage =
                VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;

            VkSubmitInfo submit{};
            submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
            submit.waitSemaphoreCount = 1;
            submit.pWaitSemaphores = &acquired;
            submit.pWaitDstStageMask = &waitStage;
            submit.commandBufferCount = 1;
            submit.pCommandBuffers = &commands[imageIndex];
            submit.signalSemaphoreCount = 1;
            submit.pSignalSemaphores = &rendered;

            check(vkQueueSubmit(
                graphicsQueue, 1, &submit, fence), "queue submit");

            VkPresentInfoKHR present{};
            present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
            present.waitSemaphoreCount = 1;
            present.pWaitSemaphores = &rendered;
            present.swapchainCount = 1;
            present.pSwapchains = &swapchain;
            present.pImageIndices = &imageIndex;

            VkResult result = vkQueuePresentKHR(presentQueue, &present);
            if (result == VK_ERROR_OUT_OF_DATE_KHR ||
                result == VK_SUBOPTIMAL_KHR)
                break;
            check(result, "present");

            ++frames;
        }

        vkDeviceWaitIdle(device);
        std::cout << "Frames presented: " << frames << "\n";

        vkDestroyFence(device, fence, nullptr);
        vkDestroySemaphore(device, rendered, nullptr);
        vkDestroySemaphore(device, acquired, nullptr);

        for (auto fb : framebuffers)
            vkDestroyFramebuffer(device, fb, nullptr);

        for (auto view : depthViews)
            vkDestroyImageView(device, view, nullptr);

        for (auto image : depthImages)
            vkDestroyImage(device, image, nullptr);

        for (auto memory : depthMemories)
            vkFreeMemory(device, memory, nullptr);

        for (auto view : views)
            vkDestroyImageView(device, view, nullptr);

        vkDestroyCommandPool(device, pool, nullptr);
        vkDestroyPipeline(device, graphicsPipeline, nullptr);
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        vkDestroyShaderModule(device, fragModule, nullptr);
        vkDestroyShaderModule(device, vertModule, nullptr);
        vkDestroyRenderPass(device, renderPass, nullptr);
        vkDestroySwapchainKHR(device, swapchain, nullptr);
        vkDestroyDevice(device, nullptr);
        vkDestroySurfaceKHR(instance, surface, nullptr);
        vkDestroyInstance(instance, nullptr);
        SDL_DestroyWindow(window);
        SDL_Quit();

        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FLG renderer error: " << e.what() << "\n";
        SDL_Quit();
        return 1;
    }
}
