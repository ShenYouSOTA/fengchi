#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace fengchi {

// Configuration for a DPDK-based source that reads replay packets from a pcap
// file via the net_pcap virtual PMD.
struct DpdkSourceConfig {
    // Path to the pcap file used for RX replay.
    std::string pcap_file;

    // DPDK port id assigned to the virtual device. Usually 0 when only one
    // --vdev is supplied.
    std::uint16_t port_id = 0;

    // RX queue size and burst size for rte_eth_rx_burst.
    std::uint16_t rx_queue_size = 128;
    std::uint16_t burst_size    = 32;

    // Mempool configuration.
    std::size_t mbuf_pool_size = 8192;
    std::size_t mbuf_size      = 2048;

    // Extra EAL arguments appended after the default ones. The default set is
    // built from pcap_file and port_id.
    std::vector<std::string> extra_eal_args;
};

} // namespace fengchi
