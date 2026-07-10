#pragma once

#include <chrono>
#include <thread>

namespace fengchi {
namespace testing {

/**
 * Poll a predicate until it becomes true or the timeout expires.
 *
 * Prefer this over raw `std::this_thread::sleep_for` in tests: it returns
 * as soon as the condition is satisfied, making fast machines fast while
 * still bounding the worst-case wait on slow/CI hardware.
 */
template <typename Predicate>
[[nodiscard]] bool WaitUntil(Predicate&& predicate,
                             std::chrono::milliseconds timeout,
                             std::chrono::milliseconds poll_interval = std::chrono::milliseconds{5}) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        if (predicate()) {
            return true;
        }
        std::this_thread::sleep_for(poll_interval);
    }
    return false;
}

} // namespace testing
} // namespace fengchi
