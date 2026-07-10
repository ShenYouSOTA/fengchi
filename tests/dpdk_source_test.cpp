#include "fengchi/source/dpdk_packet_utils.hpp"
#include "fengchi/source/dpdk_pcap_source.hpp"
#include "fengchi/source/dpdk_source_config.hpp"
#include "fengchi/testing/pcap_builder.hpp"
#include "testing/temp_file.hpp"
#include "testing/wait_utils.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace fengchi {
namespace {

// Fork-based helper so that DPDK EAL init failure tests do not pollute the
// process-wide singleton state used by the successful replay test below.
void run_in_child_process(std::function<void()> test_body) {
    pid_t pid = ::fork();
    ASSERT_GE(pid, 0) << "fork failed";
    if (pid == 0) {
        test_body();
        std::_Exit(0);
    }
    int status = 0;
    ASSERT_EQ(::waitpid(pid, &status, 0), pid);
    EXPECT_TRUE(WIFEXITED(status) && WEXITSTATUS(status) == 0)
        << "child process failed with status " << WEXITSTATUS(status);
}

TEST(DpdkEalContext, FailsWithInvalidArgs) {
    pid_t pid = ::fork();
    ASSERT_GE(pid, 0) << "fork failed";
    if (pid == 0) {
        DpdkSourceConfig cfg;
        cfg.pcap_file      = "/dev/null";
        cfg.extra_eal_args = {"--invalid-eal-arg-xyz"};
        DpdkPcapSource source(cfg);
        if (source.start()) {
            std::_Exit(1);
        }
        std::_Exit(0);
    }
    int status = 0;
    ASSERT_EQ(::waitpid(pid, &status, 0), pid);
    EXPECT_TRUE(WIFEXITED(status)) << "DPDK child terminated abnormally";
    EXPECT_NE(WEXITSTATUS(status), 1) << "source started successfully despite invalid EAL args";
}

TEST(DpdkPcapSource, RejectsMissingPcapFile) {
    run_in_child_process([] {
        DpdkSourceConfig cfg;
        cfg.pcap_file = "/nonexistent/fengchi_test.pcap";
        DpdkPcapSource source(cfg);
        if (source.start()) {
            std::_Exit(1);
        }
    });
}

TEST(DpdkPacketUtils, ExtractsUdpPayloadFromValidPacket) {
    const std::string payload = R"({"code":1,"data":{"type":"quote"}})";
    const auto        packet  = testing::build_udp_packet(payload);

    const auto view = extract_udp_payload(packet.data(), packet.size());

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
    testing::TempFile pcap_file{"fengchi_dpdk_test"};

    std::vector<std::string> payloads = {
        R"({"code":1,"data":{"s":"AAPL","type":"quote","ld":100.0}})",
        R"({"code":1,"data":{"s":"AAPL","type":"quote","ld":101.0}})",
    };
    testing::write_pcap(pcap_file.path(), payloads);

    DpdkSourceConfig cfg;
    cfg.pcap_file      = pcap_file.path();
    cfg.mbuf_pool_size = 1024;
    cfg.mbuf_size      = 2048;

    DpdkPcapSource           source(cfg);
    std::atomic<std::size_t> count{0};
    source.set_message_handler([&count](const RawMessageView& /*msg*/) { ++count; });

    ASSERT_TRUE(source.start());
    EXPECT_TRUE(testing::WaitUntil([&count] { return count.load() == 2u; }, std::chrono::milliseconds{1000}));
    source.stop();

    EXPECT_EQ(count.load(), payloads.size());
}

} // namespace
} // namespace fengchi
