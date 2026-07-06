#pragma once

#include <chrono>
#include <string>
#include <string_view>
#include <vector>

namespace fengchi {

// Subscription type for iTick Stocks WebSocket.
enum class SubscriptionType : std::uint8_t {
    Quote = 0,
    Depth,
    Tick,
    Kline,
};

// Configuration for a market data source.
struct SourceConfig {
    std::string endpoint = "wss://api-free.itick.net/stock";
    std::string token;

    // Symbol format: symbol$region or symbol$exchange$region.
    std::vector<std::string> symbols;
    std::vector<SubscriptionType> types = {SubscriptionType::Quote};

    // Heartbeat interval. iTick requires at least one ping every 60 seconds.
    std::chrono::seconds heartbeat_interval{25};

    // Connection / reconnection parameters.
    std::chrono::seconds connect_timeout{10};
    int                  max_reconnect_attempts = 5;
};

[[nodiscard]] constexpr std::string_view to_string(SubscriptionType t) noexcept {
    switch (t) {
        case SubscriptionType::Quote:  return "quote";
        case SubscriptionType::Depth:  return "depth";
        case SubscriptionType::Tick:   return "tick";
        case SubscriptionType::Kline:  return "kline";
    }
    return "quote";
}

} // namespace fengchi
