#pragma once

#include "fengchi/common/market_data.hpp"
#include "fengchi/common/raw_message.hpp"
#include "fengchi/consumer/consumer.hpp"
#include "fengchi/parser/iparser.hpp"
#include "fengchi/source/isource.hpp"
#include "fengchi/source/source_config.hpp"
#include "fengchi/telemetry/metrics_registry.hpp"
#include "fengchi/transport/spsc_ring.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

namespace fengchi {

/**
 * Orchestrates a single source → parser → ring → consumer pipeline.
 *
 * This is a deep module: callers inject any ISource, IParser, and IConsumer
 * adapters and a single run_for() call executes the entire end-to-end lifecycle.
 * The complexity of thread management, message counting, and backpressure
 * (enqueue drops) is hidden behind a small interface.
 */
template <typename Ring> class Pipeline {
  public:
    /**
     * Counters collected while the pipeline is running.
     * All fields are atomic because they are updated from the source thread
     * and may be read from the caller thread after stop().
     */
    struct Counters {
        std::atomic<std::uint64_t> message_count{0};
        std::atomic<std::uint64_t> parse_failure_count{0};
        std::atomic<std::uint64_t> enqueue_drop_count{0};
    };

    /**
     * Construct a pipeline that wires the given source, parser, ring, and
     * consumer together.
     *
     * All references must outlive the pipeline. The ring must satisfy the
     * SpscRing interface (enqueue / try_dequeue).
     */
    Pipeline(ISource& source, IParser& parser, Ring& ring, IConsumer& consumer, MetricsRegistry* telemetry = nullptr)
        : source_(source), parser_(parser), ring_(ring), consumer_(consumer), telemetry_(telemetry) {}

    Pipeline(const Pipeline&)            = delete;
    Pipeline& operator=(const Pipeline&) = delete;

    /**
     * Run the pipeline for a fixed duration.
     *
     * The sequence is:
     *   1. Install the source message handler.
     *   2. Start the source.
     *   3. Optionally subscribe to symbols/types.
     *   4. Start the consumer thread.
     *   5. Wait for the requested duration or until stop() is requested.
     *   6. Stop the source and join the consumer thread.
     *
     * Returns true if the source started successfully. The caller can inspect
     * counters() after the run to see message, parse failure, and drop counts.
     */
    [[nodiscard]] bool run_for(std::chrono::seconds duration, const std::vector<std::string>& symbols = {},
                               const std::vector<SubscriptionType>& types = {}) {
        // Install the hot path: parse, then enqueue successful parses into the
        // ring. Counters are updated without locks because they are atomic.
        source_.set_message_handler([this](const RawMessageView& raw) {
            ++counters_.message_count;
            if (telemetry_ != nullptr) {
                telemetry_->record_packet_received();
            }

            const auto parse_start = std::chrono::steady_clock::now();
            auto       result      = parser_.parse(raw);
            const auto parse_end   = std::chrono::steady_clock::now();

            if (telemetry_ != nullptr) {
                const double parse_us = std::chrono::duration<double, std::micro>(parse_end - parse_start).count();
                telemetry_->record_parse_latency_us(parse_us);
                telemetry_->record_ring_usage_ratio(static_cast<double>(ring_.size()) / ring_.effective_capacity());
            }

            if (!result) {
                ++counters_.parse_failure_count;
                if (telemetry_ != nullptr) {
                    telemetry_->record_parse_failure();
                }
                return;
            }

            if (!ring_.enqueue(*result)) {
                ++counters_.enqueue_drop_count;
                if (telemetry_ != nullptr) {
                    telemetry_->record_enqueue_drop();
                }
            }
        });

        if (!source_.start()) {
            return false;
        }

        // Live sources require an explicit subscription; replay sources do not.
        if (!symbols.empty() && !types.empty()) {
            if (!source_.subscribe(symbols, types)) {
                source_.stop();
                return false;
            }
        }

        running_.store(true, std::memory_order_release);
        consumer_thread_ = std::thread([this] { run_consumer(); });

        std::unique_lock<std::mutex> lock(run_mutex_);
        run_cv_.wait_for(lock, duration, [this] { return stop_requested_.load(std::memory_order_acquire); });

        stop();
        return true;
    }

    /**
     * Stop the pipeline and block until the consumer thread exits.
     * This is idempotent; it is also called automatically by run_for().
     */
    void stop() {
        std::call_once(stop_once_, [this] {
            stop_requested_.store(true, std::memory_order_release);
            running_.store(false, std::memory_order_release);
            source_.stop();
            if (consumer_thread_.joinable()) {
                consumer_thread_.join();
            }
            run_cv_.notify_all();
            // Drain any remaining items after the source has stopped.
            drain_ring();
        });
    }

    /**
     * Read-only access to the collected counters.
     */
    [[nodiscard]] const Counters& counters() const noexcept { return counters_; }

  private:
    /**
     * Consumer thread body. Spins on the ring, yielding when empty.
     * After stop() is requested it drains the remaining items.
     */
    void run_consumer() {
        while (running_.load(std::memory_order_acquire)) {
            MarketDataPacket packet;
            if (ring_.try_dequeue(packet)) {
                consumer_.on_data(packet);
                if (telemetry_ != nullptr) {
                    telemetry_->record_packet_consumed();
                }
            } else {
                consumer_.on_idle();
                std::this_thread::yield();
            }
        }
        drain_ring();
    }

    /**
     * Pull every remaining packet from the ring and deliver it to the consumer.
     * Called both from stop() and at the end of run_consumer() to ensure no
     * parsed packets are lost between the producer stopping and the consumer
     * joining.
     */
    void drain_ring() {
        MarketDataPacket packet;
        while (ring_.try_dequeue(packet)) {
            consumer_.on_data(packet);
        }
    }

    ISource&                source_;
    IParser&                parser_;
    Ring&                   ring_;
    IConsumer&              consumer_;
    MetricsRegistry*        telemetry_ = nullptr;
    Counters                counters_;
    std::atomic<bool>       running_{false};
    std::atomic<bool>       stop_requested_{false};
    std::thread             consumer_thread_;
    std::once_flag          stop_once_;
    std::mutex              run_mutex_;
    std::condition_variable run_cv_;
};

} // namespace fengchi
