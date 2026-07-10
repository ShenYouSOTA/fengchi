#include "fengchi/source/itick_websocket_source.hpp"

#include <gtest/gtest.h>

#include <chrono>

namespace fengchi {
namespace {

TEST(SourceConfig, DefaultsAreReasonable) {
    SourceConfig cfg;
    EXPECT_EQ(cfg.endpoint, "wss://api-free.itick.net/stock");
    EXPECT_TRUE(cfg.token.empty());
    EXPECT_TRUE(cfg.symbols.empty());
    EXPECT_FALSE(cfg.types.empty());
    EXPECT_EQ(cfg.heartbeat_interval.count(), 25);
    EXPECT_EQ(cfg.connect_timeout.count(), 10);
    EXPECT_EQ(cfg.max_reconnect_attempts, 5);
}

TEST(SourceConfig, CanOverrideFields) {
    SourceConfig cfg;
    cfg.endpoint           = "wss://example.com/stock";
    cfg.token              = "secret";
    cfg.symbols            = {"00700$HK"};
    cfg.types              = {SubscriptionType::Depth};
    cfg.heartbeat_interval = std::chrono::seconds{10};

    EXPECT_EQ(cfg.endpoint, "wss://example.com/stock");
    EXPECT_EQ(cfg.token, "secret");
    EXPECT_EQ(cfg.symbols.size(), 1u);
    EXPECT_EQ(cfg.types.front(), SubscriptionType::Depth);
    EXPECT_EQ(cfg.heartbeat_interval.count(), 10);
}

TEST(SubscriptionType, ToStringMapping) {
    EXPECT_EQ(std::string_view{to_string(SubscriptionType::Quote)}, "quote");
    EXPECT_EQ(std::string_view{to_string(SubscriptionType::Depth)}, "depth");
    EXPECT_EQ(std::string_view{to_string(SubscriptionType::Tick)}, "tick");
    EXPECT_EQ(std::string_view{to_string(SubscriptionType::Kline)}, "kline");
}

} // namespace
} // namespace fengchi
