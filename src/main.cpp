#include "fengchi/consumer/print_consumer.hpp"
#include "fengchi/parser/json_parser.hpp"
#include "fengchi/source/dpdk_pcap_source.hpp"
#include "fengchi/source/dpdk_source_config.hpp"
#include "fengchi/source/itick_websocket_source.hpp"
#include "fengchi/transport/spsc_ring.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>
#include <thread>

namespace {

using Ring = fengchi::SpscRing<fengchi::MarketDataPacket, 65536>;

struct PipelineCounters {
    std::atomic<std::uint64_t> message_count{0};
    std::atomic<std::uint64_t> parse_failure_count{0};
    std::atomic<std::uint64_t> enqueue_drop_count{0};
};

void run_consumer(Ring& ring, fengchi::IConsumer& consumer, std::atomic<bool>& running) {
    while (running.load(std::memory_order_acquire)) {
        fengchi::MarketDataPacket packet;
        if (ring.try_dequeue(packet)) {
            consumer.on_data(packet);
        } else {
            consumer.on_idle();
            std::this_thread::yield();
        }
    }

    fengchi::MarketDataPacket packet;
    while (ring.try_dequeue(packet)) {
        consumer.on_data(packet);
    }
}

void run_websocket_pipeline(int argc, char** argv) {
    const char* token  = argv[1];
    const char* symbol = (argc >= 3) ? argv[2] : "AAPL$US";

    fengchi::SourceConfig cfg;
    cfg.token   = token;
    cfg.symbols = {symbol};
    cfg.types   = {fengchi::SubscriptionType::Quote};

    fengchi::ITickWebSocketSource source(cfg);
    fengchi::JsonParser           parser;

    auto                   ring = std::make_unique<Ring>();
    fengchi::PrintConsumer consumer{1};
    PipelineCounters       counters;
    std::atomic<bool>      running{true};

    source.set_message_handler([&](const fengchi::RawMessageView& msg) {
        ++counters.message_count;
        auto result = parser.parse(msg);
        if (!result) {
            ++counters.parse_failure_count;
            return;
        }
        if (!ring->enqueue(*result)) {
            ++counters.enqueue_drop_count;
        }
    });

    std::fprintf(stderr, "[fengchi] websocket connecting to %s for %s\n", cfg.endpoint.c_str(), symbol);
    if (!source.start()) {
        std::fprintf(stderr, "[fengchi] failed to connect or authenticate\n");
        running.store(false, std::memory_order_release);
        return;
    }

    if (!source.subscribe(cfg.symbols, cfg.types)) {
        std::fprintf(stderr, "[fengchi] failed to subscribe\n");
        running.store(false, std::memory_order_release);
        source.stop();
        return;
    }

    std::fprintf(stderr, "[fengchi] running for 90 seconds...\n");
    std::thread consumer_thread(run_consumer, std::ref(*ring), std::ref(consumer), std::ref(running));

    std::this_thread::sleep_for(std::chrono::seconds{90});

    running.store(false, std::memory_order_release);
    source.stop();
    if (consumer_thread.joinable()) {
        consumer_thread.join();
    }

    std::fprintf(stderr, "[fengchi] received %llu, parse failures %llu, drops %llu, consumed %llu\n",
                 static_cast<unsigned long long>(counters.message_count.load()),
                 static_cast<unsigned long long>(counters.parse_failure_count.load()),
                 static_cast<unsigned long long>(counters.enqueue_drop_count.load()),
                 static_cast<unsigned long long>(consumer.received_count()));
}

void run_dpdk_pcap_pipeline(const char* pcap_file) {
    std::fprintf(stderr, "[fengchi] entering DPDK pcap pipeline\n");
    fengchi::DpdkSourceConfig cfg;
    cfg.pcap_file = pcap_file;

    fengchi::DpdkPcapSource source(cfg);
    fengchi::JsonParser     parser;

    auto                   ring = std::make_unique<Ring>();
    fengchi::PrintConsumer consumer{1};
    PipelineCounters       counters;
    std::atomic<bool>      running{true};

    source.set_message_handler([&](const fengchi::RawMessageView& msg) {
        ++counters.message_count;
        auto result = parser.parse(msg);
        if (!result) {
            ++counters.parse_failure_count;
            return;
        }
        if (!ring->enqueue(*result)) {
            ++counters.enqueue_drop_count;
        }
    });

    std::fprintf(stderr, "[fengchi] dpdk pcap replay from %s\n", pcap_file);
    if (!source.start()) {
        std::fprintf(stderr, "[fengchi] failed to start DPDK source\n");
        running.store(false, std::memory_order_release);
        return;
    }
    std::fprintf(stderr, "[fengchi] DPDK source started, running for 10 seconds...\n");
    std::thread consumer_thread(run_consumer, std::ref(*ring), std::ref(consumer), std::ref(running));

    std::this_thread::sleep_for(std::chrono::seconds{10});

    running.store(false, std::memory_order_release);
    source.stop();
    if (consumer_thread.joinable()) {
        consumer_thread.join();
    }

    std::fprintf(stderr, "[fengchi] received %llu, parse failures %llu, drops %llu, consumed %llu\n",
                 static_cast<unsigned long long>(counters.message_count.load()),
                 static_cast<unsigned long long>(counters.parse_failure_count.load()),
                 static_cast<unsigned long long>(counters.enqueue_drop_count.load()),
                 static_cast<unsigned long long>(consumer.received_count()));
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage:\n");
        std::fprintf(stderr, "  %s <itick-token> [symbol]          # websocket mode\n", argv[0]);
        std::fprintf(stderr, "  %s --dpdk-pcap <pcap-file>         # dpdk pcap replay mode\n", argv[0]);
        return 1;
    }

    const std::string_view first_arg{argv[1]};
    if (first_arg == "--dpdk-pcap") {
        if (argc < 3) {
            std::fprintf(stderr, "[fengchi] --dpdk-pcap requires a pcap file\n");
            return 1;
        }
        run_dpdk_pcap_pipeline(argv[2]);
        return 0;
    }

    run_websocket_pipeline(argc, argv);
    return 0;
}
