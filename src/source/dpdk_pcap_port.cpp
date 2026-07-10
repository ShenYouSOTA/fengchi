#include "fengchi/source/dpdk_pcap_port.hpp"

#include <rte_eal.h>
#include <rte_ethdev.h>
#include <rte_mbuf.h>
#include <rte_mempool.h>

#include <cstdio>

namespace fengchi {

namespace {

constexpr std::uint16_t kDefaultRxRings = 1;
constexpr std::uint16_t kDefaultTxRings = 0;

} // namespace

DpdkPcapPort::DpdkPcapPort(const DpdkSourceConfig& cfg, DpdkEalContext& eal) : cfg_(cfg), eal_(eal) {}

DpdkPcapPort::~DpdkPcapPort() { stop(); }

bool DpdkPcapPort::start() {
    if (port_started_) {
        return true;
    }

    if (!rte_eth_dev_is_valid_port(cfg_.port_id)) {
        std::fprintf(stderr, "[dpdk] port %u is not valid\n", cfg_.port_id);
        return false;
    }

    mbuf_pool_ = rte_pktmbuf_pool_create("dpdk_pcap_mbuf_pool", cfg_.mbuf_pool_size,
                                         0, // cache size
                                         0, // priv size
                                         cfg_.mbuf_size, rte_socket_id());
    if (mbuf_pool_ == nullptr) {
        std::fprintf(stderr, "[dpdk] failed to create mbuf pool: %s\n", rte_strerror(rte_errno));
        return false;
    }

    struct rte_eth_conf port_conf{};
    int                 ret = rte_eth_dev_configure(cfg_.port_id, kDefaultRxRings, kDefaultTxRings, &port_conf);
    if (ret < 0) {
        std::fprintf(stderr, "[dpdk] rte_eth_dev_configure failed: %s\n", rte_strerror(-ret));
        return false;
    }

    std::uint16_t nb_rxd = cfg_.rx_queue_size;
    ret                  = rte_eth_dev_adjust_nb_rx_tx_desc(cfg_.port_id, &nb_rxd, nullptr);
    if (ret < 0) {
        std::fprintf(stderr, "[dpdk] rte_eth_dev_adjust_nb_rx_tx_desc failed: %s\n", rte_strerror(-ret));
        return false;
    }

    ret = rte_eth_rx_queue_setup(cfg_.port_id, 0, nb_rxd, rte_eth_dev_socket_id(cfg_.port_id), nullptr, mbuf_pool_);
    if (ret < 0) {
        std::fprintf(stderr, "[dpdk] rte_eth_rx_queue_setup failed: %s\n", rte_strerror(-ret));
        return false;
    }

    ret = rte_eth_dev_start(cfg_.port_id);
    if (ret < 0) {
        std::fprintf(stderr, "[dpdk] rte_eth_dev_start failed: %s\n", rte_strerror(-ret));
        return false;
    }

    port_started_ = true;
    return true;
}

void DpdkPcapPort::stop() {
    if (port_started_) {
        rte_eth_dev_stop(cfg_.port_id);
        rte_eth_dev_close(cfg_.port_id);
        port_started_ = false;
    }
    if (mbuf_pool_ != nullptr) {
        rte_mempool_free(mbuf_pool_);
        mbuf_pool_ = nullptr;
    }
    // EAL cleanup is intentionally skipped because it is process-wide and may be
    // reused by other source instances or test cases in the same process.
}

std::uint16_t DpdkPcapPort::receive(struct rte_mbuf** mbufs, std::uint16_t max_burst) {
    return rte_eth_rx_burst(cfg_.port_id, 0, mbufs, max_burst);
}

} // namespace fengchi
