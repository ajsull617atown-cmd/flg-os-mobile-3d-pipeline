#pragma once
#include <cstdio>
#include <cstring>

class FlgRssMeter {
public:
    FlgRssMeter() : fp_(std::fopen("/proc/self/status", "r")) {}
    ~FlgRssMeter() { if (fp_) std::fclose(fp_); }

    float readMb() {
        if (!fp_) return 0.0f;
        std::rewind(fp_);
        char line[128];
        while (std::fgets(line, sizeof(line), fp_)) {
            if (std::strncmp(line, "VmRSS:", 6) == 0) {
                long kb = 0;
                if (std::sscanf(line + 6, "%ld", &kb) == 1) return kb / 1024.0f;
            }
        }
        return 0.0f;
    }
private:
    FILE* fp_;
};
