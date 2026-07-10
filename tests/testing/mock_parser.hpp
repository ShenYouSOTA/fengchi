#pragma once

#include "fengchi/common/market_data.hpp"
#include "fengchi/common/raw_message.hpp"
#include "fengchi/parser/iparser.hpp"

#include <expected>
#include <string_view>

namespace fengchi {
namespace testing {

/**
 * Test parser that returns a fixed success packet or a fixed error.
 *
 * Useful for pipeline counter tests where the exact parse result matters less
 * than the success/failure count.
 */
class MockParser : public IParser {
  public:
    explicit MockParser(bool succeed) : succeed_(succeed) {}

    [[nodiscard]] ParseResult parse([[maybe_unused]] const RawMessageView& raw) const override {
        if (succeed_) {
            MarketDataPacket packet;
            packet.type = MarketDataType::Tick;
            return packet;
        }
        return std::unexpected(ParseError::InvalidJson);
    }

  private:
    bool succeed_;
};

} // namespace testing
} // namespace fengchi
