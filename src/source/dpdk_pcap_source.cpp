#include "fengchi/source/dpdk_pcap_source.hpp"

#include "fengchi/source/dpdk_packet_utils.hpp"

#include <rte_mbuf.h>

#include <cstdio>
#include <thread>

namespace fengchi {

DpdkPcapSource::DpdkPcapSource(DpdkSourceConfig cfg)
    : cfg_(std::move(cfg)), port_(cfg_, eal_context_) {}

DpdkPcapSource::~DpdkPcapSource() { stop(); }

void DpdkPcapSource::set_message_handler(SourceMessageHandler handler) {
    std::lock_guard<std::mutex> lock(handler_mutex_);
    handler_ = std::move(handler);
}

bool DpdkPcapSource::running() const noexcept { return running_.load(std::memory_order_acquire); }

bool DpdkPcapSource::start() {
    if (running_.exchange(true)) {
        return true; // already running
    }

    // Initialize the process-wide EAL before touching any DPDK device.
    if (!eal_context_.initialize(cfg_)) {
        running_.store(false, std::memory_order_release);
        return false;
    }

    // Configure and start the virtual pcap port.
    if (!port_.start()) {
        running_.store(false, std::memory_order_release);
        return false;
    }

    poll_thread_ = std::thread([this] { run_poll(); });
    return true;
}

void DpdkPcapSource::stop() {
    std::call_once(stop_once_, [this] {
        running_.store(false, std::memory_order_release);
        if (poll_thread_.joinable()) {
            poll_thread_.join();
        }
        port_.stop();
    });
}

bool DpdkPcapSource::subscribe(const std::vector<std::string>& /*symbols*/,
                               const std::vector<SubscriptionType>& /*types*/) {
    return running();
}

void DpdkPcapSource::run_poll() {
    constexpr std::uint16_t kBurstSize = 32;
    struct rte_mbuf*        mbufs[kBurstSize]{};

    while (running_.load(std::memory_order_acquire)) {
        // Receive a burst from the virtual pcap port. The port adapter hides
        // the rte_eth_rx_burst() call and mbuf ownership details.
        const std::uint16_t nb_rx = port_.receive(mbufs, kBurstSize);
        if (nb_rx == 0) {
            // For pcap replay, a brief yield avoids busy spinning when no
            // more packets are available in the current file read.
            std::this_thread::yield();
            continue;
        }

        SourceMessageHandler local_handler;
        {
            std::lock_guard<std::mutex> lock(handler_mutex_);
            local_handler = handler_;
        }

        for (std::uint16_t i = 0; i < nb_rx; ++i) {
            struct rte_mbuf* mbuf = mbufs[i];
            if (mbuf == nullptr) continue;

            const std::size_t data_len = rte_pktmbuf_data_len(mbuf);
            const uint8_t*    data     = rte_pktmbuf_mtod(mbuf, const uint8_t*);

            if (local_handler) {
                RawMessageView view = extract_udp_payload(data, data_len);
                if (!view.empty()) {
                    view.received_ns = 0; // TODO: use DPDK cycles or TSC for real HW
                    local_handler(view);
                }
            }

            rte_pktmbuf_free(mbuf);
        }
    }
}

} // namespace fengchi
