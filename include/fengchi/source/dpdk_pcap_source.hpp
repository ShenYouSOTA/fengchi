#pragma once

#include "fengchi/common/raw_message.hpp"
#include "fengchi/source/dpdk_source_config.hpp"
#include "fengchi/source/source_config.hpp"

#include <atomic>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

struct rte_mempool;

namespace fengchi {

using SourceMessageHandler = std::function<void(const RawMessageView&)>;

// A DPDK-based source that replays packets from a pcap file using the
// net_pcap virtual PMD. Intended for WSL2 / cloud VM development and
// correctness validation; it does not perform true kernel bypass on virtual
// devices.
class DpdkPcapSource {
  public:
    explicit DpdkPcapSource(DpdkSourceConfig cfg);
    ~DpdkPcapSource();

    DpdkPcapSource(const DpdkPcapSource&)            = delete;
    DpdkPcapSource& operator=(const DpdkPcapSource&) = delete;

    void set_message_handler(SourceMessageHandler handler);

    // Initialize EAL, configure the pcap port and start the polling thread.
    // Returns true if the port is ready.
    [[nodiscard]] bool start();

    // Stop the polling thread and clean up DPDK resources.
    void stop();

    // DPDK pcap replay does not need a subscription; this is a no-op that
    // returns true when running.
    [[nodiscard]] bool subscribe(const std::vector<std::string>& symbols, const std::vector<SubscriptionType>& types);

    [[nodiscard]] bool running() const noexcept;

  private:
    void               run_poll();
    [[nodiscard]] bool init_eal();
    [[nodiscard]] bool init_port();
    void               cleanup();

    DpdkSourceConfig     cfg_;
    SourceMessageHandler handler_;
    std::mutex           handler_mutex_;

    std::atomic<bool> running_{false};
    std::thread       poll_thread_;
    std::once_flag    stop_once_;

    struct rte_mempool* mbuf_pool_       = nullptr;
    bool                eal_initialized_ = false;
    bool                port_started_    = false;
};

} // namespace fengchi
