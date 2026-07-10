#include "fengchi/common/market_data.hpp"
#include "fengchi/transport/spsc_ring.hpp"

#include <gtest/gtest.h>

#include <cstring>
#include <thread>
#include <vector>

namespace fengchi {
namespace {

using TestRing = SpscRing<MarketDataPacket, 8>;

TEST(SpscRing, CapacityIsPowerOfTwo) {
    EXPECT_EQ(TestRing::capacity(), 8u);
    EXPECT_EQ(TestRing::effective_capacity(), 7u);
}

TEST(SpscRing, EmptyOnConstruction) {
    TestRing ring;
    EXPECT_TRUE(ring.empty());
    EXPECT_FALSE(ring.full());
    EXPECT_EQ(ring.size(), 0u);
}

TEST(SpscRing, EnqueueDequeueSingle) {
    TestRing         ring;
    MarketDataPacket pkt;
    pkt.type        = MarketDataType::Quote;
    pkt.received_ns = 12345;

    EXPECT_TRUE(ring.enqueue(pkt));
    EXPECT_FALSE(ring.empty());
    EXPECT_EQ(ring.size(), 1u);

    MarketDataPacket out;
    EXPECT_TRUE(ring.try_dequeue(out));
    EXPECT_EQ(out.type, MarketDataType::Quote);
    EXPECT_EQ(out.received_ns, 12345u);
    EXPECT_TRUE(ring.empty());
}

TEST(SpscRing, EnqueueFailsWhenFull) {
    TestRing ring;
    // effective capacity is 7.
    for (std::size_t i = 0; i < 7; ++i) {
        MarketDataPacket pkt;
        pkt.received_ns = i;
        EXPECT_TRUE(ring.enqueue(pkt)) << "i=" << i;
    }
    EXPECT_TRUE(ring.full());
    EXPECT_EQ(ring.size(), 7u);

    MarketDataPacket extra;
    EXPECT_FALSE(ring.enqueue(extra));
}

TEST(SpscRing, DequeueFailsWhenEmpty) {
    TestRing         ring;
    MarketDataPacket out;
    EXPECT_FALSE(ring.try_dequeue(out));
}

TEST(SpscRing, WrapAround) {
    TestRing ring;
    for (std::size_t i = 0; i < 7; ++i) {
        MarketDataPacket pkt;
        pkt.received_ns = i;
        ASSERT_TRUE(ring.enqueue(pkt));
    }

    for (std::size_t i = 0; i < 4; ++i) {
        MarketDataPacket out;
        ASSERT_TRUE(ring.try_dequeue(out));
        EXPECT_EQ(out.received_ns, i);
    }

    for (std::size_t i = 7; i < 11; ++i) {
        MarketDataPacket pkt;
        pkt.received_ns = i;
        ASSERT_TRUE(ring.enqueue(pkt));
    }

    for (std::size_t i = 4; i < 11; ++i) {
        MarketDataPacket out;
        ASSERT_TRUE(ring.try_dequeue(out));
        EXPECT_EQ(out.received_ns, i);
    }
    EXPECT_TRUE(ring.empty());
}

TEST(SpscRing, MultiThreadedSpsc) {
    constexpr std::size_t         kCount = 100000;
    SpscRing<std::uint64_t, 1024> ring;

    std::thread producer([&ring] {
        for (std::uint64_t i = 0; i < kCount; ++i) {
            while (!ring.enqueue(i)) {
                std::this_thread::yield();
            }
        }
    });

    std::uint64_t last     = 0;
    std::size_t   received = 0;
    std::thread   consumer([&] {
        std::uint64_t value = 0;
        while (received < kCount) {
            if (ring.try_dequeue(value)) {
                EXPECT_EQ(value, static_cast<std::uint64_t>(received)) << "out-of-order at " << received;
                last = value;
                ++received;
            } else {
                std::this_thread::yield();
            }
        }
    });

    producer.join();
    consumer.join();
    EXPECT_EQ(received, kCount);
    EXPECT_EQ(last, static_cast<std::uint64_t>(kCount - 1));
}

TEST(SpscRing, ConcurrentProducerConsumerCanStopAndDrain) {
    SpscRing<std::uint64_t, 1024> ring;
    std::atomic<bool>             stop{false};

    std::thread producer([&ring, &stop] {
        std::uint64_t i = 0;
        while (!stop.load(std::memory_order_acquire)) {
            if (ring.enqueue(i)) {
                ++i;
            } else {
                std::this_thread::yield();
            }
        }
    });

    std::size_t received = 0;
    std::thread consumer([&ring, &stop, &received] {
        std::uint64_t value = 0;
        while (!stop.load(std::memory_order_acquire) || !ring.empty()) {
            if (ring.try_dequeue(value)) {
                ++received;
            } else {
                std::this_thread::yield();
            }
        }
    });

    // Let the producer/consumer run briefly, then signal stop and drain.
    std::this_thread::sleep_for(std::chrono::milliseconds{10});
    stop.store(true, std::memory_order_release);

    producer.join();
    consumer.join();

    EXPECT_GT(received, 0u);
    EXPECT_TRUE(ring.empty());
}

} // namespace
} // namespace fengchi
