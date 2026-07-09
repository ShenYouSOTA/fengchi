#include "fengchi/parser/json_parser.hpp"

#include <simdjson.h>

namespace fengchi {

namespace {

[[nodiscard]] ParseError classify_type(std::string_view type, MarketDataType& out) noexcept {
    if (type == "tick") {
        out = MarketDataType::Tick;
        return ParseError::Ok;
    }
    if (type == "quote") {
        out = MarketDataType::Quote;
        return ParseError::Ok;
    }
    if (type == "depth") {
        out = MarketDataType::Depth;
        return ParseError::Ok;
    }
    // iTick kline messages carry the interval in the type, e.g. "kline@1".
    if (type.starts_with("kline")) {
        out = MarketDataType::Kline;
        return ParseError::Ok;
    }
    out = MarketDataType::Unknown;
    return ParseError::UnknownType;
}

[[nodiscard]] std::string read_string(simdjson::ondemand::object& obj, std::string_view key) {
    std::string               value;
    auto                      result = obj[key];
    simdjson::ondemand::value v;
    if (result.get(v) != simdjson::SUCCESS) {
        return value;
    }
    std::string_view sv;
    if (v.get_string().get(sv) == simdjson::SUCCESS) {
        value = sv;
    }
    return value;
}

[[nodiscard]] double read_double(simdjson::ondemand::object& obj, std::string_view key, double fallback = 0.0) {
    auto                      result = obj[key];
    simdjson::ondemand::value v;
    if (result.get(v) != simdjson::SUCCESS) {
        return fallback;
    }
    double value = 0.0;
    if (v.get_double().get(value) == simdjson::SUCCESS) {
        return value;
    }
    return fallback;
}

[[nodiscard]] std::int64_t read_int64(simdjson::ondemand::object& obj, std::string_view key,
                                      std::int64_t fallback = 0) {
    auto                      result = obj[key];
    simdjson::ondemand::value v;
    if (result.get(v) != simdjson::SUCCESS) {
        return fallback;
    }
    std::int64_t value = 0;
    if (v.get_int64().get(value) == simdjson::SUCCESS) {
        return value;
    }
    return fallback;
}

[[nodiscard]] std::uint64_t read_uint64(simdjson::ondemand::object& obj, std::string_view key,
                                        std::uint64_t fallback = 0) {
    auto                      result = obj[key];
    simdjson::ondemand::value v;
    if (result.get(v) != simdjson::SUCCESS) {
        return fallback;
    }
    std::uint64_t value = 0;
    if (v.get_uint64().get(value) == simdjson::SUCCESS) {
        return value;
    }
    return fallback;
}

[[nodiscard]] std::uint8_t read_uint8(simdjson::ondemand::object& obj, std::string_view key,
                                      std::uint8_t fallback = 0) {
    auto                      result = obj[key];
    simdjson::ondemand::value v;
    if (result.get(v) != simdjson::SUCCESS) {
        return fallback;
    }
    std::uint64_t value = 0;
    if (v.get_uint64().get(value) == simdjson::SUCCESS) {
        return static_cast<std::uint8_t>(value);
    }
    return fallback;
}

void read_symbol_region_exchange(simdjson::ondemand::object& obj, std::string& symbol, std::string& region,
                                 std::string& exchange) {
    symbol   = read_string(obj, "s");
    region   = read_string(obj, "r");
    exchange = read_string(obj, "e");
}

[[nodiscard]] ParseError parse_tick(simdjson::ondemand::object& data, MarketDataPacket& packet) {
    TickData tick;
    read_symbol_region_exchange(data, tick.symbol, tick.region, tick.exchange);
    if (tick.symbol.empty()) {
        return ParseError::MissingSymbol;
    }

    tick.last_price     = read_double(data, "ld");
    tick.volume         = read_uint64(data, "v");
    tick.timestamp_ms   = read_int64(data, "t");
    tick.trade_side     = read_uint8(data, "d");
    tick.trading_period = read_uint8(data, "te");

    packet.type = MarketDataType::Tick;
    packet.data = std::move(tick);
    return ParseError::Ok;
}

[[nodiscard]] ParseError parse_quote(simdjson::ondemand::object& data, MarketDataPacket& packet) {
    QuoteData quote;
    read_symbol_region_exchange(data, quote.symbol, quote.region, quote.exchange);
    if (quote.symbol.empty()) {
        return ParseError::MissingSymbol;
    }

    quote.last_price     = read_double(data, "ld");
    quote.open           = read_double(data, "o");
    quote.high           = read_double(data, "h");
    quote.low            = read_double(data, "l");
    quote.timestamp_ms   = read_int64(data, "t");
    quote.volume         = read_uint64(data, "v");
    quote.turnover       = read_double(data, "tu");
    quote.trading_status = read_uint8(data, "ts");
    quote.prev_close     = read_double(data, "p");
    quote.change         = read_double(data, "ch");
    quote.change_percent = read_double(data, "chp");

    packet.type = MarketDataType::Quote;
    packet.data = std::move(quote);
    return ParseError::Ok;
}

[[nodiscard]] ParseError parse_depth_level(simdjson::ondemand::value& value, DepthLevel& level) {
    simdjson::ondemand::object obj;
    if (value.get_object().get(obj) != simdjson::SUCCESS) {
        return ParseError::InvalidJson;
    }
    level.position   = read_uint8(obj, "po");
    level.price      = read_double(obj, "p");
    level.volume     = read_double(obj, "v");
    level.order_size = read_double(obj, "o");
    return ParseError::Ok;
}

[[nodiscard]] ParseError parse_depth_array(simdjson::ondemand::object& data, std::string_view key,
                                           std::vector<DepthLevel>& out) {
    auto                      result = data[key];
    simdjson::ondemand::value v;
    if (result.get(v) != simdjson::SUCCESS) {
        return ParseError::Ok; // missing side is acceptable
    }

    simdjson::ondemand::array arr;
    if (v.get_array().get(arr) != simdjson::SUCCESS) {
        return ParseError::InvalidJson;
    }

    for (auto element : arr) {
        simdjson::ondemand::value value;
        if (element.get(value) != simdjson::SUCCESS) {
            continue;
        }
        DepthLevel level;
        if (parse_depth_level(value, level) != ParseError::Ok) {
            continue;
        }
        out.push_back(level);
    }
    return ParseError::Ok;
}

[[nodiscard]] ParseError parse_depth(simdjson::ondemand::object& data, MarketDataPacket& packet) {
    DepthData depth;
    read_symbol_region_exchange(data, depth.symbol, depth.region, depth.exchange);
    if (depth.symbol.empty()) {
        return ParseError::MissingSymbol;
    }

    if (ParseError err = parse_depth_array(data, "a", depth.asks); err != ParseError::Ok) {
        return err;
    }
    if (ParseError err = parse_depth_array(data, "b", depth.bids); err != ParseError::Ok) {
        return err;
    }

    packet.type = MarketDataType::Depth;
    packet.data = std::move(depth);
    return ParseError::Ok;
}

[[nodiscard]] ParseError parse_kline(simdjson::ondemand::object& data, MarketDataPacket& packet) {
    KlineData kline;
    read_symbol_region_exchange(data, kline.symbol, kline.region, kline.exchange);
    if (kline.symbol.empty()) {
        return ParseError::MissingSymbol;
    }

    kline.turnover     = read_double(data, "tu");
    kline.close        = read_double(data, "c");
    kline.timestamp_ms = read_int64(data, "t");
    kline.volume       = read_uint64(data, "v");
    kline.high         = read_double(data, "h");
    kline.low          = read_double(data, "l");
    kline.open         = read_double(data, "o");
    kline.interval     = read_string(data, "type");

    packet.type = MarketDataType::Kline;
    packet.data = std::move(kline);
    return ParseError::Ok;
}

} // namespace

JsonParser::JsonParser(std::size_t max_payload_size) : max_payload_size_(max_payload_size) {}

ParseResult JsonParser::parse(const RawMessageView& raw) const {
    if (raw.empty()) {
        return std::unexpected(ParseError::EmptyInput);
    }
    if (raw.size > max_payload_size_) {
        return std::unexpected(ParseError::OversizedPayload);
    }

    simdjson::padded_string    padded{raw.as_string_view()};
    simdjson::ondemand::parser parser;

    simdjson::ondemand::document doc;
    if (auto err = parser.iterate(padded).get(doc); err != simdjson::SUCCESS) {
        return std::unexpected(ParseError::InvalidJson);
    }

    simdjson::ondemand::object root;
    if (auto err = doc.get_object().get(root); err != simdjson::SUCCESS) {
        return std::unexpected(ParseError::InvalidJson);
    }

    simdjson::ondemand::object data;
    if (auto err = root["data"].get_object().get(data); err != simdjson::SUCCESS) {
        return std::unexpected(ParseError::MissingRequiredFields);
    }

    std::string_view type;
    if (auto err = data["type"].get_string().get(type); err != simdjson::SUCCESS) {
        return std::unexpected(ParseError::MissingType);
    }

    MarketDataType market_type = MarketDataType::Unknown;
    if (ParseError err = classify_type(type, market_type); err != ParseError::Ok) {
        return std::unexpected(err);
    }

    MarketDataPacket packet;
    packet.received_ns = raw.received_ns;

    ParseError err = ParseError::Ok;
    switch (market_type) {
    case MarketDataType::Tick: err = parse_tick(data, packet); break;
    case MarketDataType::Quote: err = parse_quote(data, packet); break;
    case MarketDataType::Depth: err = parse_depth(data, packet); break;
    case MarketDataType::Kline: err = parse_kline(data, packet); break;
    default: return std::unexpected(ParseError::UnknownType);
    }

    if (err != ParseError::Ok) {
        return std::unexpected(err);
    }
    return packet;
}

} // namespace fengchi
