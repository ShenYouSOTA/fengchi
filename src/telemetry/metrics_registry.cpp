#include "fengchi/telemetry/metrics_registry.hpp"

#if FENGCHI_HAS_PROMETHEUS
#include <prometheus/counter.h>
#include <prometheus/exposer.h>
#include <prometheus/gauge.h>
#include <prometheus/histogram.h>
#include <prometheus/registry.h>
#endif

#include <vector>

namespace fengchi {

class MetricsRegistry::Impl {
  public:
    explicit Impl(std::string bind_address)
#if FENGCHI_HAS_PROMETHEUS
        : bind_address_(std::move(bind_address)), registry_(std::make_shared<prometheus::Registry>()),
          packets_received_(prometheus::BuildCounter()
                                .Name("fengchi_packets_received_total")
                                .Help("Total raw messages received from the source")
                                .Register(*registry_)
                                .Add({})),
          packets_consumed_(prometheus::BuildCounter()
                                .Name("fengchi_packets_consumed_total")
                                .Help("Total normalized messages delivered to the consumer")
                                .Register(*registry_)
                                .Add({})),
          parse_failures_(prometheus::BuildCounter()
                              .Name("fengchi_parse_failures_total")
                              .Help("Total messages that failed protocol parsing")
                              .Register(*registry_)
                              .Add({})),
          enqueue_drops_(prometheus::BuildCounter()
                             .Name("fengchi_enqueue_drops_total")
                             .Help("Total messages dropped because the ring was full")
                             .Register(*registry_)
                             .Add({})),
          websocket_reconnects_(prometheus::BuildCounter()
                                    .Name("fengchi_websocket_reconnects_total")
                                    .Help("Total WebSocket reconnect events")
                                    .Register(*registry_)
                                    .Add({})),
          parse_latency_us_(
              prometheus::BuildHistogram()
                  .Name("fengchi_parse_latency_us")
                  .Help("Protocol parsing latency in microseconds")
                  .Register(*registry_)
                  .Add({}, prometheus::Histogram::BucketBoundaries{1, 5, 10, 25, 50, 100, 250, 500, 1000, 10000})),
          ring_usage_ratio_(prometheus::BuildGauge()
                                .Name("fengchi_ring_usage_ratio")
                                .Help("Current SPSC ring utilization (0..1)")
                                .Register(*registry_)
                                .Add({}))
#endif
    {
    }

    void start() {
#if FENGCHI_HAS_PROMETHEUS
        if (exposer_ == nullptr) {
            exposer_ = std::make_unique<prometheus::Exposer>(bind_address_, 1);
            exposer_->RegisterCollectable(registry_);
        }
#endif
    }

    void record_packet_received() {
        ++counters_.packets_received;
#if FENGCHI_HAS_PROMETHEUS
        packets_received_.Increment();
#endif
    }

    void record_packet_consumed() {
        ++counters_.packets_consumed;
#if FENGCHI_HAS_PROMETHEUS
        packets_consumed_.Increment();
#endif
    }

    void record_parse_failure() {
        ++counters_.parse_failures;
#if FENGCHI_HAS_PROMETHEUS
        parse_failures_.Increment();
#endif
    }

    void record_enqueue_drop() {
        ++counters_.enqueue_drops;
#if FENGCHI_HAS_PROMETHEUS
        enqueue_drops_.Increment();
#endif
    }

    void record_parse_latency_us(double us) {
#if FENGCHI_HAS_PROMETHEUS
        parse_latency_us_.Observe(us);
#endif
    }

    void record_ring_usage_ratio(double ratio) {
#if FENGCHI_HAS_PROMETHEUS
        ring_usage_ratio_.Set(ratio);
#endif
    }

    void record_websocket_reconnect() {
        ++counters_.websocket_reconnects;
#if FENGCHI_HAS_PROMETHEUS
        websocket_reconnects_.Increment();
#endif
    }

    [[nodiscard]] std::vector<int> listen_ports() const {
        std::vector<int> ports;
#if FENGCHI_HAS_PROMETHEUS
        if (exposer_ != nullptr) {
            ports = exposer_->GetListeningPorts();
        }
#endif
        return ports;
    }

    [[nodiscard]] const TelemetryCounters& counters() const noexcept { return counters_; }

  private:
    TelemetryCounters counters_;
#if FENGCHI_HAS_PROMETHEUS
    std::string                           bind_address_;
    std::shared_ptr<prometheus::Registry> registry_;
    std::unique_ptr<prometheus::Exposer>  exposer_;
    prometheus::Counter&                  packets_received_;
    prometheus::Counter&                  packets_consumed_;
    prometheus::Counter&                  parse_failures_;
    prometheus::Counter&                  enqueue_drops_;
    prometheus::Counter&                  websocket_reconnects_;
    prometheus::Histogram&                parse_latency_us_;
    prometheus::Gauge&                    ring_usage_ratio_;
#endif
};

MetricsRegistry::MetricsRegistry(std::string bind_address) : impl_(std::make_unique<Impl>(std::move(bind_address))) {}

MetricsRegistry::~MetricsRegistry() = default;

bool MetricsRegistry::start() {
    impl_->start();
    return true;
}

void MetricsRegistry::record_packet_received() { impl_->record_packet_received(); }

void MetricsRegistry::record_packet_consumed() { impl_->record_packet_consumed(); }

void MetricsRegistry::record_parse_failure() { impl_->record_parse_failure(); }

void MetricsRegistry::record_enqueue_drop() { impl_->record_enqueue_drop(); }

void MetricsRegistry::record_parse_latency_us(double us) { impl_->record_parse_latency_us(us); }

void MetricsRegistry::record_ring_usage_ratio(double ratio) { impl_->record_ring_usage_ratio(ratio); }

void MetricsRegistry::record_websocket_reconnect() { impl_->record_websocket_reconnect(); }

std::vector<int> MetricsRegistry::listen_ports() const { return impl_->listen_ports(); }

const TelemetryCounters& MetricsRegistry::counters() const noexcept { return impl_->counters(); }

} // namespace fengchi
