#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace fengchi {

// A non-owning view into a contiguous raw byte buffer.
// Used on the hot path to avoid copies while messages flow from
// the network layer to the parser/transport layer.
//
// IMPORTANT: The view is valid only for the duration of the callback invocation.
//            Consumers must copy any data they need to retain beyond the callback.
struct RawMessageView {
    const std::byte* data        = nullptr;
    std::size_t      size        = 0;
    std::uint64_t    received_ns = 0; // arrival timestamp (steady clock)

    [[nodiscard]] constexpr bool empty() const noexcept { return size == 0 || data == nullptr; }

    [[nodiscard]] std::string_view as_string_view() const noexcept {
        return std::string_view{reinterpret_cast<const char*>(data), size};
    }
};

} // namespace fengchi
