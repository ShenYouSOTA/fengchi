#include "fengchi/common/raw_message.hpp"

#include <gtest/gtest.h>

#include <string_view>

namespace fengchi {
namespace {

TEST(RawMessageView, EmptyDefault) {
    RawMessageView view;
    EXPECT_TRUE(view.empty());
}

TEST(RawMessageView, AsStringView) {
    constexpr std::string_view payload = "hello";
    RawMessageView             view;
    view.data = reinterpret_cast<const std::byte*>(payload.data());
    view.size = payload.size();

    EXPECT_EQ(view.as_string_view(), payload);
}

} // namespace
} // namespace fengchi
