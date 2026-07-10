#pragma once

#include "fengchi/common/raw_message.hpp"
#include "fengchi/source/isource.hpp"
#include "fengchi/testing/raw_message_helpers.hpp"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace fengchi {
namespace testing {

/**
 * Test-only source that replays queued messages through the pipeline.
 *
 * Messages are queued before `start()`; `start()` launches a thread that
 * delivers them to the installed handler and then stops. This is enough to
 * exercise Pipeline counters without relying on a real network source.
 */
class MockSource : public ISource {
  public:
    MockSource() = default;
    ~MockSource() override { stop(); }

    MockSource(const MockSource&)            = delete;
    MockSource& operator=(const MockSource&) = delete;

    void set_message_handler(SourceMessageHandler handler) override {
        std::lock_guard<std::mutex> lock(handler_mutex_);
        handler_ = std::move(handler);
    }

    [[nodiscard]] bool start() override {
        if (running_.exchange(true)) {
            return true;
        }
        thread_ = std::thread([this] { run(); });
        return true;
    }

    void stop() override {
        std::call_once(stop_once_, [this] {
            running_.store(false, std::memory_order_release);
            if (thread_.joinable()) {
                thread_.join();
            }
        });
    }

    [[nodiscard]] bool subscribe(const std::vector<std::string>& /*symbols*/,
                                 const std::vector<SubscriptionType>& /*types*/) override {
        return true;
    }

    [[nodiscard]] bool running() const noexcept override { return running_.load(std::memory_order_acquire); }

    void push(std::string_view payload) {
        std::lock_guard<std::mutex> lock(messages_mutex_);
        messages_.emplace_back(payload);
    }

    [[nodiscard]] std::size_t delivered_count() const noexcept { return delivered_count_.load(); }

  private:
    void run() {
        std::vector<std::string> local;
        {
            std::lock_guard<std::mutex> lock(messages_mutex_);
            local = std::move(messages_);
        }

        SourceMessageHandler local_handler;
        {
            std::lock_guard<std::mutex> lock(handler_mutex_);
            local_handler = handler_;
        }

        for (const auto& payload : local) {
            if (!running_.load(std::memory_order_acquire)) break;
            if (local_handler) {
                local_handler(make_view(payload));
            }
            ++delivered_count_;
        }

        running_.store(false, std::memory_order_release);
    }

    std::vector<std::string> messages_;
    mutable std::mutex       messages_mutex_;

    SourceMessageHandler handler_;
    mutable std::mutex   handler_mutex_;

    std::atomic<std::size_t> delivered_count_{0};
    std::atomic<bool>        running_{false};
    std::thread              thread_;
    std::once_flag           stop_once_;
};

} // namespace testing
} // namespace fengchi
