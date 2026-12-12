#pragma once
#include <vulkan/vulkan.h>
#include <array>
#include <cstdint>

namespace flg {

class AdrenoGmemRenderPass {
public:
    bool init(VkPhysicalDevice phys, VkDevice device, uint32_t w, uint32_t h, VkFormat colorFmt) {
        device_ = device;
        if (!createTransient(phys, w, h, VK_FORMAT_R8G8B8A8_UNORM,
                             VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT,
                             VK_IMAGE_ASPECT_COLOR_BIT, gbufImg_, gbufMem_, gbufView_)) return false;
        if (!createTransient(phys, w, h, VK_FORMAT_D24_UNORM_S8_UINT,
                             VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT,
                             VK_IMAGE_ASPECT_DEPTH_BIT, depthImg_, depthMem_, depthView_)) return false;

        std::array<VkAttachmentDescription, 3> atts{};
        atts[0] = {0, colorFmt, VK_SAMPLE_COUNT_1_BIT, VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
                   VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL};
        atts[1] = {0, VK_FORMAT_R8G8B8A8_UNORM, VK_SAMPLE_COUNT_1_BIT, VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE,
                   VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        atts[2] = {0, VK_FORMAT_D24_UNORM_S8_UINT, VK_SAMPLE_COUNT_1_BIT, VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_DONT_CARE,
                   VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};

        VkAttachmentReference sp0Color{1, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        VkAttachmentReference sp0Depth{2, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        VkAttachmentReference sp1In{1, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkAttachmentReference sp1Color{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};

        std::array<VkSubpassDescription, 2> sp{};
        sp[0] = {0, VK_PIPELINE_BIND_POINT_GRAPHICS, 0, nullptr, 1, &sp0Color, nullptr, &sp0Depth, 0, nullptr};
        sp[1] = {0, VK_PIPELINE_BIND_POINT_GRAPHICS, 1, &sp1In, 1, &sp1Color, nullptr, nullptr, 0, nullptr};

        VkSubpassDependency dep{0, 1, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_INPUT_ATTACHMENT_READ_BIT, VK_DEPENDENCY_BY_REGION_BIT};

        VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, nullptr, 0, 3, atts.data(), 2, sp.data(), 1, &dep};
        return vkCreateRenderPass(device_, &rpci, nullptr, &rp_) == VK_SUCCESS;
    }

    bool usedLazyAllocation() const { return lazy_; }
    VkRenderPass renderPass() const { return rp_; }

    void destroy() {
        if (rp_) vkDestroyRenderPass(device_, rp_, nullptr);
        if (gbufView_) vkDestroyImageView(device_, gbufView_, nullptr);
        if (gbufImg_) vkDestroyImage(device_, gbufImg_, nullptr);
        if (gbufMem_) vkFreeMemory(device_, gbufMem_, nullptr);
        if (depthView_) vkDestroyImageView(device_, depthView_, nullptr);
        if (depthImg_) vkDestroyImage(device_, depthImg_, nullptr);
        if (depthMem_) vkFreeMemory(device_, depthMem_, nullptr);
    }

private:
    VkDevice device_ = VK_NULL_HANDLE;
    bool lazy_ = false;
    VkRenderPass rp_ = VK_NULL_HANDLE;
    VkImage gbufImg_ = VK_NULL_HANDLE, depthImg_ = VK_NULL_HANDLE;
    VkDeviceMemory gbufMem_ = VK_NULL_HANDLE, depthMem_ = VK_NULL_HANDLE;
    VkImageView gbufView_ = VK_NULL_HANDLE, depthView_ = VK_NULL_HANDLE;

    bool createTransient(VkPhysicalDevice phys, uint32_t w, uint32_t h, VkFormat fmt, VkImageUsageFlags u,
                         VkImageAspectFlags asp, VkImage& img, VkDeviceMemory& mem, VkImageView& view) {
        VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, nullptr, 0, VK_IMAGE_TYPE_2D, fmt, {w, h, 1}, 1, 1,
                              VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_TILING_OPTIMAL, u, VK_SHARING_MODE_EXCLUSIVE, 0, nullptr, VK_IMAGE_LAYOUT_UNDEFINED};
        if (vkCreateImage(device_, &ici, nullptr, &img) != VK_SUCCESS) return false;
        VkMemoryRequirements mr{}; vkGetImageMemoryRequirements(device_, img, &mr);
        VkPhysicalDeviceMemoryProperties mp{}; vkGetPhysicalDeviceMemoryProperties(phys, &mp);
        uint32_t idx = UINT32_MAX;
        for (uint32_t i = 0; i < mp.memoryTypeCount; ++i)
            if ((mr.memoryTypeBits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT)) { idx = i; lazy_ = true; break; }
        if (idx == UINT32_MAX)
            for (uint32_t i = 0; i < mp.memoryTypeCount; ++i)
                if ((mr.memoryTypeBits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)) { idx = i; break; }
        if (idx == UINT32_MAX) return false;
        VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, mr.size, idx};
        if (vkAllocateMemory(device_, &mai, nullptr, &mem) != VK_SUCCESS || vkBindImageMemory(device_, img, mem, 0) != VK_SUCCESS) return false;
        VkImageViewCreateInfo ivci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, nullptr, 0, img, VK_IMAGE_VIEW_TYPE_2D, fmt, {}, {asp, 0, 1, 0, 1}};
        return vkCreateImageView(device_, &ivci, nullptr, &view) == VK_SUCCESS;
    }
};
} // namespace flg
