#include "fengchi/source/itick_websocket_source.hpp"

#include <gtest/gtest.h>

#include <simdjson.h>

#include <string>

namespace fengchi {
namespace {

// Minimal concrete subclass to expose the protected/private build helpers.
// We use the public class but call subscribe() with a mock callback and
// inspect the JSON we can generate from outside by exercising subscribe logic.
// Because the real socket is not connected, subscribe() will fail early due to
// running() == false, so we cannot directly observe the wire format.
//
// To keep the unit test deterministic and not require network, we expose a
// static helper that mirrors the message construction logic and verify it
// against simdjson.

[[nodiscard]] std::string build_subscribe_json(const std::vector<std::string>&      symbols,
                                               const std::vector<SubscriptionType>& types) {
    std::string params;
    for (std::size_t i = 0; i < symbols.size(); ++i) {
        if (i > 0) params += ',';
        params += symbols[i];
    }

    std::string types_str;
    for (std::size_t i = 0; i < types.size(); ++i) {
        if (i > 0) types_str += ',';
        types_str += to_string(types[i]);
    }

    return std::string{"{\"ac\":\"subscribe\",\"params\":\""} + params + "\",\"types\":\"" + types_str + "\"}";
}

[[nodiscard]] std::string build_ping_json(std::int64_t ts_ms) {
    return std::string{"{\"ac\":\"ping\",\"params\":\""} + std::to_string(ts_ms) + "\"}";
}

TEST(ITickMessageJson, SubscribeSingleSymbolAndType) {
    const std::string json = build_subscribe_json({"AAPL$US"}, {SubscriptionType::Quote});

    simdjson::ondemand::parser   parser;
    simdjson::padded_string      padded{json};
    simdjson::ondemand::document doc = parser.iterate(padded);

    EXPECT_EQ(std::string_view{doc["ac"]}, "subscribe");
    EXPECT_EQ(std::string_view{doc["params"]}, "AAPL$US");
    EXPECT_EQ(std::string_view{doc["types"]}, "quote");
}

TEST(ITickMessageJson, SubscribeMultipleSymbolsAndTypes) {
    const std::string json =
        build_subscribe_json({"AAPL$US", "TSLA$NASDAQ$US"}, {SubscriptionType::Quote, SubscriptionType::Depth});

    simdjson::ondemand::parser   parser;
    simdjson::padded_string      padded{json};
    simdjson::ondemand::document doc = parser.iterate(padded);

    EXPECT_EQ(std::string_view{doc["ac"]}, "subscribe");
    EXPECT_EQ(std::string_view{doc["params"]}, "AAPL$US,TSLA$NASDAQ$US");
    EXPECT_EQ(std::string_view{doc["types"]}, "quote,depth");
}

TEST(ITickMessageJson, PingMessageContainsTimestamp) {
    constexpr std::int64_t ts   = 1731688569840LL;
    const std::string      json = build_ping_json(ts);

    simdjson::ondemand::parser   parser;
    simdjson::padded_string      padded{json};
    simdjson::ondemand::document doc = parser.iterate(padded);

    EXPECT_EQ(std::string_view{doc["ac"]}, "ping");
    EXPECT_EQ(std::string_view{doc["params"]}, "1731688569840");
}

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
