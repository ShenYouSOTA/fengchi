#include "fengchi/source/dpdk_eal_context.hpp"

#include <rte_eal.h>
#include <rte_errno.h>

#include <algorithm>
#include <cstdio>
#include <string>

namespace fengchi {

// Process-wide singleton state. DPDK's EAL must be initialized exactly once
// per process, regardless of how many source instances are created.
std::atomic<bool> DpdkEalContext::initialized_{false};

bool DpdkEalContext::initialize(const DpdkSourceConfig& cfg) {
    // Fast path: if another instance or a previous test already initialized
    // the EAL, mark this context as initialized and return success.
    if (initialized_.load(std::memory_order_acquire)) {
        local_initialized_ = true;
        return true;
    }

    const std::vector<std::string> args    = build_eal_args(cfg);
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

    // Publish success after the EAL call returns. Other instances that race
    // with this one will also see initialized_ == true on their next check.
    initialized_.store(true, std::memory_order_release);
    local_initialized_ = true;
    return true;
}

bool DpdkEalContext::is_initialized() const noexcept {
    return local_initialized_;
}

std::vector<std::string> DpdkEalContext::build_eal_args(const DpdkSourceConfig& cfg) const {
    std::vector<std::string> args;
    args.emplace_back("fengchi");
    args.emplace_back("--no-pci");
    args.emplace_back("--no-huge");

    // Build the net_pcap virtual device string, e.g. net_pcap0,rx_pcap=/path.pcap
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

std::vector<std::vector<char>> DpdkEalContext::make_arg_storage(const std::vector<std::string>& args) const {
    std::vector<std::vector<char>> storage;
    storage.reserve(args.size());
    for (const auto& arg : args) {
        std::vector<char> buffer(arg.size() + 1, '\0');
        std::copy(arg.begin(), arg.end(), buffer.begin());
        storage.push_back(std::move(buffer));
    }
    return storage;
}

} // namespace fengchi
