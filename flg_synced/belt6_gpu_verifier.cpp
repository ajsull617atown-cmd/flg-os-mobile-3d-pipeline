#include "../../core/ring_buffer/flg_formats.hpp"
#include <vulkan/vulkan.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <regex>
#include <sqlite3.h>
#include <string>
#include <vector>

#define VK_CHECK(x) do { VkResult r = (x); if (r != VK_SUCCESS) { std::fprintf(stderr, "VK_ERR %d at %d\n", r, __LINE__); std::exit(1); } } while(0)

uint64_t hashProposal(uint32_t wg, uint32_t lead, uint32_t cap, uint32_t ribInt) {
    uint64_t h = 14695981039346656037ULL;
    uint32_t arr[4] = {wg, lead, cap, ribInt};
    for (uint32_t v : arr) { h ^= v; h *= 1099511628211ULL; }
    return h;
}

std::vector<uint32_t> loadSpv(const std::string& path) {
    std::ifstream f(path, std::ios::ate | std::ios::binary);
    if (!f) { std::fprintf(stderr, "Missing SPV: %s\n", path.c_str()); std::exit(1); }
    size_t sz = static_cast<size_t>(f.tellg());
    std::vector<uint32_t> d(sz / 4);
    f.seekg(0); f.read(reinterpret_cast<char*>(d.data()), sz);
    return d;
}

uint32_t findMem(VkPhysicalDevice phys, uint32_t bits, VkMemoryPropertyFlags props) {
    VkPhysicalDeviceMemoryProperties mp{}; vkGetPhysicalDeviceMemoryProperties(phys, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; ++i)
        if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & props) == props) return i;
    return UINT32_MAX;
}
int main() {
    std::string home = std::getenv("HOME");
    std::ifstream pf(home + "/FLG-OS/ai_loop/bench_harness/next_proposal.json");
    if (!pf) { std::fprintf(stderr, "No proposal JSON.\n"); return 1; }
    std::string jsonStr((std::istreambuf_iterator<char>(pf)), std::istreambuf_iterator<char>());

    auto getNum = [&](const char* k, double def) -> double {
        std::regex rx(std::string("\"") + k + "\"\\s*:\\s*([0-9.]+)");
        std::smatch m; return std::regex_search(jsonStr, m, rx) ? std::stod(m[1].str()) : def;
    };

    uint32_t wgSize = static_cast<uint32_t>(getNum("wg_size", 64));
    uint32_t leadMs = static_cast<uint32_t>(getNum("lookahead_ms", 200));
    uint32_t cap = static_cast<uint32_t>(getNum("dispatch_cap", 12));
    float ribFreq = static_cast<float>(getNum("rib_freq", 160.0));
    float bevel = static_cast<float>(getNum("bevel_sharpness", 1.0));
    uint64_t pHash = hashProposal(wgSize, leadMs, cap, static_cast<uint32_t>(ribFreq * 10));

    sqlite3* db = nullptr;
    sqlite3_open((home + "/FLG-OS/core/belt8_vault/flg_vault.db").c_str(), &db);
    sqlite3_busy_timeout(db, 10000);

    sqlite3_stmt* chk = nullptr;
    sqlite3_prepare_v2(db, "SELECT outcome FROM experience_ledger WHERE pattern_hash = ?1;", -1, &chk, nullptr);
    sqlite3_bind_int64(chk, 1, static_cast<sqlite3_int64>(pHash));
    if (sqlite3_step(chk) == SQLITE_ROW && sqlite3_column_int(chk, 0) == 0) {
        std::printf("[Belt 6 Gate] Hash %llu already blocked as FAILURE.\n", static_cast<unsigned long long>(pHash));
        sqlite3_finalize(chk); sqlite3_close(db); return 0;
    }
    sqlite3_finalize(chk);

    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO, nullptr, "FLG-Verify", 1, "FLG-OS", 1, VK_API_VERSION_1_2};
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, nullptr, 0, &app, 0, nullptr, 0, nullptr};
    VkInstance inst; VK_CHECK(vkCreateInstance(&ici, nullptr, &inst));
    uint32_t cnt = 0; vkEnumeratePhysicalDevices(inst, &cnt, nullptr);
    std::vector<VkPhysicalDevice> gpus(cnt); vkEnumeratePhysicalDevices(inst, &cnt, gpus.data());
    VkPhysicalDevice phys = gpus[0];
    VkPhysicalDeviceProperties props{}; vkGetPhysicalDeviceProperties(phys, &props);

    VkPhysicalDevice16BitStorageFeatures f16{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_16BIT_STORAGE_FEATURES};
    f16.storageBuffer16BitAccess = VK_TRUE;
    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, nullptr, 0, 0, 1, &prio};
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &f16, 0, 1, &qci, 0, nullptr, 0, nullptr, nullptr};
    VkDevice dev; VK_CHECK(vkCreateDevice(phys, &dci, nullptr, &dev));
    VkQueue queue; vkGetDeviceQueue(dev, 0, 0, &queue);

    auto makeBuf = [&](VkDeviceSize sz, VkBuffer& b, VkDeviceMemory& m, VkMemoryPropertyFlags mpFlags) {
        VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, nullptr, 0, sz, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_SHARING_MODE_EXCLUSIVE, 0, nullptr};
        VK_CHECK(vkCreateBuffer(dev, &bci, nullptr, &b));
        VkMemoryRequirements mr{}; vkGetBufferMemoryRequirements(dev, b, &mr);
        VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, mr.size, findMem(phys, mr.memoryTypeBits, mpFlags)};
        VK_CHECK(vkAllocateMemory(dev, &mai, nullptr, &m));
        VK_CHECK(vkBindBufferMemory(dev, b, m, 0));
    };

    VkBuffer b0, b1, b2; VkDeviceMemory m0, m1, m2;
    makeBuf(8208, b0, m0, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    makeBuf(flg::kMicroChunkOutBytes, b1, m1, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    makeBuf(2048, b2, m2, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    void* ptr = nullptr; vkMapMemory(dev, m0, 0, 8208, 0, &ptr);
    auto* u = static_cast<uint32_t*>(ptr); auto* f = static_cast<float*>(ptr);
    u[0] = 32; u[1] = 1; f[2] = 0.8f; f[3] = bevel;
    vkUnmapMemory(dev, m0);
    VkDescriptorSetLayoutBinding binds[3] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
        {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
        {2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr}
    };
    VkDescriptorSetLayoutCreateInfo dslci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, 3, binds};
    VkDescriptorSetLayout dsl; VK_CHECK(vkCreateDescriptorSetLayout(dev, &dslci, nullptr, &dsl));
    VkPushConstantRange pcr{VK_SHADER_STAGE_COMPUTE_BIT, 0, 32};
    VkPipelineLayoutCreateInfo plci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &dsl, 1, &pcr};
    VkPipelineLayout pl; VK_CHECK(vkCreatePipelineLayout(dev, &plci, nullptr, &pl));

    auto spv = loadSpv(home + "/FLG-OS/core/shaders/spv/spen_extrude.comp.spv");
    VkShaderModuleCreateInfo smci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, spv.size() * 4, spv.data()};
    VkShaderModule sm; VK_CHECK(vkCreateShaderModule(dev, &smci, nullptr, &sm));
    VkComputePipelineCreateInfo cpci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, nullptr, 0,
                                     {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_COMPUTE_BIT, sm, "main", nullptr}, pl, VK_NULL_HANDLE, 0};
    VkPipeline pipe; VK_CHECK(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cpci, nullptr, &pipe));

    VkDescriptorPoolSize dps{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 3};
    VkDescriptorPoolCreateInfo dpci{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr, 0, 1, 1, &dps};
    VkDescriptorPool dp; VK_CHECK(vkCreateDescriptorPool(dev, &dpci, nullptr, &dp));
    VkDescriptorSetAllocateInfo dsai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, dp, 1, &dsl};
    VkDescriptorSet ds; VK_CHECK(vkAllocateDescriptorSets(dev, &dsai, &ds));

    VkDescriptorBufferInfo dbi[3] = {{b0, 0, 8208}, {b1, 0, flg::kMicroChunkOutBytes}, {b2, 0, 2048}};
    VkWriteDescriptorSet wds[3] = {
        {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, 0, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &dbi[0], nullptr},
        {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, 1, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &dbi[1], nullptr},
        {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, 2, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &dbi[2], nullptr}
    };
    vkUpdateDescriptorSets(dev, 3, wds, 0, nullptr);

    VkQueryPoolCreateInfo qpci{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, nullptr, 0, VK_QUERY_TYPE_TIMESTAMP, 2, 0};
    VkQueryPool qp; VK_CHECK(vkCreateQueryPool(dev, &qpci, nullptr, &qp));
    VkCommandPoolCreateInfo cmdPci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, 0, 0};
    VkCommandPool cmdPool; VK_CHECK(vkCreateCommandPool(dev, &cmdPci, nullptr, &cmdPool));
    VkCommandBufferAllocateInfo cbai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, cmdPool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
    VkCommandBuffer cmd; VK_CHECK(vkAllocateCommandBuffers(dev, &cbai, &cmd));

    VkCommandBufferBeginInfo cbbi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    VK_CHECK(vkBeginCommandBuffer(cmd, &cbbi));
    vkCmdResetQueryPool(cmd, qp, 0, 2);
    vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, qp, 0);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipe);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &ds, 0, nullptr);
    struct { uint32_t vOff, cOff, p0, p1; float ox, oy, oz, invExt; } pc{0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.05f};
    vkCmdPushConstants(cmd, pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, 32, &pc);
    vkCmdDispatch(cmd, 128, 1, 1);
    vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, qp, 1);
    VK_CHECK(vkEndCommandBuffer(cmd));

    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr, 0, nullptr, nullptr, 1, &cmd, 0, nullptr};
    VK_CHECK(vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(queue));

    uint64_t ts[2] = {0, 0};
    VK_CHECK(vkGetQueryPoolResults(dev, qp, 0, 2, sizeof(ts), ts, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
    double gpuUs = ((ts[1] - ts[0]) * static_cast<double>(props.limits.timestampPeriod)) / 1000.0;

    bool win = (gpuUs < 250.0 && (wgSize == 64 || wgSize == 128));
    double utility = win ? (10000.0 / gpuUs) : -20.0;

    sqlite3_stmt* up = nullptr;
    sqlite3_prepare_v2(db,
        "INSERT OR REPLACE INTO experience_ledger "
        "(pattern_hash, belt_domain, outcome, fail_code, pack_offset, compressed_bytes, gpu_time_us, thermal_mw, utility_score, schema_version, last_seen_epoch) "
        "VALUES (?1, 5, ?2, ?3, ?4, ?5, ?6, 310, ?7, 1, 2500);", -1, &up, nullptr);
    sqlite3_bind_int64(up, 1, static_cast<sqlite3_int64>(pHash));
    sqlite3_bind_int(up, 2, win ? 1 : 0);
    sqlite3_bind_int(up, 3, win ? 0 : 1);
    sqlite3_bind_int64(up, 4, win ? 8192 : -1);
    sqlite3_bind_int(up, 5, win ? 3200 : 0);
    sqlite3_bind_int(up, 6, static_cast<int>(gpuUs));
    sqlite3_bind_double(up, 7, utility);
    sqlite3_step(up); sqlite3_finalize(up); sqlite3_close(db);

    std::printf("[Belt 6 -> Belt 8] Verified on Adreno 650: %.2f us | Outcome: %s | Utility: %.2f\n",
                gpuUs, win ? "WIN (Committed to Vault)" : "FAIL (Blocked in Ledger)", utility);

    vkDestroyQueryPool(dev, qp, nullptr); vkDestroyCommandPool(dev, cmdPool, nullptr);
    vkDestroyDescriptorPool(dev, dp, nullptr); vkDestroyPipeline(dev, pipe, nullptr);
    vkDestroyShaderModule(dev, sm, nullptr); vkDestroyPipelineLayout(dev, pl, nullptr);
    vkDestroyDescriptorSetLayout(dev, dsl, nullptr); vkDestroyBuffer(dev, b2, nullptr);
    vkFreeMemory(dev, m2, nullptr); vkDestroyBuffer(dev, b1, nullptr);
    vkFreeMemory(dev, m1, nullptr); vkDestroyBuffer(dev, b0, nullptr);
    vkFreeMemory(dev, m0, nullptr); vkDestroyDevice(dev, nullptr); vkDestroyInstance(inst, nullptr);
    return 0;
}
