#pragma once

#include <cstdint>
#include <simdjson.h>
#include <string>
#include <string_view>

namespace fengchi {

/**
 * Reusable helpers for reading scalar fields from a simdjson ondemand object.
 *
 * These functions hide the verbose error-checking dance required by the
 * simdjson on-demand API (result.get(v), v.get_double().get(value), ...)
 * behind a small, caller-friendly interface. They are deliberately tolerant:
 * missing fields return the supplied fallback, which matches the current
 * market-data parser behavior where many fields are optional.
 *
 * This is a deep module: the interface is a handful of free functions; the
 * implementation hides the simdjson-specific error handling and type
 * conversions.
 */
namespace json_field_reader {

[[nodiscard]] std::string read_string(simdjson::ondemand::object& obj, std::string_view key);

[[nodiscard]] double read_double(simdjson::ondemand::object& obj, std::string_view key, double fallback = 0.0);

[[nodiscard]] std::int64_t read_int64(simdjson::ondemand::object& obj, std::string_view key,
                                      std::int64_t fallback = 0);

[[nodiscard]] std::uint64_t read_uint64(simdjson::ondemand::object& obj, std::string_view key,
                                       std::uint64_t fallback = 0);

[[nodiscard]] std::uint8_t read_uint8(simdjson::ondemand::object& obj, std::string_view key,
                                      std::uint8_t fallback = 0);

/**
 * Read the symbol, region, and exchange fields that appear in every iTick
 * market-data payload. Empty strings are accepted for region/exchange when the
 * upstream feed does not provide them; callers validate that symbol is non-empty.
 */
void read_symbol_region_exchange(simdjson::ondemand::object& obj, std::string& symbol, std::string& region,
                                 std::string& exchange);

} // namespace json_field_reader

} // namespace fengchi
