#pragma once

#include <string_view>
#include "types.h"

class IRateLimiter {
public:
    virtual ~IRateLimiter() = default;
    virtual Decision allow(std::string_view key) = 0;
    virtual void reset() = 0;
};