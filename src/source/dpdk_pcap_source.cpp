#include "fengchi/source/dpdk_pcap_source.hpp"

#include "fengchi/source/dpdk_packet_utils.hpp"

#include <rte_eal.h>
#include <rte_ethdev.h>
#include <rte_mbuf.h>
#include <rte_mempool.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace fengchi {

namespace {

// DPDK EAL is a process-wide singleton; track whether this process already
// went through initialization so that multiple source instances or test cases
// can reuse it without crashing.
std::atomic<bool> g_eal_initialized{false};

constexpr std::uint16_t kDefaultRxRings = 1;
constexpr std::uint16_t kDefaultTxRings = 0;

[[nodiscard]] std::vector<std::string> build_eal_args(const DpdkSourceConfig& cfg) {
    std::vector<std::string> args;
    args.emplace_back("fengchi");
    args.emplace_back("--no-pci");
    args.emplace_back("--no-huge");

    std::string vdev = "net_pcap";
    vdev += std::to_string(cfg.port_id);
    vdev += ",rx_pcap=";
    vdev += cfg.pcap_file;
    args.emplace_back("--vdev=" + vdev);

    for (const auto& extra : cfg.extra_eal_args) {
        args.emplace_back(extra);
    }
    return args;
}

// Helper to keep C-strings alive for the duration of rte_eal_init.
[[nodiscard]] std::vector<std::vector<char>> make_arg_storage(const std::vector<std::string>& args) {
    std::vector<std::vector<char>> storage;
    storage.reserve(args.size());
    for (const auto& arg : args) {
        std::vector<char> buffer(arg.size() + 1, '\0');
        std::copy(arg.begin(), arg.end(), buffer.begin());
        storage.push_back(std::move(buffer));
    }
    return storage;
}

} // namespace

DpdkPcapSource::DpdkPcapSource(DpdkSourceConfig cfg) : cfg_(std::move(cfg)) {}

DpdkPcapSource::~DpdkPcapSource() { stop(); }

void DpdkPcapSource::set_message_handler(SourceMessageHandler handler) {
    std::lock_guard<std::mutex> lock(handler_mutex_);
    handler_ = std::move(handler);
}

bool DpdkPcapSource::running() const noexcept { return running_.load(std::memory_order_acquire); }

bool DpdkPcapSource::start() {
    if (running_.exchange(true)) {
        return true;
    }

    if (!init_eal()) {
        running_.store(false, std::memory_order_release);
        return false;
    }

    if (!init_port()) {
        cleanup();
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
        cleanup();
    });
}

bool DpdkPcapSource::subscribe(const std::vector<std::string>& /*symbols*/,
                               const std::vector<SubscriptionType>& /*types*/) {
    return running();
}

bool DpdkPcapSource::init_eal() {
    if (g_eal_initialized.load(std::memory_order_acquire)) {
        eal_initialized_ = true;
        return true;
    }

    const std::vector<std::string> args    = build_eal_args(cfg_);
    std::vector<std::vector<char>> storage = make_arg_storage(args);

    std::vector<char*> argv;
    argv.reserve(storage.size());
    for (auto& buffer : storage) {
        argv.push_back(buffer.data());
    }

    int       argc = static_cast<int>(argv.size());
    const int ret  = rte_eal_init(argc, argv.data());
    if (ret < 0 && rte_errno != 0) {
        std::fprintf(stderr, "[dpdk] rte_eal_init failed: %s\n", rte_strerror(rte_errno));
        return false;
    }

    g_eal_initialized.store(true, std::memory_order_release);
    eal_initialized_ = true;
    return true;
}

bool DpdkPcapSource::init_port() {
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

void DpdkPcapSource::run_poll() {
    constexpr std::uint16_t kBurstSize = 32;
    struct rte_mbuf*        mbufs[kBurstSize]{};

    while (running_.load(std::memory_order_acquire)) {
        const std::uint16_t nb_rx = rte_eth_rx_burst(cfg_.port_id, 0, mbufs, kBurstSize);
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

void DpdkPcapSource::cleanup() {
    if (port_started_) {
        rte_eth_dev_stop(cfg_.port_id);
        rte_eth_dev_close(cfg_.port_id);
        port_started_ = false;
    }
    if (mbuf_pool_ != nullptr) {
        rte_mempool_free(mbuf_pool_);
        mbuf_pool_ = nullptr;
    }
    // EAL cleanup is intentionally skipped because it is process-wide and may
    // be reused by other source instances or test cases in the same process.
}

} // namespace fengchi
