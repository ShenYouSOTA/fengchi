#pragma once

#include "fengchi/common/market_data.hpp"
#include "fengchi/consumer/consumer.hpp"

#include <cstdint>
#include <cstdio>

namespace fengchi {

// A simple consumer that prints each received packet and maintains counters.
// Suitable for pipeline bring-up and correctness verification.
class PrintConsumer final : public IConsumer {
  public:
    explicit PrintConsumer(std::uint64_t print_interval = 1) : print_interval_(print_interval) {}

    void on_data(const MarketDataPacket& packet) override;

    void on_idle() override {}

    [[nodiscard]] std::uint64_t received_count() const noexcept { return received_count_; }

    void reset_counters() noexcept { received_count_ = 0; }

  private:
    std::uint64_t received_count_ = 0;
    std::uint64_t print_interval_ = 1;
};

} // namespace fengchi
