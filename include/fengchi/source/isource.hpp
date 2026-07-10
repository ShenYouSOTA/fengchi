#pragma once

#include "fengchi/common/raw_message.hpp"
#include "fengchi/source/source_config.hpp"

#include <functional>
#include <vector>

namespace fengchi {

/**
 * Callback signature used by a market data source to hand raw messages to
 * downstream consumers.
 *
 * The view is valid only for the duration of the callback; implementers must
 * copy any data they need to retain beyond the callback scope.
 */
using SourceMessageHandler = std::function<void(const RawMessageView&)>;

/**
 * Common interface for all market data sources.
 *
 * This seam hides whether the underlying transport is a WebSocket feed, a DPDK
 * pcap replay, or a future UDP multicast adapter. Callers (and tests) only need
 * to learn one small surface to drive any source.
 */
class ISource {
  public:
    virtual ~ISource() = default;

    /**
     * Install the message handler before calling start().
     * The handler is invoked from the source's internal thread(s), so it must be
     * thread-safe with respect to the consumer it feeds.
     */
    virtual void set_message_handler(SourceMessageHandler handler) = 0;

    /**
     * Initialize the transport and start the background receive loop.
     * Returns true if the source is ready to deliver messages.
     */
    [[nodiscard]] virtual bool start() = 0;

    /**
     * Stop the source and block until background threads are joined and
     * resources are released.
     */
    virtual void stop() = 0;

    /**
     * Subscribe to the requested symbols and subscription types.
     * For replay sources this may be a no-op; for live feeds it issues the
     * wire-level subscription message.
     */
    [[nodiscard]] virtual bool subscribe(const std::vector<std::string>&      symbols,
                                       const std::vector<SubscriptionType>& types) = 0;

    /**
     * Returns true when the source is running and able to deliver messages.
     */
    [[nodiscard]] virtual bool running() const noexcept = 0;

  protected:
    ISource()                            = default;
    ISource(const ISource&)              = default;
    ISource& operator=(const ISource&)   = default;
};

} // namespace fengchi
