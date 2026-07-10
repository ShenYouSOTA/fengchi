#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace fengchi {
namespace testing {

/**
 * Build a minimal Ethernet/IPv4/UDP packet that wraps the given payload.
 *
 * The returned packet is sufficient for `extract_udp_payload()` and for
 * replay through DPDK's net_pcap virtual PMD. IP and UDP checksums are left
 * zeroed because the current extraction path does not validate them.
 */
[[nodiscard]] std::vector<std::uint8_t> build_udp_packet(std::string_view payload);

/**
 * Write a pcap file containing one UDP packet per payload.
 *
 * Each payload is wrapped with a minimal Ethernet/IPv4/UDP header. Timestamps
 * are synthetic (0, 1, 2, ... seconds) and only serve to keep the file valid.
 */
void write_pcap(const std::string& path, const std::vector<std::string>& payloads);

} // namespace testing
} // namespace fengchi
