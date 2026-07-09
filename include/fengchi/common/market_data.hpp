#pragma once

#include <cstdint>
#include <expected>
#include <string>
#include <variant>
#include <vector>

namespace fengchi {

// Classification of the market data payload carried by a MarketDataPacket.
enum class MarketDataType : std::uint8_t {
    Unknown = 0,
    Tick,
    Quote,
    Depth,
    Kline,
};

// A single trade execution (tick) message.
struct TickData {
    std::string symbol;
    std::string region;
    std::string exchange;

    double        last_price   = 0.0;
    std::uint64_t volume       = 0;
    std::int64_t  timestamp_ms = 0;

    // 0 = default, 1 = sell, 2 = buy (only supported for HK / US / China A-Share).
    std::uint8_t trade_side = 0;
    // 0 = regular, 1 = pre-market, 2 = after-hours.
    std::uint8_t trading_period = 0;
};

// A real-time Level 1 quote snapshot.
struct QuoteData {
    std::string symbol;
    std::string region;
    std::string exchange;

    double       last_price   = 0.0;
    double       open         = 0.0;
    double       high         = 0.0;
    double       low          = 0.0;
    std::int64_t timestamp_ms = 0;

    std::uint64_t volume   = 0;
    double        turnover = 0.0;
    // 0 = normal, 1 = suspended, 2 = delisted, 3 = circuit breaker.
    std::uint8_t trading_status = 0;

    double prev_close     = 0.0;
    double change         = 0.0;
    double change_percent = 0.0;
};

// A single level of a market depth order book.
struct DepthLevel {
    std::uint8_t position   = 0;
    double       price      = 0.0;
    double       volume     = 0.0;
    double       order_size = 0.0;
};

// A market depth (order book) update.
struct DepthData {
    std::string symbol;
    std::string region;
    std::string exchange;

    std::vector<DepthLevel> asks;
    std::vector<DepthLevel> bids;
};

// A single OHLCV kline/candlestick bar.
struct KlineData {
    std::string symbol;
    std::string region;
    std::string exchange;

    std::int64_t  timestamp_ms = 0;
    double        open         = 0.0;
    double        high         = 0.0;
    double        low          = 0.0;
    double        close        = 0.0;
    double        turnover     = 0.0;
    std::uint64_t volume       = 0;
    std::string   interval; // e.g. "kline@1"
};

// Unified envelope used by all downstream modules.
struct MarketDataPacket {
    MarketDataType                                          type = MarketDataType::Unknown;
    std::variant<TickData, QuoteData, DepthData, KlineData> data;
    std::uint64_t                                           received_ns = 0;
};

// Possible parse failures returned by an IParser implementation.
enum class ParseError : std::uint8_t {
    Ok = 0,
    EmptyInput,
    InvalidJson,
    MissingType,
    UnknownType,
    MissingSymbol,
    MissingRequiredFields,
    OversizedPayload,
};

// Result of a parse operation: a valid packet or a ParseError.
using ParseResult = std::expected<MarketDataPacket, ParseError>;

} // namespace fengchi
