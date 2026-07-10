#include "fengchi/source/itick_protocol.hpp"

#include <sstream>

namespace fengchi {

std::string ITickProtocol::subscribe(const std::vector<std::string>&      symbols,
                                     const std::vector<SubscriptionType>& types) const {
    std::ostringstream oss;
    oss << "{\"ac\":\"subscribe\",\"params\":\"";

    for (std::size_t i = 0; i < symbols.size(); ++i) {
        if (i > 0) oss << ',';
        oss << json_escape(symbols[i]);
    }
    oss << "\",\"types\":\"";

    for (std::size_t i = 0; i < types.size(); ++i) {
        if (i > 0) oss << ',';
        oss << to_string(types[i]);
    }
    oss << "\"}";
    return oss.str();
}

std::string ITickProtocol::ping(std::int64_t ts_ms) const {
    std::ostringstream oss;
    oss << "{\"ac\":\"ping\",\"params\":\"" << ts_ms << "\"}";
    return oss.str();
}

std::string ITickProtocol::json_escape(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default: out += c; break;
        }
    }
    return out;
}

} // namespace fengchi
