#pragma once

#include "fengchi/common/market_data.hpp"

#include <gmock/gmock.h>

#include <expected>

namespace fengchi {
namespace testing {

/**
 * Lightweight gtest matchers for std::expected.
 *
 * Example:
 *   EXPECT_THAT(result, IsOk());
 *   EXPECT_THAT(result, IsError(ParseError::InvalidJson));
 *
 * Note: gtest's EXPECT_THAT requires linking against gmock (usually bundled
 * with gtest). If gmock is unavailable, use the helper functions in
 * parse_helpers.hpp instead.
 */

MATCHER(IsOk, "is an expected value") {
    return arg.has_value();
}

MATCHER_P(IsError, error, "is the expected error") {
    return !arg.has_value() && arg.error() == error;
}

} // namespace testing
} // namespace fengchi
