#include "fengchi/common/market_data.hpp"
#include "fengchi/consumer/print_consumer.hpp"
#include "fengchi/parser/json_parser.hpp"
#include "fengchi/pipeline/pipeline.hpp"
#include "fengchi/transport/spsc_ring.hpp"
#include "testing/mock_parser.hpp"
#include "testing/mock_source.hpp"
#include "testing/wait_utils.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <thread>

namespace fengchi {
namespace {

TEST(PipelineEndToEnd, DeliversTickAndCountsMessages) {
    testing::MockSource            source;
    JsonParser                     parser;
    SpscRing<MarketDataPacket, 64> ring;
    PrintConsumer                  consumer{0};
    Pipeline                       pipeline{source, parser, ring, consumer};

    for (int i = 0; i < 10; ++i) {
        source.push(R"({"code":1,"data":{"s":"AAPL","r":"US","ld":100.0,"type":"tick"}})");
    }

    std::thread pipeline_thread([&pipeline] { (void)pipeline.run_for(std::chrono::seconds{10}); });
    ASSERT_TRUE(testing::WaitUntil([&pipeline] { return pipeline.counters().message_count.load() == 10u; },
                                   std::chrono::seconds{1}));
    pipeline.stop();
    pipeline_thread.join();

    EXPECT_EQ(pipeline.counters().message_count.load(), 10u);
    EXPECT_EQ(pipeline.counters().parse_failure_count.load(), 0u);
    EXPECT_EQ(pipeline.counters().enqueue_drop_count.load(), 0u);
    EXPECT_EQ(consumer.received_count(), 10u);
}

TEST(PipelineEndToEnd, CountsParseFailures) {
    testing::MockSource            source;
    testing::MockParser            parser{false}; // always fails
    SpscRing<MarketDataPacket, 64> ring;
    PrintConsumer                  consumer{0};
    Pipeline                       pipeline{source, parser, ring, consumer};

    for (int i = 0; i < 5; ++i) {
        source.push("not json");
    }

    std::thread pipeline_thread([&pipeline] { (void)pipeline.run_for(std::chrono::seconds{10}); });
    ASSERT_TRUE(testing::WaitUntil([&pipeline] { return pipeline.counters().message_count.load() == 5u; },
                                   std::chrono::seconds{1}));
    pipeline.stop();
    pipeline_thread.join();

    EXPECT_EQ(pipeline.counters().message_count.load(), 5u);
    EXPECT_EQ(pipeline.counters().parse_failure_count.load(), 5u);
    EXPECT_EQ(pipeline.counters().enqueue_drop_count.load(), 0u);
    EXPECT_EQ(consumer.received_count(), 0u);
}

TEST(PipelineEndToEnd, CountsEnqueueDropsWhenRingFull) {
    testing::MockSource           source;
    testing::MockParser           parser{true}; // always succeeds
    SpscRing<MarketDataPacket, 4> ring;         // effective capacity 3
    PrintConsumer                 consumer{0};
    Pipeline                      pipeline{source, parser, ring, consumer};

    for (int i = 0; i < 10; ++i) {
        source.push("{}");
    }

    std::thread pipeline_thread([&pipeline] { (void)pipeline.run_for(std::chrono::seconds{10}); });
    ASSERT_TRUE(testing::WaitUntil([&pipeline] { return pipeline.counters().message_count.load() == 10u; },
                                   std::chrono::seconds{1}));
    pipeline.stop();
    pipeline_thread.join();

    EXPECT_EQ(pipeline.counters().message_count.load(), 10u);
    EXPECT_EQ(pipeline.counters().parse_failure_count.load(), 0u);
    EXPECT_GT(pipeline.counters().enqueue_drop_count.load(), 0u);
}

} // namespace
} // namespace fengchi
