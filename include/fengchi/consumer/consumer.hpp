#pragma once

#include "fengchi/common/market_data.hpp"

namespace fengchi {

// Abstract consumer that receives normalized market data from the transport
// layer. Implementations are called from the consumer thread.
class IConsumer {
  public:
    virtual ~IConsumer() = default;

    // Called for each packet successfully dequeued from the ring.
    virtual void on_data(const MarketDataPacket& packet) = 0;

    // Called when the consumer thread finds the ring empty. The default
    // implementation is a no-op; implementations may use this to drive
    // flush timers or spin/backoff decisions.
    virtual void on_idle() {}

  protected:
    IConsumer()                            = default;
    IConsumer(const IConsumer&)            = default;
    IConsumer& operator=(const IConsumer&) = default;
};

} // namespace fengchi
