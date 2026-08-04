#pragma once 

#include <chrono>

class Clock {
public:
    virtual std::chrono::steady_clock::time_point now() const = 0;

    virtual ~Clock() = default;
};

class SystemClock : public Clock {
public:
    std::chrono::steady_clock::time_point now() const override {
        return std::chrono::steady_clock::now();
    }
};

class FakeClock : public Clock {
    std::chrono::steady_clock::time_point current{};
public:
    std::chrono::steady_clock::time_point now() const override {
        return current;
    }

    std::chrono::steady_clock::time_point advance(std::chrono::milliseconds ms) {
        current += ms;
        return current;
    }
};