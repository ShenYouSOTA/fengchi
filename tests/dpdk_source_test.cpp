#include "fengchi/source/dpdk_packet_utils.hpp"
#include "fengchi/source/dpdk_pcap_source.hpp"
#include "fengchi/source/dpdk_source_config.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace fengchi {
namespace {

// Build a minimal Ethernet/IPv4/UDP packet with the given payload and write it
// to a pcap file.
void write_test_pcap(const std::string& path, const std::vector<std::string>& payloads) {
    constexpr std::uint32_t kMagic        = 0xA1B2C3D4;
    constexpr std::uint16_t kVersionMajor = 2;
    constexpr std::uint16_t kVersionMinor = 4;
    constexpr std::uint32_t kLinkTypeEth  = 1;

    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(&kMagic), sizeof(kMagic));
    f.write(reinterpret_cast<const char*>(&kVersionMajor), sizeof(kVersionMajor));
    f.write(reinterpret_cast<const char*>(&kVersionMinor), sizeof(kVersionMinor));
    std::uint32_t zero    = 0;
    std::uint32_t snaplen = 65535;
    f.write(reinterpret_cast<const char*>(&zero), sizeof(zero));
    f.write(reinterpret_cast<const char*>(&zero), sizeof(zero));
    f.write(reinterpret_cast<const char*>(&snaplen), sizeof(snaplen));
    f.write(reinterpret_cast<const char*>(&kLinkTypeEth), sizeof(kLinkTypeEth));

    for (std::size_t i = 0; i < payloads.size(); ++i) {
        const auto&       payload = payloads[i];
        std::vector<char> packet;

        // Ethernet header
        packet.insert(packet.end(), 6, 0);
        packet.insert(packet.end(), 6, 0);
        packet.push_back(static_cast<char>(0x08));
        packet.push_back(static_cast<char>(0x00));

        // IPv4 header
        std::uint16_t total_len = 20 + 8 + static_cast<std::uint16_t>(payload.size());
        packet.push_back(static_cast<char>(0x45));
        packet.push_back(0);
        packet.push_back(static_cast<char>(total_len >> 8));
        packet.push_back(static_cast<char>(total_len & 0xFF));
        packet.insert(packet.end(), 2, 0);
        packet.insert(packet.end(), 2, 0);
        packet.push_back(64);
        packet.push_back(17);
        packet.insert(packet.end(), 2, 0);
        packet.push_back(static_cast<char>(192));
        packet.push_back(static_cast<char>(168));
        packet.push_back(1);
        packet.push_back(1);
        packet.push_back(static_cast<char>(192));
        packet.push_back(static_cast<char>(168));
        packet.push_back(2);
        packet.push_back(2);

        // UDP header
        packet.push_back(static_cast<char>(12345 >> 8));
        packet.push_back(static_cast<char>(12345 & 0xFF));
        packet.push_back(static_cast<char>(54321 >> 8));
        packet.push_back(static_cast<char>(54321 & 0xFF));
        std::uint16_t udp_len = 8 + static_cast<std::uint16_t>(payload.size());
        packet.push_back(static_cast<char>(udp_len >> 8));
        packet.push_back(static_cast<char>(udp_len & 0xFF));
        packet.insert(packet.end(), 2, 0);

        packet.insert(packet.end(), payload.begin(), payload.end());

        std::uint32_t ts_sec   = static_cast<std::uint32_t>(i);
        std::uint32_t ts_usec  = 0;
        std::uint32_t incl_len = static_cast<std::uint32_t>(packet.size());
        std::uint32_t orig_len = incl_len;
        f.write(reinterpret_cast<const char*>(&ts_sec), sizeof(ts_sec));
        f.write(reinterpret_cast<const char*>(&ts_usec), sizeof(ts_usec));
        f.write(reinterpret_cast<const char*>(&incl_len), sizeof(incl_len));
        f.write(reinterpret_cast<const char*>(&orig_len), sizeof(orig_len));
        f.write(packet.data(), packet.size());
    }
}

TEST(DpdkPacketUtils, ExtractsUdpPayloadFromValidPacket) {
    const std::string        payload   = R"({"code":1,"data":{"type":"quote"}})";
    std::vector<std::string> payloads  = {payload};
    const std::string        pcap_path = "/tmp/fengchi_dpdk_extract_test.pcap";
    write_test_pcap(pcap_path, payloads);

    // Read back the single packet from the pcap file and test extraction.
    std::ifstream f(pcap_path, std::ios::binary);
    f.seekg(24); // skip global header
    std::uint32_t incl_len = 0;
    f.seekg(8, std::ios::cur); // skip ts_sec/ts_usec
    f.read(reinterpret_cast<char*>(&incl_len), sizeof(incl_len));
    std::vector<char> packet(incl_len);
    f.seekg(4, std::ios::cur); // skip orig_len
    f.read(packet.data(), incl_len);

    const auto view = extract_udp_payload(reinterpret_cast<const std::uint8_t*>(packet.data()), packet.size());

    ASSERT_FALSE(view.empty());
    EXPECT_EQ(view.size, payload.size());
    EXPECT_EQ(std::string_view{view.as_string_view()}, payload);
}

TEST(DpdkPacketUtils, ReturnsEmptyForTruncatedPacket) {
    const std::uint8_t data[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x08, 0x00};
    const auto         view   = extract_udp_payload(data, sizeof(data));
    EXPECT_TRUE(view.empty());
}

TEST(DpdkPacketUtils, ReturnsEmptyForNonUdp) {
    std::vector<std::uint8_t> data(42, 0);
    data[12]        = 0x08;
    data[13]        = 0x00;
    data[14]        = 0x45;
    data[23]        = 6; // TCP instead of UDP
    const auto view = extract_udp_payload(data.data(), data.size());
    EXPECT_TRUE(view.empty());
}

TEST(DpdkPcapSource, ReplaysPcapAndDeliversPayloads) {
    const std::string        pcap_path = "/tmp/fengchi_dpdk_test.pcap";
    std::vector<std::string> payloads  = {
        R"({"code":1,"data":{"s":"AAPL","type":"quote","ld":100.0}})",
        R"({"code":1,"data":{"s":"AAPL","type":"quote","ld":101.0}})",
    };
    write_test_pcap(pcap_path, payloads);

    DpdkSourceConfig cfg;
    cfg.pcap_file      = pcap_path;
    cfg.mbuf_pool_size = 1024;
    cfg.mbuf_size      = 2048;

    DpdkPcapSource           source(cfg);
    std::atomic<std::size_t> count{0};
    source.set_message_handler([&count](const RawMessageView& /*msg*/) { ++count; });

    ASSERT_TRUE(source.start());
    std::this_thread::sleep_for(std::chrono::milliseconds{200});
    source.stop();

    EXPECT_EQ(count.load(), payloads.size());
}

} // namespace
} // namespace fengchi
