#pragma once

#include "fengchi/common/raw_message.hpp"

#include <cstddef>
#include <cstdint>

namespace fengchi {

// Extract the UDP payload from a raw Ethernet/IPv4/UDP packet.
// Returns an empty RawMessageView if the packet is malformed or not UDP/IPv4.
[[nodiscard]] RawMessageView extract_udp_payload(const std::uint8_t* data, std::size_t len) noexcept;

} // namespace fengchi
