#pragma once
#include <cstdint>
#include <chrono>

struct Policy {
    int64_t limit;
    std::chrono::milliseconds window;
    int64_t burst = 0;
};

struct Decision {
    bool allowed;
    int64_t remaining;
    std::chrono::milliseconds retry_after;
};