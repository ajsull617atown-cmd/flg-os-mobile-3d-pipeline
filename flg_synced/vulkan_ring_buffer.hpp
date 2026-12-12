#pragma once
#include "flg_formats.hpp"
#include "../belt9_thermal/flg_thermal_shm.hpp"
#include <vulkan/vulkan.h>
#include <array>
#include <chrono>
#include <cstdint>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <unordered_map>

namespace flg {

enum class SlotState : uint8_t { Free = 0, InFlightCompute = 1, Resident = 2 };

struct RingSlotMeta {
    uint64_t chunkHash = UINT64_MAX;
    uint64_t readyTimelineValue = 0;
    uint64_t lastTouchedFrame = 0;
    uint32_t byteOffset = 0;
    SlotState state = SlotState::Free;
};

class VulkanUmaRingBuffer {
public:
    static constexpr VkDeviceSize kStagingBytes = 64 * 4096;
    static constexpr VkDeviceSize kRingBytes =
        static_cast<VkDeviceSize>(kRingBufferSlots) * kMicroChunkOutBytes;

    bool init(VkPhysicalDevice phys, VkDevice device) {
        device_ = device;
        int shmFd = ::open("/data/data/com.termux/files/usr/tmp/flg_belt9_shm.bin", O_RDONLY);
        if (shmFd >= 0) {
            void* p = ::mmap(nullptr, sizeof(Belt9ThermalState), PROT_READ, MAP_SHARED, shmFd, 0);
            ::close(shmFd);
            if (p != MAP_FAILED) belt9_ = static_cast<const Belt9ThermalState*>(p);
        }
        if (!createBuf(phys, kRingBytes,
                       VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                       VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, ringBuf_, ringMem_, nullptr)) return false;
        if (!createBuf(phys, kStagingBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                       VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                       stageBuf_, stageMem_, &stagePtr_)) return false;

        VkSemaphoreTypeCreateInfo ti{VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO, nullptr, VK_SEMAPHORE_TYPE_TIMELINE, 0};
        VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, &ti, 0};
        if (vkCreateSemaphore(device_, &si, nullptr, &sem_) != VK_SUCCESS) return false;

        for (uint32_t i = 0; i < kRingBufferSlots; ++i) slots_[i].byteOffset = i * kMicroChunkOutBytes;
        map_.reserve(kRingBufferSlots * 2);
        return true;
    }

    uint32_t currentThermalDispatchCap() const {
        if (!belt9_ || belt9_->magic != 0x464C4739u) return 20;
        using namespace std::chrono;
        uint64_t now = duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
        uint64_t hb = belt9_->heartbeatMs.load(std::memory_order_acquire);
        return (now > hb && (now - hb) > 1500) ? 20 : belt9_->maxDispatchesPerFrame.load(std::memory_order_relaxed);
    }

    void pollCompletedSlots() {
        uint64_t done = 0;
        vkGetSemaphoreCounterValue(device_, sem_, &done);
        for (auto& s : slots_) {
            if (s.state == SlotState::InFlightCompute && s.readyTimelineValue <= done) s.state = SlotState::Resident;
        }
    }

    int acquireSlotForChunk(uint64_t hash, uint64_t frame, uint64_t nextVal, bool& outResident) {
        if (auto it = map_.find(hash); it != map_.end()) {
            slots_[it->second].lastTouchedFrame = frame;
            outResident = (slots_[it->second].state == SlotState::Resident);
            return static_cast<int>(it->second);
        }
        outResident = false;
        int victim = -1;
        uint64_t oldest = UINT64_MAX;
        for (uint32_t i = 0; i < kRingBufferSlots; ++i) {
            if (slots_[i].state == SlotState::Free) { victim = static_cast<int>(i); break; }
            if (slots_[i].state == SlotState::InFlightCompute || slots_[i].lastTouchedFrame == frame) continue;
            if (slots_[i].lastTouchedFrame < oldest) { oldest = slots_[i].lastTouchedFrame; victim = static_cast<int>(i); }
        }
        if (victim < 0) return -1;
        if (slots_[victim].state != SlotState::Free) map_.erase(slots_[victim].chunkHash);
        slots_[victim] = {hash, nextVal, frame, static_cast<uint32_t>(victim) * kMicroChunkOutBytes, SlotState::InFlightCompute};
        map_[hash] = static_cast<uint32_t>(victim);
        return victim;
    }

    void* stagingPtr() const { return stagePtr_; }
    VkSemaphore timelineSemaphore() const { return sem_; }

    void destroy() {
        if (belt9_) ::munmap(const_cast<Belt9ThermalState*>(belt9_), sizeof(Belt9ThermalState));
        if (sem_) vkDestroySemaphore(device_, sem_, nullptr);
        if (stagePtr_) vkUnmapMemory(device_, stageMem_);
        if (stageBuf_) vkDestroyBuffer(device_, stageBuf_, nullptr);
        if (stageMem_) vkFreeMemory(device_, stageMem_, nullptr);
        if (ringBuf_) vkDestroyBuffer(device_, ringBuf_, nullptr);
        if (ringMem_) vkFreeMemory(device_, ringMem_, nullptr);
    }

private:
    VkDevice device_ = VK_NULL_HANDLE;
    VkBuffer ringBuf_ = VK_NULL_HANDLE, stageBuf_ = VK_NULL_HANDLE;
    VkDeviceMemory ringMem_ = VK_NULL_HANDLE, stageMem_ = VK_NULL_HANDLE;
    void* stagePtr_ = nullptr;
    VkSemaphore sem_ = VK_NULL_HANDLE;
    const Belt9ThermalState* belt9_ = nullptr;
    std::array<RingSlotMeta, kRingBufferSlots> slots_{};
    std::unordered_map<uint64_t, uint32_t> map_;

    bool createBuf(VkPhysicalDevice phys, VkDeviceSize sz, VkBufferUsageFlags u, VkMemoryPropertyFlags p,
                   VkBuffer& b, VkDeviceMemory& m, void** mpOut) {
        VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, nullptr, 0, sz, u, VK_SHARING_MODE_EXCLUSIVE, 0, nullptr};
        if (vkCreateBuffer(device_, &bci, nullptr, &b) != VK_SUCCESS) return false;
        VkMemoryRequirements mr{}; vkGetBufferMemoryRequirements(device_, b, &mr);
        VkPhysicalDeviceMemoryProperties mp{}; vkGetPhysicalDeviceMemoryProperties(phys, &mp);
        uint32_t idx = UINT32_MAX;
        for (uint32_t i = 0; i < mp.memoryTypeCount; ++i)
            if ((mr.memoryTypeBits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & p) == p) { idx = i; break; }
        if (idx == UINT32_MAX) return false;
        VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, mr.size, idx};
        if (vkAllocateMemory(device_, &mai, nullptr, &m) != VK_SUCCESS || vkBindBufferMemory(device_, b, m, 0) != VK_SUCCESS) return false;
        if (mpOut) vkMapMemory(device_, m, 0, sz, 0, mpOut);
        return true;
    }
};
} // namespace flg
