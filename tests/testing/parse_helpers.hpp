#pragma once

#include "fengchi/common/market_data.hpp"
#include "fengchi/parser/json_parser.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <string_view>

namespace fengchi {
namespace testing {

/**
 * Parse a JSON payload and assert success via gtest expectations.
 *
 * Returns an optional packet so callers can inspect the result. Tests should
 * use `ASSERT_TRUE(packet.has_value())` if they rely on downstream
 * assertions (e.g. `std::get`).
 */
[[nodiscard]] inline std::optional<MarketDataPacket> ParseOk(const JsonParser& parser, std::string_view json) {
    auto result = parser.parse(json);
    EXPECT_TRUE(result.has_value()) << "parse failed: " << static_cast<int>(result.error());
    if (result) {
        return *result;
    }
    return std::nullopt;
}

/**
 * Parse a JSON payload and assert the expected error code.
 */
[[nodiscard]] inline bool ParseError(const JsonParser& parser, std::string_view json, ParseError expected) {
    auto result = parser.parse(json);
    EXPECT_FALSE(result.has_value()) << "expected parse error but got success";
    if (!result) {
        EXPECT_EQ(result.error(), expected) << "parse error code mismatch";
        return result.error() == expected;
    }
    return false;
}

} // namespace testing
} // namespace fengchi
