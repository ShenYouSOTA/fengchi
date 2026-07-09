#include <benchmark/benchmark.h>

#include "fengchi/common/raw_message.hpp"
#include "fengchi/parser/json_parser.hpp"
#include "fengchi/source/dpdk_packet_utils.hpp"
#include "fengchi/source/source_config.hpp"
#include "fengchi/transport/spsc_ring.hpp"

#include <simdjson.h>

#include <cstring>
#include <thread>

namespace fengchi {
namespace {

RawMessageView make_view(std::string_view payload) {
    RawMessageView view;
    view.data = reinterpret_cast<const std::byte*>(payload.data());
    view.size = payload.size();
    return view;
}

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

    for (auto _ : state) {
        std::string params;
        for (std::size_t i = 0; i < symbols.size(); ++i) {
            if (i > 0) params += ',';
            params += symbols[i];
        }
        std::string types_str;
        for (std::size_t i = 0; i < types.size(); ++i) {
            if (i > 0) types_str += ',';
            types_str += to_string(types[i]);
        }
        std::string json =
            std::string{"{\"ac\":\"subscribe\",\"params\":\""} + params + "\",\"types\":\"" + types_str + "\"}";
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
    // Minimal Ethernet/IPv4/UDP packet carrying a small JSON payload.
    const std::string         payload = R"({"code":1,"data":{"s":"AAPL","type":"quote","ld":100.0}})";
    std::vector<std::uint8_t> packet;
    packet.insert(packet.end(), 6, 0); // dst
    packet.insert(packet.end(), 6, 0); // src
    packet.push_back(0x08);
    packet.push_back(0x00); // ethertype IPv4
    packet.push_back(0x45); // version + IHL
    packet.push_back(0);    // TOS
    const std::uint16_t total_len = 20 + 8 + payload.size();
    packet.push_back(static_cast<std::uint8_t>(total_len >> 8));
    packet.push_back(static_cast<std::uint8_t>(total_len & 0xFF));
    packet.insert(packet.end(), 2, 0); // ID
    packet.insert(packet.end(), 2, 0); // flags/frag
    packet.push_back(64);              // TTL
    packet.push_back(17);              // UDP
    packet.insert(packet.end(), 2, 0); // checksum
    packet.push_back(192);
    packet.push_back(168);
    packet.push_back(1);
    packet.push_back(1);
    packet.push_back(192);
    packet.push_back(168);
    packet.push_back(2);
    packet.push_back(2);
    packet.push_back(static_cast<std::uint8_t>(12345 >> 8));
    packet.push_back(static_cast<std::uint8_t>(12345 & 0xFF));
    packet.push_back(static_cast<std::uint8_t>(54321 >> 8));
    packet.push_back(static_cast<std::uint8_t>(54321 & 0xFF));
    const std::uint16_t udp_len = 8 + payload.size();
    packet.push_back(static_cast<std::uint8_t>(udp_len >> 8));
    packet.push_back(static_cast<std::uint8_t>(udp_len & 0xFF));
    packet.insert(packet.end(), 2, 0); // UDP checksum
    packet.insert(packet.end(), payload.begin(), payload.end());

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
