#pragma once

#include "fengchi/source/source_config.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace fengchi {

/**
 * Builds the wire-format JSON messages used by the iTick Stocks WebSocket API.
 *
 * This adapter is intentionally separate from ITickWebSocketSource: the protocol
 * construction logic can be unit-tested without creating a real network
 * connection, and the WebSocket source can focus on connection lifecycle.
 *
 * The interface is two small factory methods; the implementation hides the
 * escaping and comma-joining rules required by iTick.
 */
class ITickProtocol {
  public:
    /**
     * Build a subscription message.
     *
     * Symbols are comma-joined into the "params" field. Types are mapped to
     * their wire strings via to_string() and comma-joined into the "types" field.
     */
    [[nodiscard]] std::string subscribe(const std::vector<std::string>&      symbols,
                                        const std::vector<SubscriptionType>& types) const;

    /**
     * Build a heartbeat ping message carrying the given millisecond timestamp.
     */
    [[nodiscard]] std::string ping(std::int64_t ts_ms) const;

  private:
    /**
     * Escape a string for safe inclusion inside a JSON string literal.
     */
    [[nodiscard]] static std::string json_escape(std::string_view s);
};

} // namespace fengchi
