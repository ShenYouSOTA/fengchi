#include "fengchi/parser/json_field_reader.hpp"

namespace fengchi {
namespace json_field_reader {

std::string read_string(simdjson::ondemand::object& obj, std::string_view key) {
    std::string               value;
    auto                      result = obj[key];
    simdjson::ondemand::value v;
    if (result.get(v) != simdjson::SUCCESS) {
        return value;
    }
    std::string_view sv;
    if (v.get_string().get(sv) == simdjson::SUCCESS) {
        value = sv;
    }
    return value;
}

double read_double(simdjson::ondemand::object& obj, std::string_view key, double fallback) {
    auto                      result = obj[key];
    simdjson::ondemand::value v;
    if (result.get(v) != simdjson::SUCCESS) {
        return fallback;
    }
    double value = 0.0;
    if (v.get_double().get(value) == simdjson::SUCCESS) {
        return value;
    }
    return fallback;
}

std::int64_t read_int64(simdjson::ondemand::object& obj, std::string_view key, std::int64_t fallback) {
    auto                      result = obj[key];
    simdjson::ondemand::value v;
    if (result.get(v) != simdjson::SUCCESS) {
        return fallback;
    }
    std::int64_t value = 0;
    if (v.get_int64().get(value) == simdjson::SUCCESS) {
        return value;
    }
    return fallback;
}

std::uint64_t read_uint64(simdjson::ondemand::object& obj, std::string_view key, std::uint64_t fallback) {
    auto                      result = obj[key];
    simdjson::ondemand::value v;
    if (result.get(v) != simdjson::SUCCESS) {
        return fallback;
    }
    std::uint64_t value = 0;
    if (v.get_uint64().get(value) == simdjson::SUCCESS) {
        return value;
    }
    return fallback;
}

std::uint8_t read_uint8(simdjson::ondemand::object& obj, std::string_view key, std::uint8_t fallback) {
    auto                      result = obj[key];
    simdjson::ondemand::value v;
    if (result.get(v) != simdjson::SUCCESS) {
        return fallback;
    }
    std::uint64_t value = 0;
    if (v.get_uint64().get(value) == simdjson::SUCCESS) {
        return static_cast<std::uint8_t>(value);
    }
    return fallback;
}

void read_symbol_region_exchange(simdjson::ondemand::object& obj, std::string& symbol, std::string& region,
                                 std::string& exchange) {
    symbol   = read_string(obj, "s");
    region   = read_string(obj, "r");
    exchange = read_string(obj, "e");
}

} // namespace json_field_reader
} // namespace fengchi
