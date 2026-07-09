#include "fengchi/source/dpdk_packet_utils.hpp"

namespace fengchi {

RawMessageView extract_udp_payload(const std::uint8_t* data, std::size_t len) noexcept {
    if (data == nullptr || len == 0) {
        return RawMessageView{};
    }

    // Minimal Ethernet header: 14 bytes.
    constexpr std::size_t kEthHeaderLen = 14;
    if (len < kEthHeaderLen) {
        return RawMessageView{};
    }

    // EtherType at offset 12-13 (big-endian).
    const std::uint16_t ethertype = static_cast<std::uint16_t>((data[12] << 8u) | data[13]);
    if (ethertype != 0x0800u) {
        return RawMessageView{};
    }

    // IPv4 header starts at offset 14.
    const std::size_t ip_offset = kEthHeaderLen;
    if (len < ip_offset + 20) {
        return RawMessageView{};
    }

    // IP version must be 4.
    if ((data[ip_offset] >> 4u) != 4u) {
        return RawMessageView{};
    }

    // IHL is lower 4 bits of first byte, in 32-bit words.
    const std::size_t ip_header_len = (data[ip_offset] & 0x0Fu) * 4u;
    if (ip_header_len < 20u || ip_header_len > 60u) {
        return RawMessageView{};
    }

    // Protocol at offset 9 of IP header must be UDP (17).
    if (data[ip_offset + 9u] != 17u) {
        return RawMessageView{};
    }

    // UDP header is 8 bytes after IP header.
    const std::size_t     udp_offset    = ip_offset + ip_header_len;
    constexpr std::size_t kUdpHeaderLen = 8u;
    if (len < udp_offset + kUdpHeaderLen) {
        return RawMessageView{};
    }

    const std::size_t payload_offset = udp_offset + kUdpHeaderLen;
    if (payload_offset >= len) {
        return RawMessageView{};
    }

    RawMessageView view;
    view.data = reinterpret_cast<const std::byte*>(data + payload_offset);
    view.size = len - payload_offset;
    return view;
}

} // namespace fengchi
