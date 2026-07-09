#include "fengchi/common/market_data.hpp"
#include "fengchi/parser/json_parser.hpp"

#include <gtest/gtest.h>

#include <string>

namespace fengchi {
namespace {

constexpr std::string_view kTickJson =
    R"({"code":1,"data":{"s":"AAPL","r":"US","ld":225.215,"v":16742235,"t":1731689407000,"e":"NASDAQ","d":2,"te":0,"type":"tick"}})";

constexpr std::string_view kQuoteJson =
    R"({"code":1,"data":{"s":"AAPL","r":"US","ld":225.215,"o":226.27,"h":226.92,"l":224.44,"e":"NASDAQ","t":1731689407000,"v":16742235,"tu":3774688301.452,"ts":0,"p":226.27,"ch":-3.24,"chp":-1.17,"type":"quote"}})";

constexpr std::string_view kDepthJson =
    R"({"code":1,"data":{"s":"AAPL","r":"US","e":"NASDAQ","a":[{"po":1,"p":225.01,"v":10.6023,"o":10.6023}],"b":[{"po":1,"p":225,"v":20.9758,"o":20.9758}],"type":"depth"}})";

constexpr std::string_view kKlineJson =
    R"({"code":1,"data":{"tu":157513,"c":225.39,"t":1731660060000,"v":28,"h":225.41,"l":225.24,"o":225.36,"type":"kline@1","s":"AAPL","r":"US","e":"NASDAQ"}})";

TEST(JsonParser, ParseTick) {
    JsonParser parser;
    auto       result = parser.parse(kTickJson);
    ASSERT_TRUE(result.has_value()) << static_cast<int>(result.error());
    EXPECT_EQ(result->type, MarketDataType::Tick);
    const auto& tick = std::get<TickData>(result->data);
    EXPECT_EQ(tick.symbol, "AAPL");
    EXPECT_EQ(tick.region, "US");
    EXPECT_EQ(tick.exchange, "NASDAQ");
    EXPECT_DOUBLE_EQ(tick.last_price, 225.215);
    EXPECT_EQ(tick.volume, 16742235u);
    EXPECT_EQ(tick.timestamp_ms, 1731689407000);
    EXPECT_EQ(tick.trade_side, 2);
    EXPECT_EQ(tick.trading_period, 0);
}

TEST(JsonParser, ParseQuote) {
    JsonParser parser;
    auto       result = parser.parse(kQuoteJson);
    ASSERT_TRUE(result.has_value()) << static_cast<int>(result.error());
    EXPECT_EQ(result->type, MarketDataType::Quote);
    const auto& quote = std::get<QuoteData>(result->data);
    EXPECT_EQ(quote.symbol, "AAPL");
    EXPECT_EQ(quote.region, "US");
    EXPECT_EQ(quote.exchange, "NASDAQ");
    EXPECT_DOUBLE_EQ(quote.last_price, 225.215);
    EXPECT_DOUBLE_EQ(quote.open, 226.27);
    EXPECT_DOUBLE_EQ(quote.high, 226.92);
    EXPECT_DOUBLE_EQ(quote.low, 224.44);
    EXPECT_EQ(quote.volume, 16742235u);
    EXPECT_DOUBLE_EQ(quote.turnover, 3774688301.452);
    EXPECT_EQ(quote.trading_status, 0);
    EXPECT_DOUBLE_EQ(quote.prev_close, 226.27);
    EXPECT_DOUBLE_EQ(quote.change, -3.24);
    EXPECT_DOUBLE_EQ(quote.change_percent, -1.17);
}

TEST(JsonParser, ParseDepth) {
    JsonParser parser;
    auto       result = parser.parse(kDepthJson);
    ASSERT_TRUE(result.has_value()) << static_cast<int>(result.error());
    EXPECT_EQ(result->type, MarketDataType::Depth);
    const auto& depth = std::get<DepthData>(result->data);
    EXPECT_EQ(depth.symbol, "AAPL");
    EXPECT_EQ(depth.region, "US");
    EXPECT_EQ(depth.exchange, "NASDAQ");
    ASSERT_EQ(depth.asks.size(), 1u);
    ASSERT_EQ(depth.bids.size(), 1u);
    EXPECT_EQ(depth.asks[0].position, 1);
    EXPECT_DOUBLE_EQ(depth.asks[0].price, 225.01);
    EXPECT_DOUBLE_EQ(depth.asks[0].volume, 10.6023);
    EXPECT_EQ(depth.bids[0].position, 1);
    EXPECT_DOUBLE_EQ(depth.bids[0].price, 225.0);
    EXPECT_DOUBLE_EQ(depth.bids[0].volume, 20.9758);
}

TEST(JsonParser, ParseKline) {
    JsonParser parser;
    auto       result = parser.parse(kKlineJson);
    ASSERT_TRUE(result.has_value()) << static_cast<int>(result.error());
    EXPECT_EQ(result->type, MarketDataType::Kline);
    const auto& kline = std::get<KlineData>(result->data);
    EXPECT_EQ(kline.symbol, "AAPL");
    EXPECT_EQ(kline.region, "US");
    EXPECT_EQ(kline.exchange, "NASDAQ");
    EXPECT_EQ(kline.interval, "kline@1");
    EXPECT_DOUBLE_EQ(kline.open, 225.36);
    EXPECT_DOUBLE_EQ(kline.high, 225.41);
    EXPECT_DOUBLE_EQ(kline.low, 225.24);
    EXPECT_DOUBLE_EQ(kline.close, 225.39);
    EXPECT_EQ(kline.volume, 28u);
    EXPECT_DOUBLE_EQ(kline.turnover, 157513.0);
    EXPECT_EQ(kline.timestamp_ms, 1731660060000);
}

TEST(JsonParser, MissingTypeReturnsMissingType) {
    JsonParser parser;
    auto       result = parser.parse(R"({"code":1,"data":{"s":"AAPL","r":"US"}})");
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), ParseError::MissingType);
}

TEST(JsonParser, UnknownTypeReturnsUnknownType) {
    JsonParser parser;
    auto       result = parser.parse(R"({"code":1,"data":{"s":"AAPL","type":"news"}})");
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), ParseError::UnknownType);
}

TEST(JsonParser, MissingSymbolReturnsMissingSymbol) {
    JsonParser parser;
    auto       result = parser.parse(R"({"code":1,"data":{"type":"tick","r":"US"}})");
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), ParseError::MissingSymbol);
}

TEST(JsonParser, InvalidJsonReturnsInvalidJson) {
    JsonParser parser;
    auto       result = parser.parse("this is not json");
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), ParseError::InvalidJson);
}

TEST(JsonParser, EmptyPayloadReturnsEmptyInput) {
    JsonParser parser;
    auto       result = parser.parse("");
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), ParseError::EmptyInput);
}

TEST(JsonParser, OversizedPayloadReturnsOversizedPayload) {
    JsonParser parser{32};
    auto       result = parser.parse(std::string(64, 'x'));
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), ParseError::OversizedPayload);
}

TEST(JsonParser, MissingDataFieldReturnsMissingRequiredFields) {
    JsonParser parser;
    auto       result = parser.parse(R"({"code":1,"s":"AAPL"})");
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), ParseError::MissingRequiredFields);
}

TEST(JsonParser, MissingOptionalFieldsStillParses) {
    JsonParser parser;
    auto       result = parser.parse(R"({"code":1,"data":{"s":"AAPL","r":"US","type":"quote","ld":100.0}})");
    ASSERT_TRUE(result.has_value()) << static_cast<int>(result.error());
    EXPECT_EQ(result->type, MarketDataType::Quote);
    const auto& quote = std::get<QuoteData>(result->data);
    EXPECT_EQ(quote.symbol, "AAPL");
    EXPECT_DOUBLE_EQ(quote.last_price, 100.0);
    EXPECT_DOUBLE_EQ(quote.open, 0.0);
}

TEST(JsonParser, EmptyDepthArraysAreValid) {
    JsonParser parser;
    auto       result = parser.parse(R"({"code":1,"data":{"s":"AAPL","r":"US","a":[],"b":[],"type":"depth"}})");
    ASSERT_TRUE(result.has_value()) << static_cast<int>(result.error());
    const auto& depth = std::get<DepthData>(result->data);
    EXPECT_TRUE(depth.asks.empty());
    EXPECT_TRUE(depth.bids.empty());
}

} // namespace
} // namespace fengchi
