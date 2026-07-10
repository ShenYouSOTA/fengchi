#include "fengchi/consumer/print_consumer.hpp"
#include "fengchi/parser/json_parser.hpp"
#include "fengchi/pipeline/pipeline.hpp"
#include "fengchi/source/dpdk_pcap_source.hpp"
#include "fengchi/source/dpdk_source_config.hpp"
#include "fengchi/source/itick_websocket_source.hpp"
#include "fengchi/telemetry/metrics_registry.hpp"
#include "fengchi/transport/spsc_ring.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>

namespace {

using Ring = fengchi::SpscRing<fengchi::MarketDataPacket, 65536>;

/**
 * Run the WebSocket pipeline against iTick's free endpoint.
 * The first argument is the API token; the optional second argument is the
 * symbol to subscribe to (defaults to AAPL$US).
 */
void run_websocket_pipeline(int argc, char** argv) {
    const char* token  = argv[1];
    const char* symbol = (argc >= 3) ? argv[2] : "AAPL$US";

    fengchi::SourceConfig cfg;
    cfg.token   = token;
    cfg.symbols = {symbol};
    cfg.types   = {fengchi::SubscriptionType::Quote};

    fengchi::ITickWebSocketSource source(cfg);
    fengchi::JsonParser           parser;
    Ring                          ring;
    fengchi::PrintConsumer        consumer{1};
    fengchi::MetricsRegistry      telemetry;

    source.set_metrics_registry(&telemetry);
    fengchi::Pipeline pipeline(source, parser, ring, consumer, &telemetry);

    std::fprintf(stderr, "[fengchi] websocket connecting to %s for %s\n", cfg.endpoint.c_str(), symbol);
    (void)telemetry.start();
    if (!pipeline.run_for(std::chrono::seconds{90}, cfg.symbols, cfg.types)) {
        std::fprintf(stderr, "[fengchi] failed to connect or subscribe\n");
        return;
    }

    const auto& counters = pipeline.counters();
    std::fprintf(stderr, "[fengchi] received %llu, parse failures %llu, drops %llu, consumed %llu\n",
                 static_cast<unsigned long long>(counters.message_count.load()),
                 static_cast<unsigned long long>(counters.parse_failure_count.load()),
                 static_cast<unsigned long long>(counters.enqueue_drop_count.load()),
                 static_cast<unsigned long long>(consumer.received_count()));
}

/**
 * Run the DPDK pcap replay pipeline.
 * The given pcap file is replayed through the net_pcap virtual PMD for a
 * fixed duration. This mode is intended for local development and correctness
 * validation where no real NIC is available.
 */
void run_dpdk_pcap_pipeline(const char* pcap_file) {
    std::fprintf(stderr, "[fengchi] entering DPDK pcap pipeline\n");

    fengchi::DpdkSourceConfig cfg;
    cfg.pcap_file = pcap_file;

    fengchi::DpdkPcapSource  source(cfg);
    fengchi::JsonParser      parser;
    Ring                     ring;
    fengchi::PrintConsumer   consumer{1};
    fengchi::MetricsRegistry telemetry;

    fengchi::Pipeline pipeline(source, parser, ring, consumer, &telemetry);

    std::fprintf(stderr, "[fengchi] dpdk pcap replay from %s\n", pcap_file);
    (void)telemetry.start();
    if (!pipeline.run_for(std::chrono::seconds{10})) {
        std::fprintf(stderr, "[fengchi] failed to start DPDK source\n");
        return;
    }

    const auto& counters = pipeline.counters();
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
