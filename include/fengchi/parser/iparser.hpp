#pragma once

#include "fengchi/common/market_data.hpp"
#include "fengchi/common/raw_message.hpp"

#include <string_view>

namespace fengchi {

// Abstract protocol parser used by the transport layer to convert raw bytes
// into a normalized MarketDataPacket. Implementations are expected to be
// thread-safe and non-allocating on the hot path where possible.
class IParser {
  public:
    virtual ~IParser() = default;

    // Parse a raw byte payload into a MarketDataPacket.
    // The view is only valid for the duration of the call; implementations
    // must copy any fields they need to retain.
    [[nodiscard]] virtual ParseResult parse(const RawMessageView& raw) const = 0;

    // Convenience overload for test and benchmark code.
    [[nodiscard]] ParseResult parse(std::string_view raw) const {
        RawMessageView view;
        view.data = reinterpret_cast<const std::byte*>(raw.data());
        view.size = raw.size();
        return parse(view);
    }

  protected:
    IParser()                          = default;
    IParser(const IParser&)            = default;
    IParser& operator=(const IParser&) = default;
};

} // namespace fengchi
