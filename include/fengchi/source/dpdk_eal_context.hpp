#pragma once

#include "fengchi/source/dpdk_source_config.hpp"

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace fengchi {

/**
 * Manages the process-wide DPDK Environment Abstraction Layer (EAL) lifecycle.
 *
 * DPDK's EAL is a singleton: rte_eal_init() must be called exactly once per
 * process. This adapter hides that global constraint behind a small interface,
 * making it possible to create and destroy multiple DPDK-based sources in the
 * same process without duplicate initialization attempts.
 *
 * The adapter is non-copyable because the underlying EAL state is uniquely
 * owned by the process.
 */
class DpdkEalContext {
  public:
    DpdkEalContext() = default;

    DpdkEalContext(const DpdkEalContext&)            = delete;
    DpdkEalContext& operator=(const DpdkEalContext&) = delete;

    /**
     * Initialize the DPDK EAL using arguments derived from the supplied config.
     *
     * If the EAL has already been initialized in this process, this call is a
     * no-op and returns true. This makes multiple DpdkPcapSource instances safe.
     *
     * Returns false only if rte_eal_init() itself fails.
     */
    [[nodiscard]] bool initialize(const DpdkSourceConfig& cfg);

    /**
     * Returns true once the EAL has been successfully initialized.
     */
    [[nodiscard]] bool is_initialized() const noexcept;

  private:
    /**
     * Build the argv-style argument list consumed by rte_eal_init().
     * The pcap file is exposed to DPDK via the net_pcap virtual device.
     */
    [[nodiscard]] std::vector<std::string> build_eal_args(const DpdkSourceConfig& cfg) const;

    /**
     * Keep string storage alive while rte_eal_init() parses the argv array.
     */
    [[nodiscard]] std::vector<std::vector<char>> make_arg_storage(const std::vector<std::string>& args) const;

    // Process-wide flag tracking whether the EAL has been initialized.
    static std::atomic<bool> initialized_;
    bool                      local_initialized_ = false;
};

} // namespace fengchi
