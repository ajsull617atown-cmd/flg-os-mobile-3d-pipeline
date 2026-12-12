#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

struct alignas(16) StudioPBRBaseline {
    float target_roughness     = 0.362f;
    float safe_max_emission    = 2.17f;
    float dark_studio_contrast = 0.46f;
    float max_albedo           = 0.85f;
};

static_assert(sizeof(StudioPBRBaseline) == 16, "StudioPBRBaseline must be 16 bytes for VkPushConstants");

inline float flg_extract_json_float(const std::string& json, const char* key, float fallback) {
    std::string pattern = std::string("\"") + key + "\"";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) return fallback;
    pos = json.find(':', pos + pattern.size());
    if (pos == std::string::npos) return fallback;
    char* endptr = nullptr;
    float val = std::strtof(json.c_str() + pos + 1, &endptr);
    return (endptr != json.c_str() + pos + 1) ? val : fallback;
}

inline StudioPBRBaseline load_studio_pbr_baseline() {
    StudioPBRBaseline out{};
    const char* home = std::getenv("HOME");
    if (!home) return out;
    std::string path = std::string(home) + "/flg-os/memory/studio_pbr_baseline.json";
    std::ifstream f(path);
    if (!f.is_open()) return out;
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    out.target_roughness     = flg_extract_json_float(content, "target_roughness", out.target_roughness);
    out.safe_max_emission    = flg_extract_json_float(content, "safe_max_emission", out.safe_max_emission);
    out.dark_studio_contrast = flg_extract_json_float(content, "dark_studio_contrast", out.dark_studio_contrast);
    out.max_albedo           = flg_extract_json_float(content, "max_albedo", out.max_albedo);
    return out;
}
