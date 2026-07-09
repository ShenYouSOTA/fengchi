#pragma once

#include "fengchi/common/market_data.hpp"
#include "fengchi/parser/iparser.hpp"

#include <cstddef>
#include <cstring>

namespace fengchi {

// Parser implementation for iTick JSON market data messages.
//
// Expected wire format (wrapped in {"code":1,"data":{...}}):
//   - tick: {"s","r","ld","v","t","e","d","te","type":"tick"}
//   - quote: {"s","r","ld","o","h","l","e","t","v","tu","ts","p","ch","chp","type":"quote"}
//   - depth: {"s","r","e","a":[...],"b":[...],"type":"depth"}
//   - kline: {"tu","c","t","v","h","l","o","type":"kline@N","s","r","e"}
class JsonParser final : public IParser {
  public:
    explicit JsonParser(std::size_t max_payload_size = 1u << 20u);

    using IParser::parse;

    [[nodiscard]] ParseResult parse(const RawMessageView& raw) const override;

    [[nodiscard]] std::size_t max_payload_size() const noexcept { return max_payload_size_; }

  private:
    std::size_t max_payload_size_;
};

} // namespace fengchi
