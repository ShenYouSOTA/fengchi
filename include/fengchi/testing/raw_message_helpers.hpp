#pragma once

#include "fengchi/common/raw_message.hpp"

#include <string_view>

namespace fengchi {
namespace testing {

/**
 * Build a non-owning RawMessageView from a string literal or payload.
 *
 * This helper is intended for tests and benchmarks only. The returned view is
 * valid as long as the underlying string remains alive.
 */
[[nodiscard]] inline RawMessageView make_view(std::string_view payload) noexcept {
    RawMessageView view;
    view.data = reinterpret_cast<const std::byte*>(payload.data());
    view.size = payload.size();
    return view;
}

} // namespace testing
} // namespace fengchi
