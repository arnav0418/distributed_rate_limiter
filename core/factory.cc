#include "factory.h"

std::unique_ptr<IRateLimiter> create_limiter(std::string_view name, const Policy &policy, Clock &clock, Backend backend)
{
    
    std::unique_ptr<IRateLimiter> limiter;

    if (name == token_bucket)
    {
        limiter = std::make_unique<TokenBucketLimiter>(policy, clock);
    }
    else if (name == fixed_window)
    {
        limiter = std::make_unique<FixedWindowLimiter>(policy, clock);
    }
    else if (name == sliding_window)
    {
        limiter = std::make_unique<SlidingWindowLimiter>(policy, clock);
    }
    else
    {
        throw std::invalid_argument("unknown rate limiter algorithm specified");
    }

    return limiter;
}
