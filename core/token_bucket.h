#pragma once

#include <chrono>
#include <unordered_map>
#include <string>
#include <mutex>
#include "limiter.h"
#include "types.h"
#include "clock.h"

struct TokenBucketKeyState {
    double tokens = 0.0;
    std::chrono::steady_clock::time_point lastRefill{};
};

class TokenBucketLimiter : public IRateLimiter {
    std::unordered_map<std::string, TokenBucketKeyState> requests;
    std::mutex lck;
    double rateRefill;
    double burst;
    Clock &clk;
public:
    TokenBucketLimiter(const Policy &policy, Clock &clock) : rateRefill((double)policy.limit / std::chrono::duration<double>(policy.window).count()),
    burst(policy.burst), clk(clock) {}

    Decision allow(std::string_view key) override;
    void reset() override;
};