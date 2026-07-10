#include <benchmark/benchmark.h>

#include "fengchi/common/raw_message.hpp"
#include "fengchi/parser/json_parser.hpp"
#include "fengchi/source/dpdk_packet_utils.hpp"
#include "fengchi/source/itick_protocol.hpp"
#include "fengchi/source/source_config.hpp"
#include "fengchi/testing/pcap_builder.hpp"
#include "fengchi/testing/raw_message_helpers.hpp"
#include "fengchi/transport/spsc_ring.hpp"

#include <simdjson.h>

#include <cstring>
#include <thread>

namespace fengchi {
namespace {

using testing::make_view;

void BM_RawMessageViewAsStringView(benchmark::State& state) {
    const char*    payload = "{\"code\":1,\"data\":{\"s\":\"AAPL\",\"type\":\"quote\"}}";
    RawMessageView view    = make_view(payload);

    for (auto _ : state) {
        auto sv = view.as_string_view();
        benchmark::DoNotOptimize(sv.data());
    }
}
BENCHMARK(BM_RawMessageViewAsStringView);

void BM_BuildSubscribeMessage(benchmark::State& state) {
    const std::vector<std::string>      symbols = {"AAPL$US", "TSLA$NASDAQ$US"};
    const std::vector<SubscriptionType> types   = {SubscriptionType::Quote, SubscriptionType::Depth};
    const ITickProtocol                 protocol;

    for (auto _ : state) {
        std::string json = protocol.subscribe(symbols, types);
        benchmark::DoNotOptimize(json.data());
    }
}
BENCHMARK(BM_BuildSubscribeMessage);

void BM_ParseQuoteWithJsonParser(benchmark::State& state) {
    constexpr std::string_view payload =
        R"({"code":1,"data":{"s":"AAPL","r":"US","ld":225.215,"v":16742235,"t":1731689407000,"type":"quote"}})";
    const RawMessageView view = make_view(payload);
    JsonParser           parser;

    for (auto _ : state) {
        auto result = parser.parse(view);
        benchmark::DoNotOptimize(result.has_value());
    }
    state.SetBytesProcessed(static_cast<std::int64_t>(payload.size()) * state.iterations());
}
BENCHMARK(BM_ParseQuoteWithJsonParser);

void BM_ParseTickWithJsonParser(benchmark::State& state) {
    constexpr std::string_view payload =
        R"({"code":1,"data":{"s":"AAPL","r":"US","ld":225.215,"v":16742235,"t":1731689407000,"e":"NASDAQ","d":2,"te":0,"type":"tick"}})";
    const RawMessageView view = make_view(payload);
    JsonParser           parser;

    for (auto _ : state) {
        auto result = parser.parse(view);
        benchmark::DoNotOptimize(result.has_value());
    }
    state.SetBytesProcessed(static_cast<std::int64_t>(payload.size()) * state.iterations());
}
BENCHMARK(BM_ParseTickWithJsonParser);

void BM_ParseDepthWithJsonParser(benchmark::State& state) {
    constexpr std::string_view payload =
        R"({"code":1,"data":{"s":"AAPL","r":"US","e":"NASDAQ","a":[{"po":1,"p":225.01,"v":10.6023,"o":10.6023}],"b":[{"po":1,"p":225,"v":20.9758,"o":20.9758}],"type":"depth"}})";
    const RawMessageView view = make_view(payload);
    JsonParser           parser;

    for (auto _ : state) {
        auto result = parser.parse(view);
        benchmark::DoNotOptimize(result.has_value());
    }
    state.SetBytesProcessed(static_cast<std::int64_t>(payload.size()) * state.iterations());
}
BENCHMARK(BM_ParseDepthWithJsonParser);

void BM_ParseKlineWithJsonParser(benchmark::State& state) {
    constexpr std::string_view payload =
        R"({"code":1,"data":{"tu":157513,"c":225.39,"t":1731660060000,"v":28,"h":225.41,"l":225.24,"o":225.36,"type":"kline@1","s":"AAPL","r":"US","e":"NASDAQ"}})";
    const RawMessageView view = make_view(payload);
    JsonParser           parser;

    for (auto _ : state) {
        auto result = parser.parse(view);
        benchmark::DoNotOptimize(result.has_value());
    }
    state.SetBytesProcessed(static_cast<std::int64_t>(payload.size()) * state.iterations());
}
BENCHMARK(BM_ParseKlineWithJsonParser);

void BM_SpscRingSingleThreadEnqueueDequeue(benchmark::State& state) {
    SpscRing<std::uint64_t, 1024> ring;
    std::uint64_t                 value = 0;

    for (auto _ : state) {
        bool enqueued = ring.enqueue(value);
        bool dequeued = ring.try_dequeue(value);
        benchmark::DoNotOptimize(value);
        benchmark::DoNotOptimize(static_cast<int>(enqueued));
        benchmark::DoNotOptimize(static_cast<int>(dequeued));
    }
}
BENCHMARK(BM_SpscRingSingleThreadEnqueueDequeue);

void BM_SpscRingTwoThreadTransfer(benchmark::State& state) {
    constexpr std::uint64_t kBatch = 1000;

    for (auto _ : state) {
        SpscRing<std::uint64_t, 1024> ring;
        std::atomic<std::uint64_t>    produced{0};
        std::atomic<std::uint64_t>    consumed{0};

        std::thread producer([&] {
            std::uint64_t i = 0;
            while (i < kBatch) {
                if (ring.enqueue(i)) {
                    ++i;
                }
            }
            produced.store(i, std::memory_order_relaxed);
        });

        std::thread consumer([&] {
            std::uint64_t value = 0;
            std::uint64_t count = 0;
            while (count < kBatch) {
                if (ring.try_dequeue(value)) {
                    benchmark::DoNotOptimize(value);
                    ++count;
                }
            }
            consumed.store(count, std::memory_order_relaxed);
        });

        producer.join();
        consumer.join();
        benchmark::DoNotOptimize(produced.load());
        benchmark::DoNotOptimize(consumed.load());
    }

    state.SetItemsProcessed(static_cast<std::int64_t>(kBatch) * state.iterations());
}
BENCHMARK(BM_SpscRingTwoThreadTransfer);

void BM_ExtractUdpPayload(benchmark::State& state) {
    const std::string payload = R"({"code":1,"data":{"s":"AAPL","type":"quote","ld":100.0}})";
    const auto        packet  = testing::build_udp_packet(payload);

    for (auto _ : state) {
        auto view = extract_udp_payload(packet.data(), packet.size());
        benchmark::DoNotOptimize(view.data);
    }
    state.SetBytesProcessed(static_cast<std::int64_t>(packet.size()) * state.iterations());
}
BENCHMARK(BM_ExtractUdpPayload);

} // namespace
} // namespace fengchi

BENCHMARK_MAIN();
