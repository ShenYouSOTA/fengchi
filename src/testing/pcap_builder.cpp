#include "fengchi/testing/pcap_builder.hpp"

#include <fstream>

namespace fengchi {
namespace testing {

namespace {

constexpr std::uint32_t kMagic        = 0xA1B2C3D4;
constexpr std::uint16_t kVersionMajor = 2;
constexpr std::uint16_t kVersionMinor = 4;
constexpr std::uint32_t kLinkTypeEth  = 1;

constexpr std::size_t kEthHeaderLen = 14;
constexpr std::size_t kIpHeaderLen  = 20;
constexpr std::size_t kUdpHeaderLen = 8;

} // namespace

std::vector<std::uint8_t> build_udp_packet(std::string_view payload) {
    std::vector<std::uint8_t> packet;
    packet.reserve(kEthHeaderLen + kIpHeaderLen + kUdpHeaderLen + payload.size());

    // Ethernet header: dst(6) + src(6) + ethertype(2)
    packet.insert(packet.end(), 6, 0);
    packet.insert(packet.end(), 6, 0);
    packet.push_back(0x08);
    packet.push_back(0x00);

    // IPv4 header: minimal header, no checksum validation downstream.
    const std::uint16_t total_len = static_cast<std::uint16_t>(kIpHeaderLen + kUdpHeaderLen + payload.size());
    packet.push_back(0x45); // version + IHL
    packet.push_back(0);    // TOS
    packet.push_back(static_cast<std::uint8_t>(total_len >> 8));
    packet.push_back(static_cast<std::uint8_t>(total_len & 0xFF));
    packet.insert(packet.end(), 2, 0); // ID
    packet.insert(packet.end(), 2, 0); // flags/fragment offset
    packet.push_back(64);              // TTL
    packet.push_back(17);              // UDP protocol
    packet.insert(packet.end(), 2, 0); // checksum (zeroed)
    packet.push_back(192);
    packet.push_back(168);
    packet.push_back(1);
    packet.push_back(1); // src IP
    packet.push_back(192);
    packet.push_back(168);
    packet.push_back(2);
    packet.push_back(2); // dst IP

    // UDP header.
    packet.push_back(static_cast<std::uint8_t>(12345 >> 8));
    packet.push_back(static_cast<std::uint8_t>(12345 & 0xFF));
    packet.push_back(static_cast<std::uint8_t>(54321 >> 8));
    packet.push_back(static_cast<std::uint8_t>(54321 & 0xFF));
    const std::uint16_t udp_len = static_cast<std::uint16_t>(kUdpHeaderLen + payload.size());
    packet.push_back(static_cast<std::uint8_t>(udp_len >> 8));
    packet.push_back(static_cast<std::uint8_t>(udp_len & 0xFF));
    packet.insert(packet.end(), 2, 0); // UDP checksum (zeroed)

    packet.insert(packet.end(), payload.begin(), payload.end());
    return packet;
}

void write_pcap(const std::string& path, const std::vector<std::string>& payloads) {
    std::ofstream f(path, std::ios::binary);

    // Global pcap header.
    f.write(reinterpret_cast<const char*>(&kMagic), sizeof(kMagic));
    f.write(reinterpret_cast<const char*>(&kVersionMajor), sizeof(kVersionMajor));
    f.write(reinterpret_cast<const char*>(&kVersionMinor), sizeof(kVersionMinor));
    std::uint32_t thiszone = 0;
    std::uint32_t sigfigs  = 0;
    f.write(reinterpret_cast<const char*>(&thiszone), sizeof(thiszone));
    f.write(reinterpret_cast<const char*>(&sigfigs), sizeof(sigfigs));
    std::uint32_t snaplen = 65535;
    f.write(reinterpret_cast<const char*>(&snaplen), sizeof(snaplen));
    f.write(reinterpret_cast<const char*>(&kLinkTypeEth), sizeof(kLinkTypeEth));

    for (std::size_t i = 0; i < payloads.size(); ++i) {
        const auto packet = build_udp_packet(payloads[i]);

        std::uint32_t ts_sec   = static_cast<std::uint32_t>(i);
        std::uint32_t ts_usec  = 0;
        std::uint32_t incl_len = static_cast<std::uint32_t>(packet.size());
        std::uint32_t orig_len = incl_len;

        f.write(reinterpret_cast<const char*>(&ts_sec), sizeof(ts_sec));
        f.write(reinterpret_cast<const char*>(&ts_usec), sizeof(ts_usec));
        f.write(reinterpret_cast<const char*>(&incl_len), sizeof(incl_len));
        f.write(reinterpret_cast<const char*>(&orig_len), sizeof(orig_len));
        f.write(reinterpret_cast<const char*>(packet.data()), static_cast<std::streamsize>(packet.size()));
    }
}

} // namespace testing
} // namespace fengchi
