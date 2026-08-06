#pragma once

#include <chrono>
#include <unordered_map>
#include <cstdint>
#include <mutex>
#include "limiter.h"
#include "types.h"
#include "clock.h"

struct FixedWindowKeyState {
    std::chrono::steady_clock::time_point window_start{};
    int64_t count = 0;
};

class FixedWindowLimiter: public IRateLimiter {
    std::unordered_map<std::string, FixedWindowKeyState> requests;
    std::mutex mtx;
    int64_t limit;
    std::chrono::milliseconds window;
    Clock& clk;
public:
    FixedWindowLimiter(const Policy &policy, Clock &clock) : limit(policy.limit), 
    window(policy.window), clk(clock) {}

    Decision allow(std::string_view key) override;
    void reset() override;
};