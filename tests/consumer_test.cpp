#include "fengchi/common/market_data.hpp"
#include "fengchi/consumer/print_consumer.hpp"

#include <gtest/gtest.h>

#include <cstdint>

namespace fengchi {
namespace {

TEST(PrintConsumer, CountsAllPackets) {
    PrintConsumer consumer{0}; // print nothing

    for (std::uint64_t i = 0; i < 10; ++i) {
        MarketDataPacket pkt;
        pkt.type        = MarketDataType::Tick;
        pkt.received_ns = i;
        consumer.on_data(pkt);
    }

    EXPECT_EQ(consumer.received_count(), 10u);
}

TEST(PrintConsumer, PrintIntervalSkips) {
    PrintConsumer consumer{3}; // print every 3rd

    for (std::uint64_t i = 0; i < 10; ++i) {
        MarketDataPacket pkt;
        pkt.type = MarketDataType::Quote;
        consumer.on_data(pkt);
    }

    EXPECT_EQ(consumer.received_count(), 10u);
}

TEST(PrintConsumer, ResetCounters) {
    PrintConsumer consumer{0};

    for (std::uint64_t i = 0; i < 5; ++i) {
        MarketDataPacket pkt;
        consumer.on_data(pkt);
    }

    EXPECT_EQ(consumer.received_count(), 5u);
    consumer.reset_counters();
    EXPECT_EQ(consumer.received_count(), 0u);
}

} // namespace
} // namespace fengchi
