#include <benchmark/benchmark.h>

#include "fengchi/common/raw_message.hpp"
#include "fengchi/source/source_config.hpp"

#include <simdjson.h>

#include <string>

namespace fengchi {
namespace {

void BM_RawMessageViewAsStringView(benchmark::State& state) {
    const char* payload = "{\"code\":1,\"data\":{\"s\":\"AAPL\",\"type\":\"quote\"}}";
    RawMessageView view;
    view.data = reinterpret_cast<const std::byte*>(payload);
    view.size = std::strlen(payload);

    for (auto _ : state) {
        auto sv = view.as_string_view();
        benchmark::DoNotOptimize(sv.data());
    }
}
BENCHMARK(BM_RawMessageViewAsStringView);

void BM_BuildSubscribeMessage(benchmark::State& state) {
    const std::vector<std::string> symbols = {"AAPL$US", "TSLA$NASDAQ$US"};
    const std::vector<SubscriptionType> types = {SubscriptionType::Quote, SubscriptionType::Depth};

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
        std::string json = std::string{"{\"ac\":\"subscribe\",\"params\":\""} + params +
                           "\",\"types\":\"" + types_str + "\"}";
        benchmark::DoNotOptimize(json.data());
    }
}
BENCHMARK(BM_BuildSubscribeMessage);

void BM_ParseQuoteWithSimdjson(benchmark::State& state) {
    constexpr std::string_view payload =
        R"({"code":1,"data":{"s":"AAPL","r":"US","ld":225.215,"v":16742235,"t":1731689407000,"type":"quote"}})";

    simdjson::ondemand::parser parser;
    for (auto _ : state) {
        simdjson::padded_string padded{payload};
        auto doc = parser.iterate(padded);
        auto data = doc["data"];
        std::string_view symbol = data["s"];
        std::string_view type   = data["type"];
        benchmark::DoNotOptimize(symbol.data());
        benchmark::DoNotOptimize(type.data());
    }
}
BENCHMARK(BM_ParseQuoteWithSimdjson);

} // namespace
} // namespace fengchi

BENCHMARK_MAIN();
