#include "token_bucket.h"

Decision TokenBucketLimiter::allow(std::string_view key) {
    std::lock_guard<std::mutex> lock(lck);
    std::chrono::steady_clock::time_point current = clk.now();

    auto [it, inserted] = requests.try_emplace(std::string(key));
    TokenBucketKeyState &keystate = it->second;

    if(inserted)
    {
        keystate.tokens = burst;
    }

    double refill = std::chrono::duration<double>(current - keystate.lastRefill).count() * rateRefill;
    keystate.tokens = std::min(burst, refill + keystate.tokens);
    keystate.lastRefill = current;

    if(keystate.tokens >= 1)
    {
        keystate.tokens--;
        return Decision{true, (int64_t)(keystate.tokens), std::chrono::milliseconds{0}};
    }
    else
    {
        std::chrono::milliseconds retry_after = std::chrono::ceil<std::chrono::milliseconds>(std::chrono::duration<double>((1 - keystate.tokens) / rateRefill));
        return Decision{false, (int64_t)(keystate.tokens), retry_after};
    }
}

void TokenBucketLimiter::reset() {
    std::lock_guard<std::mutex> guard(lck);
    requests.clear();
}