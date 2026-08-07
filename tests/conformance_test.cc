#include <gtest/gtest.h>
#include <memory>
#include <string_view>

#include "clock.h"
#include "factory.h"
#include "limiter.h"
#include "types.h"

class ConformanceTest : public ::testing::TestWithParam<std::string_view> {
protected:
    FakeClock clock;
    Policy policy{/*limit=*/10, /*window=*/std::chrono::milliseconds(1000), /*burst=*/10};
    std::unique_ptr<IRateLimiter> limiter =
        create_limiter(GetParam(), policy, clock, Backend::Local);
};

TEST_P(ConformanceTest, SteadyRateAtLimitAllowsAll) {
    for (int i = 0; i < policy.limit; ++i) {
        Decision d = limiter->allow("user1");
        EXPECT_TRUE(d.allowed) << "request " << i << " was rejected";
        clock.advance(std::chrono::milliseconds(100));
    }
}

TEST_P(ConformanceTest, DoubleRateRejectsRoughlyHalf) {
    // fire 2x the limit instantly (no clock advance), so window algorithms
    // see it as one burst and token bucket sees it with no time to refill.
    int allowed = 0;
    int total = policy.limit * 2;
    for (int i = 0; i < total; ++i) {
        if (limiter->allow("user1").allowed) {
            ++allowed;
        }
    }
    EXPECT_NEAR(allowed, policy.limit, 2) << "expected roughly half of " << total << " allowed";
}

TEST_P(ConformanceTest, IdleThenBurst) {
    clock.advance(std::chrono::milliseconds(60000));

    int allowed = 0;
    for (int i = 0; i < policy.limit; ++i) {
        if (limiter->allow("user1").allowed) {
            ++allowed;
        }
    }

    if (GetParam() == "token_bucket") {
        EXPECT_EQ(allowed, policy.burst) << "token bucket should allow the full burst after idling";
    } else {
        EXPECT_EQ(allowed, policy.limit) << "window algorithms should not accrue idle credit beyond the limit";
    }
}

TEST_P(ConformanceTest, BoundaryStraddle) {
    // saturate the current window right up to the limit
    for (int i = 0; i < policy.limit; ++i) {
        ASSERT_TRUE(limiter->allow("user1").allowed);
    }

    clock.advance(policy.window - std::chrono::milliseconds(1));
    Decision before = limiter->allow("user1");

    clock.advance(std::chrono::milliseconds(2));
    Decision after = limiter->allow("user1");

    if (GetParam() == "fixed_window") {
        EXPECT_FALSE(before.allowed) << "fixed window: request just before boundary is still in the saturated window";
        EXPECT_TRUE(after.allowed) << "fixed window: request just after boundary should be allowed fresh";
    } else if (GetParam() == "sliding_window") {
        EXPECT_FALSE(before.allowed) << "sliding window: request just before boundary is still within the saturated window";
    }
}

TEST_P(ConformanceTest, ResetClearsState) {
    for (int i = 0; i < policy.limit; ++i) {
        limiter->allow("user1");
    }
    ASSERT_FALSE(limiter->allow("user1").allowed);

    limiter->reset();

    EXPECT_TRUE(limiter->allow("user1").allowed);
}

INSTANTIATE_TEST_SUITE_P(
    AllAlgorithms,
    ConformanceTest,
    ::testing::Values("fixed_window", "sliding_window", "token_bucket"));
