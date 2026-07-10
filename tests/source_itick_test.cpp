#include "fengchi/source/itick_protocol.hpp"
#include "fengchi/source/itick_websocket_source.hpp"

#include <gtest/gtest.h>

#include <simdjson.h>

#include <string>

namespace fengchi {
namespace {

TEST(ITickMessageJson, SubscribeSingleSymbolAndType) {
    const ITickProtocol protocol;
    const std::string   json = protocol.subscribe({"AAPL$US"}, {SubscriptionType::Quote});

    simdjson::ondemand::parser   parser;
    simdjson::padded_string      padded{json};
    simdjson::ondemand::document doc = parser.iterate(padded);

    EXPECT_EQ(std::string_view{doc["ac"]}, "subscribe");
    EXPECT_EQ(std::string_view{doc["params"]}, "AAPL$US");
    EXPECT_EQ(std::string_view{doc["types"]}, "quote");
}

TEST(ITickMessageJson, SubscribeMultipleSymbolsAndTypes) {
    const ITickProtocol protocol;
    const std::string   json =
        protocol.subscribe({"AAPL$US", "TSLA$NASDAQ$US"}, {SubscriptionType::Quote, SubscriptionType::Depth});

    simdjson::ondemand::parser   parser;
    simdjson::padded_string      padded{json};
    simdjson::ondemand::document doc = parser.iterate(padded);

    EXPECT_EQ(std::string_view{doc["ac"]}, "subscribe");
    EXPECT_EQ(std::string_view{doc["params"]}, "AAPL$US,TSLA$NASDAQ$US");
    EXPECT_EQ(std::string_view{doc["types"]}, "quote,depth");
}

TEST(ITickMessageJson, PingMessageContainsTimestamp) {
    constexpr std::int64_t ts = 1731688569840LL;
    const ITickProtocol    protocol;
    const std::string      json = protocol.ping(ts);

    simdjson::ondemand::parser   parser;
    simdjson::padded_string      padded{json};
    simdjson::ondemand::document doc = parser.iterate(padded);

    EXPECT_EQ(std::string_view{doc["ac"]}, "ping");
    EXPECT_EQ(std::string_view{doc["params"]}, "1731688569840");
}

} // namespace
} // namespace fengchi
