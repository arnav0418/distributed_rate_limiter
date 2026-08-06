#pragma once

#include "limiter.h"
#include "types.h"
#include "clock.h"
#include <unordered_map>
#include <mutex>

struct SlidingWindowKeyState {
    std::chrono::steady_clock::time_point window_start{};
    int64_t curr_count = 0;
    int64_t prev_count = 0;
};

class SlidingWindowLimiter : public IRateLimiter {
    std::unordered_map<std::string, SlidingWindowKeyState> requests;
    std::mutex mtx;
    int64_t limit;
    std::chrono::milliseconds window;
    Clock &clk;
public:
    SlidingWindowLimiter(const Policy &policy, Clock &clock) : limit(policy.limit), 
    window(policy.window), clk(clock) {}

    Decision allow(std::string_view key) override;
    void reset() override;
};