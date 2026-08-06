#include "sliding_window.h"

Decision SlidingWindowLimiter::allow(std::string_view key) {
    std::lock_guard<std::mutex> lock(mtx);

    std::chrono::steady_clock::time_point current = clk.now();
    std::chrono::steady_clock::duration elapsed = current.time_since_epoch();

    SlidingWindowKeyState &keystate = requests[std::string(key)];

    if(current - keystate.window_start >= window)
    {
        if((int)((current - keystate.window_start)/window) == 1)
            keystate.prev_count = keystate.curr_count;
        else
            keystate.prev_count = 0;

        keystate.curr_count = 0;

        keystate.window_start = std::chrono::steady_clock::time_point((elapsed / window) * window);
    }

    double sliding_count = (1 - (std::chrono::duration<double>(current - keystate.window_start) / std::chrono::duration<double>(window))) * keystate.prev_count + keystate.curr_count;

    if(sliding_count < limit)
    {
        keystate.curr_count++;
        return Decision{true, limit - int64_t(sliding_count), std::chrono::milliseconds{0}};
    }
    else
    {
        return Decision{false, 0, std::chrono::duration_cast<std::chrono::milliseconds>((keystate.window_start + window) - current)};
    }
}

void SlidingWindowLimiter::reset() {
    std::lock_guard<std::mutex> guard(mtx);
    requests.clear();
}