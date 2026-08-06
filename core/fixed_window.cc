#include "fixed_window.h"

Decision FixedWindowLimiter::allow(std::string_view key) {
    std::lock_guard<std::mutex> lock(mtx);

    std::chrono::steady_clock::time_point current = clk.now();
    std::chrono::steady_clock::duration elapsed = current.time_since_epoch();

    FixedWindowKeyState &keystate = requests[std::string(key)];

    if(keystate.window_start + window <= current)
    {
        keystate.window_start = std::chrono::steady_clock::time_point((elapsed/window)*window);
        keystate.count = 0;
    }
    
    if(keystate.count < limit)
    {
        keystate.count++;

        return Decision{true, limit - keystate.count, std::chrono::milliseconds{0}};
    }
    else
    {
        return Decision{false, 0, std::chrono::duration_cast<std::chrono::milliseconds>((keystate.window_start + window) - current)};
    }

}

void FixedWindowLimiter::reset() {
    std::lock_guard<std::mutex> guard(mtx);
    requests.clear();
}