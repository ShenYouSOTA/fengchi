#pragma once

#include "fengchi/common/raw_message.hpp"
#include "fengchi/source/dpdk_eal_context.hpp"
#include "fengchi/source/dpdk_pcap_port.hpp"
#include "fengchi/source/dpdk_source_config.hpp"
#include "fengchi/source/isource.hpp"
#include "fengchi/source/source_config.hpp"

#include <atomic>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

struct rte_mempool;

namespace fengchi {

// A DPDK-based source that replays packets from a pcap file using the
// net_pcap virtual PMD. Intended for WSL2 / cloud VM development and
// correctness validation; it does not perform true kernel bypass on virtual
// devices.
class DpdkPcapSource : public ISource {
  public:
    explicit DpdkPcapSource(DpdkSourceConfig cfg);
    ~DpdkPcapSource();

    DpdkPcapSource(const DpdkPcapSource&)            = delete;
    DpdkPcapSource& operator=(const DpdkPcapSource&) = delete;

    void set_message_handler(SourceMessageHandler handler) override;

    // Initialize EAL, configure the pcap port and start the polling thread.
    // Returns true if the port is ready.
    [[nodiscard]] bool start() override;

    // Stop the polling thread and clean up DPDK resources.
    void stop() override;

    // DPDK pcap replay does not need a subscription; this is a no-op that
    // returns true when running.
    [[nodiscard]] bool subscribe(const std::vector<std::string>&      symbols,
                                 const std::vector<SubscriptionType>& types) override;

    [[nodiscard]] bool running() const noexcept override;

  private:
    void run_poll();

    DpdkSourceConfig     cfg_;
    DpdkEalContext       eal_context_;
    DpdkPcapPort         port_;
    SourceMessageHandler handler_;
    std::mutex           handler_mutex_;

    std::atomic<bool> running_{false};
    std::thread       poll_thread_;
    std::once_flag    stop_once_;
};

} // namespace fengchi
