#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#if __has_include(<prometheus/counter.h>)
#ifndef FENGCHI_HAS_PROMETHEUS
#define FENGCHI_HAS_PROMETHEUS 1
#endif
#endif

namespace fengchi {

struct TelemetryCounters {
    std::atomic<std::uint64_t> packets_received{0};
    std::atomic<std::uint64_t> packets_consumed{0};
    std::atomic<std::uint64_t> parse_failures{0};
    std::atomic<std::uint64_t> enqueue_drops{0};
    std::atomic<std::uint64_t> websocket_reconnects{0};
};

class MetricsRegistry {
  public:
    explicit MetricsRegistry(std::string bind_address = "0.0.0.0:9090");
    ~MetricsRegistry();

    MetricsRegistry(const MetricsRegistry&)            = delete;
    MetricsRegistry& operator=(const MetricsRegistry&) = delete;

    [[nodiscard]] bool start();

    void record_packet_received();
    void record_packet_consumed();
    void record_parse_failure();
    void record_enqueue_drop();
    void record_parse_latency_us(double us);
    void record_ring_usage_ratio(double ratio);
    void record_websocket_reconnect();

    [[nodiscard]] std::vector<int> listen_ports() const;

    [[nodiscard]] const TelemetryCounters& counters() const noexcept;

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace fengchi
