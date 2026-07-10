#pragma once

#include "fengchi/common/raw_message.hpp"
#include "fengchi/source/isource.hpp"
#include "fengchi/source/itick_protocol.hpp"
#include "fengchi/source/source_config.hpp"

#include <atomic>
#include <condition_variable>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <thread>

// Forward declaration of IXWebSocket so downstream code only pays
// for the include in the implementation translation unit.
namespace ix {
class WebSocket;
} // namespace ix

namespace fengchi {

class MetricsRegistry;

// A non-DPDK market data source that connects to iTick's WebSocket endpoint.
class ITickWebSocketSource : public ISource {
  public:
    explicit ITickWebSocketSource(SourceConfig cfg);
    ~ITickWebSocketSource();

    // Non-copyable; the underlying socket is uniquely owned.
    ITickWebSocketSource(const ITickWebSocketSource&)            = delete;
    ITickWebSocketSource& operator=(const ITickWebSocketSource&) = delete;

    // Install the callback before starting. Must not be changed while running.
    void set_message_handler(SourceMessageHandler handler) override;

    // Optional metrics sink for reconnect counting.
    void set_metrics_registry(MetricsRegistry* telemetry);

    // Establish connection and start background threads (heartbeat + event loop).
    // Returns true if the synchronous connect succeeded and auth was accepted.
    [[nodiscard]] bool start() override;

    // Gracefully stop the source. Blocks until background threads join.
    void stop() override;

    // Send a subscribe message synchronously.
    [[nodiscard]] bool subscribe(const std::vector<std::string>&      symbols,
                                 const std::vector<SubscriptionType>& types) override;

    [[nodiscard]] bool running() const noexcept override;

  private:
    void run_heartbeat();
    void on_message(std::string_view payload);
    void resolve_auth(bool success);

    SourceConfig         cfg_;
    ITickProtocol        protocol_;
    SourceMessageHandler handler_;
    MetricsRegistry*     telemetry_ = nullptr;

    std::unique_ptr<ix::WebSocket> ws_;
    std::atomic<bool>              running_{false};
    std::atomic<bool>              authenticated_{false};
    std::atomic<bool>              first_open_seen_{false};

    std::thread heartbeat_thread_;
    std::mutex  handler_mutex_;

    // Used to wake the heartbeat thread early during stop().
    std::mutex              heartbeat_mutex_;
    std::condition_variable heartbeat_cv_;

    // Synchronization helpers for start()/stop().
    std::promise<bool> auth_promise_;
    std::once_flag     stop_once_;
};

} // namespace fengchi
