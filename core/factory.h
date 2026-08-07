#pragma once

#include <stdexcept>
#include <memory>
#include <string>
#include "types.h"
#include "clock.h"
#include "limiter.h"
#include "token_bucket.h"
#include "fixed_window.h"
#include "sliding_window.h"

enum class Backend {
    Redis,
    Local
};

constexpr std::string_view token_bucket = "token_bucket";
constexpr std::string_view fixed_window = "fixed_window";
constexpr std::string_view sliding_window = "sliding_window";


std::unique_ptr<IRateLimiter> create_limiter(std::string_view name, const Policy &policy, 
    Clock &clock, Backend backend);
