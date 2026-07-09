#pragma once

#include "fengchi/common/raw_message.hpp"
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

// Callback signature used by the source to hand raw messages to consumers.
using SourceMessageHandler = std::function<void(const RawMessageView&)>;

// A non-DPDK market data source that connects to iTick's WebSocket endpoint.
class ITickWebSocketSource {
  public:
    explicit ITickWebSocketSource(SourceConfig cfg);
    ~ITickWebSocketSource();

    // Non-copyable; the underlying socket is uniquely owned.
    ITickWebSocketSource(const ITickWebSocketSource&)            = delete;
    ITickWebSocketSource& operator=(const ITickWebSocketSource&) = delete;

    // Install the callback before starting. Must not be changed while running.
    void set_message_handler(SourceMessageHandler handler);

    // Establish connection and start background threads (heartbeat + event loop).
    // Returns true if the synchronous connect succeeded and auth was accepted.
    [[nodiscard]] bool start();

    // Gracefully stop the source. Blocks until background threads join.
    void stop();

    // Send a subscribe message synchronously.
    [[nodiscard]] bool subscribe(const std::vector<std::string>& symbols, const std::vector<SubscriptionType>& types);

    [[nodiscard]] bool running() const noexcept;

  private:
    void                      run_heartbeat();
    void                      on_message(std::string_view payload);
    void                      resolve_auth(bool success);
    [[nodiscard]] std::string build_subscribe_message(const std::vector<std::string>&      symbols,
                                                      const std::vector<SubscriptionType>& types) const;

    SourceConfig         cfg_;
    SourceMessageHandler handler_;

    std::unique_ptr<ix::WebSocket> ws_;
    std::atomic<bool>              running_{false};
    std::atomic<bool>              authenticated_{false};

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
