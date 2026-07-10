#pragma once

#include "fengchi/source/dpdk_eal_context.hpp"
#include "fengchi/source/dpdk_source_config.hpp"

#include <cstdint>

struct rte_mbuf;
struct rte_mempool;

namespace fengchi {

/**
 * Manages a single DPDK port backed by the net_pcap virtual PMD.
 *
 * This adapter owns the mbuf pool, port configuration, and RX queue setup for a
 * pcap replay source. Separating it from DpdkPcapSource keeps the source
 * focused on message dispatch and lets tests or future sources reuse the port
 * management logic without the polling thread.
 *
 * The adapter is non-copyable because it owns DPDK resources tied to a single
 * port id.
 */
class DpdkPcapPort {
  public:
    /**
     * Construct a port adapter for the given config. The EAL context must
     * already be initialized; the port does not own the EAL lifecycle.
     */
    explicit DpdkPcapPort(const DpdkSourceConfig& cfg, DpdkEalContext& eal);
    ~DpdkPcapPort();

    DpdkPcapPort(const DpdkPcapPort&)            = delete;
    DpdkPcapPort& operator=(const DpdkPcapPort&) = delete;

    /**
     * Configure and start the RX port.
     * Returns false if the port is invalid, the mbuf pool cannot be created,
     * or any DPDK setup step fails.
     */
    [[nodiscard]] bool start();

    /**
     * Stop and close the port, then free the mbuf pool.
     */
    void stop();

    /**
     * Receive up to max_burst packets from the RX queue.
     * The caller is responsible for freeing each returned mbuf with
     * rte_pktmbuf_free().
     *
     * Returns the number of packets actually received (may be zero).
     */
    [[nodiscard]] std::uint16_t receive(struct rte_mbuf** mbufs, std::uint16_t max_burst);

    [[nodiscard]] bool started() const noexcept { return port_started_; }

  private:
    const DpdkSourceConfig& cfg_;
    DpdkEalContext&         eal_;

    struct rte_mempool* mbuf_pool_    = nullptr;
    bool                port_started_ = false;
};

} // namespace fengchi
