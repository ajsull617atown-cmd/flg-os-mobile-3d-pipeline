#define VK_USE_PLATFORM_XLIB_KHR
#include <vulkan/vulkan.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#define VK_CHECK(x) do { VkResult r = (x); if (r != VK_SUCCESS) { \
    std::cerr << "VK_ERROR " << r << " at line " << __LINE__ << "\n"; std::exit(1); } } while(0)

static std::vector<uint32_t> loadSpv(const std::string& path) {
    std::ifstream f(path, std::ios::ate | std::ios::binary);
    if (!f) { std::cerr << "Missing SPV: " << path << "\n"; std::exit(1); }
    size_t sz = static_cast<size_t>(f.tellg());
    std::vector<uint32_t> buf(sz / 4);
    f.seekg(0);
    f.read(reinterpret_cast<char*>(buf.data()), sz);
    return buf;
}

static void buildViewProj(float aspect, float rotY, float outMvp[16]) {
    float fov = 45.0f * 3.14159265f / 180.0f;
    float f = 1.0f / std::tan(fov * 0.5f);
    float zn = 0.1f, zf = 100.0f, dist = 18.0f;
    float camX = std::sin(rotY) * dist, camY = 3.0f, camZ = std::cos(rotY) * dist;
    float len = std::sqrt(camX*camX + camY*camY + camZ*camZ);
    float fx = -camX / len, fy = -camY / len, fz = -camZ / len;
    float sx = -fz, sy = 0.0f, sz = fx;
    float sl = std::sqrt(sx*sx + sz*sz); sx /= sl; sz /= sl;
    float ux = sy*fz - sz*fy, uy = sz*fx - sx*fz, uz = sx*fy - sy*fx;
    float v[16] = {
        sx, ux, -fx, 0, sy, uy, -fy, 0, sz, uz, -fz, 0,
        -(sx*camX + sy*camY + sz*camZ), -(ux*camX + uy*camY + uz*camZ), (fx*camX + fy*camY + fz*camZ), 1
    };
    float p[16] = {f/aspect,0,0,0, 0,-f,0,0, 0,0,zf/(zn-zf),-1, 0,0,(zn*zf)/(zn-zf),0};
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r) {
            outMvp[c*4+r] = 0;
            for (int k = 0; k < 4; ++k) outMvp[c*4+r] += p[k*4+r] * v[c*4+k];
        }
}

static void resetDefaultStroke(float* flt, uint32_t* u32) {
    u32[0] = 32; u32[1] = 2; flt[2] = 0.75f; flt[3] = 1.0f;
    for (int i = 0; i < 32; ++i) {
        float t = i / 31.0f;
        flt[4 + i*8 + 0] = (t - 0.5f) * 12.0f;
        flt[4 + i*8 + 1] = std::sin(t * 3.14159f) * 2.2f;
        flt[4 + i*8 + 2] = std::cos(t * 3.14159f) * 1.5f;
        flt[4 + i*8 + 3] = 0.45f + 0.55f * std::sin(t * 3.14159f);
        flt[4 + i*8 + 4] = 0.2f; flt[4 + i*8 + 5] = 0.6f; flt[4 + i*8 + 6] = t; flt[4 + i*8 + 7] = 1.0f;
    }
}

int main() {
    Display* dpy = XOpenDisplay(nullptr);
    if (!dpy) { std::cerr << "Cannot open X display\n"; return 1; }
    Window win = XCreateSimpleWindow(dpy, DefaultRootWindow(dpy), 0, 0, 1280, 720, 0, 0, 0);
    XSelectInput(dpy, win, KeyPressMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask);
    XMapWindow(dpy, win); XFlush(dpy);

    const char* exts[] = {"VK_KHR_surface", "VK_KHR_xlib_surface"};
    VkApplicationInfo ai{VK_STRUCTURE_TYPE_APPLICATION_INFO, nullptr, "FLG-SPen3D", 1, "FLG", 1, VK_API_VERSION_1_1};
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, nullptr, 0, &ai, 0, nullptr, 2, exts};
    VkInstance inst; VK_CHECK(vkCreateInstance(&ici, nullptr, &inst));

    VkXlibSurfaceCreateInfoKHR sci{VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR, nullptr, 0, dpy, win};
    VkSurfaceKHR surf; VK_CHECK(vkCreateXlibSurfaceKHR(inst, &sci, nullptr, &surf));

    uint32_t gpuCnt = 1; VkPhysicalDevice phys;
    VK_CHECK(vkEnumeratePhysicalDevices(inst, &gpuCnt, &phys));

    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, nullptr, 0, 0, 1, &prio};
    const char* devExts[] = {"VK_KHR_swapchain"};
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, nullptr, 0, 1, &qci, 0, nullptr, 1, devExts, nullptr};
    VkDevice dev; VK_CHECK(vkCreateDevice(phys, &dci, nullptr, &dev));
    VkQueue queue; vkGetDeviceQueue(dev, 0, 0, &queue);

    VkSwapchainCreateInfoKHR swci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR, nullptr, 0, surf, 2,
        VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR, {1280, 720}, 1,
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, VK_SHARING_MODE_EXCLUSIVE, 0, nullptr,
        VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR, VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        VK_PRESENT_MODE_FIFO_KHR, VK_TRUE, VK_NULL_HANDLE};
    VkSwapchainKHR swapchain; VK_CHECK(vkCreateSwapchainKHR(dev, &swci, nullptr, &swapchain));

    uint32_t imgCnt = 0; vkGetSwapchainImagesKHR(dev, swapchain, &imgCnt, nullptr);
    std::vector<VkImage> imgs(imgCnt); vkGetSwapchainImagesKHR(dev, swapchain, &imgCnt, imgs.data());
    std::vector<VkImageView> views(imgCnt);
    for (uint32_t i = 0; i < imgCnt; ++i) {
        VkImageViewCreateInfo ivci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, nullptr, 0, imgs[i],
            VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_B8G8R8A8_UNORM, {}, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
        VK_CHECK(vkCreateImageView(dev, &ivci, nullptr, &views[i]));
    }

    VkAttachmentDescription att{0, VK_FORMAT_B8G8R8A8_UNORM, VK_SAMPLE_COUNT_1_BIT, VK_ATTACHMENT_LOAD_OP_CLEAR,
        VK_ATTACHMENT_STORE_OP_STORE, VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR};
    VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{0, VK_PIPELINE_BIND_POINT_GRAPHICS, 0, nullptr, 1, &ref, nullptr, nullptr, 0, nullptr};
    VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, nullptr, 0, 1, &att, 1, &sub, 0, nullptr};
    VkRenderPass rp; VK_CHECK(vkCreateRenderPass(dev, &rpci, nullptr, &rp));

    std::vector<VkFramebuffer> fbs(imgCnt);
    for (uint32_t i = 0; i < imgCnt; ++i) {
        VkFramebufferCreateInfo fbci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, nullptr, 0, rp, 1, &views[i], 1280, 720, 1};
        VK_CHECK(vkCreateFramebuffer(dev, &fbci, nullptr, &fbs[i]));
    }

    VkPhysicalDeviceMemoryProperties mp; vkGetPhysicalDeviceMemoryProperties(phys, &mp);
    auto makeBuf = [&](VkDeviceSize sz, VkBufferUsageFlags u, VkMemoryPropertyFlags p, VkBuffer& b, VkDeviceMemory& m, void** ptr) {
        VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, nullptr, 0, sz, u, VK_SHARING_MODE_EXCLUSIVE, 0, nullptr};
        VK_CHECK(vkCreateBuffer(dev, &bci, nullptr, &b));
        VkMemoryRequirements mr; vkGetBufferMemoryRequirements(dev, b, &mr);
        uint32_t idx = 0;
        for (uint32_t i = 0; i < mp.memoryTypeCount; ++i)
            if ((mr.memoryTypeBits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & p) == p) { idx = i; break; }
        VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, mr.size, idx};
        VK_CHECK(vkAllocateMemory(dev, &mai, nullptr, &m));
        VK_CHECK(vkBindBufferMemory(dev, b, m, 0));
        if (ptr) VK_CHECK(vkMapMemory(dev, m, 0, sz, 0, ptr));
    };

    constexpr uint32_t kIdxCount = 511 * 32 * 6;
    VkBuffer strokeBuf, meshBuf, colBuf, idxBuf;
    VkDeviceMemory strokeMem, meshMem, colMem, idxMem;
    void *strokePtr = nullptr, *idxPtr = nullptr;
    auto hostFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    makeBuf(8208, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, hostFlags, strokeBuf, strokeMem, &strokePtr);
    makeBuf(262144, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, meshBuf, meshMem, nullptr);
    makeBuf(2048, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, colBuf, colMem, nullptr);
    makeBuf(kIdxCount * 2, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, hostFlags, idxBuf, idxMem, &idxPtr);

    auto* ib = static_cast<uint16_t*>(idxPtr); uint32_t ip = 0;
    for (uint32_t r = 0; r < 511; ++r)
        for (uint32_t s = 0; s < 32; ++s) {
            uint32_t sn = (s + 1) & 31u;
            ib[ip++] = r*32+s; ib[ip++] = (r+1)*32+s; ib[ip++] = (r+1)*32+sn;
            ib[ip++] = r*32+s; ib[ip++] = (r+1)*32+sn; ib[ip++] = r*32+sn;
        }
    vkUnmapMemory(dev, idxMem);
    auto* u32 = static_cast<uint32_t*>(strokePtr); auto* flt = static_cast<float*>(strokePtr);
    resetDefaultStroke(flt, u32);

    std::string home = std::getenv("HOME");
    auto makeMod = [&](const std::string& p) {
        auto c = loadSpv(home + p);
        VkShaderModuleCreateInfo smci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, c.size()*4, c.data()};
        VkShaderModule m; VK_CHECK(vkCreateShaderModule(dev, &smci, nullptr, &m)); return m;
    };

    VkDescriptorSetLayoutBinding cBinds[3] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
        {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
        {2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr}
    };
    VkDescriptorSetLayoutCreateInfo cdslci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, 3, cBinds};
    VkDescriptorSetLayout cDsl; VK_CHECK(vkCreateDescriptorSetLayout(dev, &cdslci, nullptr, &cDsl));
    VkPushConstantRange cPcr{VK_SHADER_STAGE_COMPUTE_BIT, 0, 32};
    VkPipelineLayoutCreateInfo cplci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &cDsl, 1, &cPcr};
    VkPipelineLayout cPl; VK_CHECK(vkCreatePipelineLayout(dev, &cplci, nullptr, &cPl));
    VkShaderModule cSm = makeMod("/FLG-OS/core/shaders/spv/spen_extrude.comp.spv");
    VkComputePipelineCreateInfo cpci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, nullptr, 0,
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_COMPUTE_BIT, cSm, "main", nullptr}, cPl, VK_NULL_HANDLE, 0};
    VkPipeline cPipe; VK_CHECK(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cpci, nullptr, &cPipe));

    VkDescriptorSetLayoutBinding gBind{0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo gdslci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, 1, &gBind};
    VkDescriptorSetLayout gDsl; VK_CHECK(vkCreateDescriptorSetLayout(dev, &gdslci, nullptr, &gDsl));
    VkPushConstantRange gPcr{VK_SHADER_STAGE_VERTEX_BIT, 0, 80};
    VkPipelineLayoutCreateInfo gplci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &gDsl, 1, &gPcr};
    VkPipelineLayout gPl; VK_CHECK(vkCreatePipelineLayout(dev, &gplci, nullptr, &gPl));
    VkShaderModule vSm = makeMod("/FLG-OS/core/shaders/spv/mesh.vert.spv");
    VkShaderModule fSm = makeMod("/FLG-OS/core/shaders/spv/mesh.frag.spv");

    VkPipelineShaderStageCreateInfo stgs[2] = {
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vSm, "main", nullptr},
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, fSm, "main", nullptr}
    };
    VkPipelineVertexInputStateCreateInfo vis{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ias{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, nullptr, 0, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_FALSE};
    VkViewport vp{0, 0, 1280, 720, 0, 1}; VkRect2D sc{{0, 0}, {1280, 720}};
    VkPipelineViewportStateCreateInfo vps{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, nullptr, 0, 1, &vp, 1, &sc};
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, nullptr, 0, VK_FALSE, VK_FALSE, VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE, VK_FRONT_FACE_COUNTER_CLOCKWISE, VK_FALSE, 0, 0, 0, 1.0f};
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, nullptr, 0, VK_SAMPLE_COUNT_1_BIT, VK_FALSE, 0, nullptr, VK_FALSE, VK_FALSE};
    VkPipelineColorBlendAttachmentState cba{VK_FALSE, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ZERO, VK_BLEND_OP_ADD, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ZERO, VK_BLEND_OP_ADD, 0xF};
    VkPipelineColorBlendStateCreateInfo cbs{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, nullptr, 0, VK_FALSE, VK_LOGIC_OP_COPY, 1, &cba, {0,0,0,0}};
    VkGraphicsPipelineCreateInfo gpci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, nullptr, 0, 2, stgs, &vis, &ias, nullptr, &vps, &rs, &ms, nullptr, &cbs, nullptr, gPl, rp, 0, VK_NULL_HANDLE, 0};
    VkPipeline gPipe; VK_CHECK(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &gpci, nullptr, &gPipe));

    VkDescriptorPoolSize dps{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 4};
    VkDescriptorPoolCreateInfo dpci{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr, 0, 2, 1, &dps};
    VkDescriptorPool dp; VK_CHECK(vkCreateDescriptorPool(dev, &dpci, nullptr, &dp));
    VkDescriptorSetLayout dslArr[2] = {cDsl, gDsl};
    VkDescriptorSetAllocateInfo dsai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, dp, 2, dslArr};
    VkDescriptorSet dsets[2]; VK_CHECK(vkAllocateDescriptorSets(dev, &dsai, dsets));

    VkDescriptorBufferInfo dbi[4] = {{strokeBuf,0,8208}, {meshBuf,0,262144}, {colBuf,0,2048}, {meshBuf,0,262144}};
    VkWriteDescriptorSet wds[4] = {
        {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, dsets[0], 0, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &dbi[0], nullptr},
        {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, dsets[0], 1, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &dbi[1], nullptr},
        {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, dsets[0], 2, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &dbi[2], nullptr},
        {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, dsets[1], 0, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &dbi[3], nullptr}
    };
    vkUpdateDescriptorSets(dev, 4, wds, 0, nullptr);

    VkCommandPoolCreateInfo cpInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, 0};
    VkCommandPool pool; VK_CHECK(vkCreateCommandPool(dev, &cpInfo, nullptr, &pool));
    VkCommandBufferAllocateInfo cbai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
    VkCommandBuffer cmd; VK_CHECK(vkAllocateCommandBuffers(dev, &cbai, &cmd));

    VkSemaphoreCreateInfo semInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkSemaphore imgAvail, renderDone;
    VK_CHECK(vkCreateSemaphore(dev, &semInfo, nullptr, &imgAvail));
    VK_CHECK(vkCreateSemaphore(dev, &semInfo, nullptr, &renderDone));

    bool running = true, dragging = false; float rotY = 0.0f;
    while (running) {
        while (XPending(dpy)) {
            XEvent ev; XNextEvent(dpy, &ev);
            if (ev.type == KeyPress) {
                KeySym ks = XLookupKeysym(&ev.xkey, 0);
                if (ks == XK_Escape || ks == XK_q) running = false;
                if (ks == XK_c) resetDefaultStroke(flt, u32);
            } else if (ev.type == ButtonPress) {
                dragging = true; u32[0] = 0;
            } else if (ev.type == ButtonRelease) {
                dragging = false;
            } else if (ev.type == MotionNotify && dragging && u32[0] < 250) {
                uint32_t idx = u32[0]++;
                float nx = (ev.xmotion.x / 640.0f - 1.0f) * 8.0f;
                float ny = (1.0f - ev.xmotion.y / 360.0f) * 4.5f;
                flt[4 + idx*8 + 0] = nx; flt[4 + idx*8 + 1] = ny; flt[4 + idx*8 + 2] = std::sin(idx * 0.2f) * 1.5f;
                flt[4 + idx*8 + 3] = 0.75f; flt[4 + idx*8 + 4] = 0.2f; flt[4 + idx*8 + 5] = 0.6f; flt[4 + idx*8 + 6] = idx / 250.0f;
            }
        }
        if (!dragging) rotY += 0.012f;

        uint32_t imgIdx = 0;
        vkAcquireNextImageKHR(dev, swapchain, UINT64_MAX, imgAvail, VK_NULL_HANDLE, &imgIdx);

        VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        vkBeginCommandBuffer(cmd, &bi);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, cPipe);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, cPl, 0, 1, &dsets[0], 0, nullptr);
        struct { uint32_t v, c, p0, p1; float ox, oy, oz, invE; } cpc{0, 0, 0, 0, 0, 0, 0, 0.0625f};
        vkCmdPushConstants(cmd, cPl, VK_SHADER_STAGE_COMPUTE_BIT, 0, 32, &cpc);
        vkCmdDispatch(cmd, 128, 1, 1);

        VkBufferMemoryBarrier bmb{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER, nullptr, VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
            VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED, meshBuf, 0, 262144};
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_VERTEX_SHADER_BIT, 0, 0, nullptr, 1, &bmb, 0, nullptr);

        VkClearValue cv{{{0.03f, 0.04f, 0.07f, 1.0f}}};
        VkRenderPassBeginInfo rpbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, nullptr, rp, fbs[imgIdx], {{0,0},{1280,720}}, 1, &cv};
        vkCmdBeginRenderPass(cmd, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, gPipe);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, gPl, 0, 1, &dsets[1], 0, nullptr);
        struct { float mvp[16]; float ox, oy, oz, ext; } gpc{{}, 0, 0, 0, 16.0f};
        buildViewProj(1280.0f / 720.0f, rotY, gpc.mvp);
        vkCmdPushConstants(cmd, gPl, VK_SHADER_STAGE_VERTEX_BIT, 0, 80, &gpc);
        vkCmdBindIndexBuffer(cmd, idxBuf, 0, VK_INDEX_TYPE_UINT16);
        vkCmdDrawIndexed(cmd, kIdxCount, 1, 0, 0, 0);
        vkCmdEndRenderPass(cmd);
        vkEndCommandBuffer(cmd);

        VkPipelineStageFlags ws = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr, 1, &imgAvail, &ws, 1, &cmd, 1, &renderDone};
        vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE);
        VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, nullptr, 1, &renderDone, 1, &swapchain, &imgIdx, nullptr};
        vkQueuePresentKHR(queue, &pi);
        vkQueueWaitIdle(queue);
    }

    vkDestroySemaphore(dev, renderDone, nullptr); vkDestroySemaphore(dev, imgAvail, nullptr);
    vkDestroyCommandPool(dev, pool, nullptr); vkDestroyDescriptorPool(dev, dp, nullptr);
    vkDestroyPipeline(dev, gPipe, nullptr); vkDestroyShaderModule(dev, fSm, nullptr); vkDestroyShaderModule(dev, vSm, nullptr);
    vkDestroyPipelineLayout(dev, gPl, nullptr); vkDestroyDescriptorSetLayout(dev, gDsl, nullptr);
    vkDestroyPipeline(dev, cPipe, nullptr); vkDestroyShaderModule(dev, cSm, nullptr);
    vkDestroyPipelineLayout(dev, cPl, nullptr); vkDestroyDescriptorSetLayout(dev, cDsl, nullptr);
    for (auto fb : fbs) vkDestroyFramebuffer(dev, fb, nullptr);
    vkDestroyRenderPass(dev, rp, nullptr);
    for (auto iv : views) vkDestroyImageView(dev, iv, nullptr);
    vkDestroySwapchainKHR(dev, swapchain, nullptr); vkDestroyDevice(dev, nullptr);
    vkDestroySurfaceKHR(inst, surf, nullptr); vkDestroyInstance(inst, nullptr);
    XDestroyWindow(dpy, win); XCloseDisplay(dpy);
    return 0;
}
