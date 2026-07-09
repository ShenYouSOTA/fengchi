#include "fengchi/consumer/print_consumer.hpp"

#include <cstdio>
#include <variant>

namespace fengchi {

namespace {

const char* type_name(MarketDataType t) noexcept {
    switch (t) {
    case MarketDataType::Tick: return "tick";
    case MarketDataType::Quote: return "quote";
    case MarketDataType::Depth: return "depth";
    case MarketDataType::Kline: return "kline";
    default: return "unknown";
    }
}

} // namespace

void PrintConsumer::on_data(const MarketDataPacket& packet) {
    ++received_count_;
    if (print_interval_ == 0) {
        return;
    }
    if ((received_count_ % print_interval_) != 0) {
        return;
    }

    std::printf("[consumer #%llu] type=%s received_ns=%llu\n", static_cast<unsigned long long>(received_count_),
                type_name(packet.type), static_cast<unsigned long long>(packet.received_ns));

    std::visit(
        [](const auto& data) {
            using T = std::decay_t<decltype(data)>;
            if constexpr (std::is_same_v<T, TickData>) {
                std::printf("  tick symbol=%s last=%.3f vol=%llu ts=%lld\n", data.symbol.c_str(), data.last_price,
                            static_cast<unsigned long long>(data.volume), static_cast<long long>(data.timestamp_ms));
            } else if constexpr (std::is_same_v<T, QuoteData>) {
                std::printf("  quote symbol=%s last=%.3f open=%.3f high=%.3f low=%.3f vol=%llu\n", data.symbol.c_str(),
                            data.last_price, data.open, data.high, data.low,
                            static_cast<unsigned long long>(data.volume));
            } else if constexpr (std::is_same_v<T, DepthData>) {
                std::printf("  depth symbol=%s asks=%zu bids=%zu\n", data.symbol.c_str(), data.asks.size(),
                            data.bids.size());
            } else if constexpr (std::is_same_v<T, KlineData>) {
                std::printf("  kline symbol=%s interval=%s o=%.3f h=%.3f l=%.3f c=%.3f v=%llu\n", data.symbol.c_str(),
                            data.interval.c_str(), data.open, data.high, data.low, data.close,
                            static_cast<unsigned long long>(data.volume));
            }
        },
        packet.data);
}

} // namespace fengchi
