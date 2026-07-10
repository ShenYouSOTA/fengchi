#include "fengchi/telemetry/metrics_registry.hpp"

#include <array>
#include <cstdio>
#include <memory>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

namespace fengchi {
namespace {

TEST(Telemetry, CountersIncrement) {
    MetricsRegistry registry;

    registry.record_packet_received();
    registry.record_packet_consumed();
    registry.record_parse_failure();
    registry.record_enqueue_drop();
    registry.record_websocket_reconnect();
    registry.record_parse_latency_us(12.5);
    registry.record_ring_usage_ratio(0.5);

    const auto& c = registry.counters();
    EXPECT_EQ(c.packets_received.load(), 1u);
    EXPECT_EQ(c.packets_consumed.load(), 1u);
    EXPECT_EQ(c.parse_failures.load(), 1u);
    EXPECT_EQ(c.enqueue_drops.load(), 1u);
    EXPECT_EQ(c.websocket_reconnects.load(), 1u);
}

TEST(Telemetry, MultipleObservationsAccumulate) {
    MetricsRegistry registry;

    for (std::uint64_t i = 0; i < 100; ++i) {
        registry.record_packet_received();
        registry.record_packet_consumed();
    }

    const auto& c = registry.counters();
    EXPECT_EQ(c.packets_received.load(), 100u);
    EXPECT_EQ(c.packets_consumed.load(), 100u);
}

TEST(Telemetry, PrometheusEndpointExposesMetrics) {
    MetricsRegistry telemetry{"127.0.0.1:0"};
    (void)telemetry.start();

    const auto ports = telemetry.listen_ports();
    if (ports.empty()) {
        GTEST_SKIP() << "prometheus-cpp not available";
    }

    telemetry.record_packet_received();
    telemetry.record_parse_latency_us(7.0);
    telemetry.record_ring_usage_ratio(0.25);

    const std::string url = "http://127.0.0.1:" + std::to_string(ports.front()) + "/metrics";
    const std::string cmd = "curl -s --max-time 2 " + url;

    struct PcloseDeleter {
        void operator()(FILE* f) const { (void)::pclose(f); }
    };

    std::array<char, 1024>                     buffer{};
    std::string                                output;
    const std::unique_ptr<FILE, PcloseDeleter> pipe{::popen(cmd.c_str(), "r")};
    if (pipe != nullptr) {
        while (std::fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
            output += buffer.data();
        }
    }

    EXPECT_NE(output.find("fengchi_packets_received_total"), std::string::npos);
    EXPECT_NE(output.find("fengchi_parse_latency_us"), std::string::npos);
    EXPECT_NE(output.find("fengchi_ring_usage_ratio"), std::string::npos);
}

} // namespace
} // namespace fengchi
