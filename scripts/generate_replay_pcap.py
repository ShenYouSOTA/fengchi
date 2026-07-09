#!/usr/bin/env python3
"""Generate a small pcap file containing UDP packets with JSON payloads.

The output can be replayed through the DPDK net_pcap PMD using:

    xmake run fengchi -- --dpdk-pcap /tmp/fengchi_replay.pcap

The script creates Ethernet/IPv4/UDP headers so that DpdkPcapSource can
extract the JSON payload as the UDP payload.
"""

from __future__ import annotations

import argparse
import json
import struct
import sys
from pathlib import Path


PCAP_MAGIC_LE = 0xA1B2C3D4
PCAP_VERSION_MAJOR = 2
PCAP_VERSION_MINOR = 4
PCAP_LINKTYPE_ETHERNET = 1

ETH_HEADER_LEN = 14
IP_HEADER_LEN = 20
UDP_HEADER_LEN = 8


def ip_checksum(header: bytes) -> int:
    """Compute the IPv4 header checksum (RFC 1071)."""
    if len(header) % 2 != 0:
        header += b"\x00"
    total = 0
    for i in range(0, len(header), 2):
        word = (header[i] << 8) + header[i + 1]
        total += word
    while total >> 16:
        total = (total & 0xFFFF) + (total >> 16)
    return ~total & 0xFFFF


def build_eth_ip_udp_packet(payload: bytes) -> bytes:
    """Build a minimal Ethernet/IPv4/UDP packet around the given payload."""
    # Ethernet header
    eth_dst = b"\x00\x00\x00\x00\x00\x00"
    eth_src = b"\x00\x00\x00\x00\x00\x01"
    eth_type = struct.pack(">H", 0x0800)
    eth_header = eth_dst + eth_src + eth_type

    # UDP header
    src_port = 12345
    dst_port = 54321
    udp_len = UDP_HEADER_LEN + len(payload)
    udp_header = struct.pack(">HHHH", src_port, dst_port, udp_len, 0)

    # IPv4 header
    total_len = IP_HEADER_LEN + UDP_HEADER_LEN + len(payload)
    ip_id = 0
    ip_flags_frag = 0
    ip_ttl = 64
    ip_proto = 17  # UDP
    ip_src = struct.pack("!I", 0xC0A80101)  # 192.168.1.1
    ip_dst = struct.pack("!I", 0xC0A80102)  # 192.168.1.2

    ip_header_without_checksum = struct.pack(
        ">BBHHHBBH",
        0x45,           # version + IHL
        0,              # TOS
        total_len,
        ip_id,
        ip_flags_frag,
        ip_ttl,
        ip_proto,
        0,              # checksum placeholder
    ) + ip_src + ip_dst

    checksum = ip_checksum(ip_header_without_checksum)
    ip_header = (
        ip_header_without_checksum[:10]
        + struct.pack(">H", checksum)
        + ip_header_without_checksum[12:]
    )

    return eth_header + ip_header + udp_header + payload


def write_pcap(path: Path, payloads: list[bytes]) -> None:
    """Write a list of raw payloads as a pcap file."""
    with open(path, "wb") as f:
        # Global header
        f.write(struct.pack(
            "<IHHIIII",
            PCAP_MAGIC_LE,
            PCAP_VERSION_MAJOR,
            PCAP_VERSION_MINOR,
            0,          # thiszone
            0,          # sigfigs
            65535,      # snaplen
            PCAP_LINKTYPE_ETHERNET,
        ))

        for i, payload in enumerate(payloads):
            packet = build_eth_ip_udp_packet(payload)
            ts_sec = i
            ts_usec = 0
            f.write(struct.pack("<IIII", ts_sec, ts_usec, len(packet), len(packet)))
            f.write(packet)


def generate_quote_payloads(symbol: str, count: int) -> list[bytes]:
    payloads = []
    for i in range(count):
        msg = {
            "code": 1,
            "data": {
                "s": symbol,
                "r": "US",
                "ld": 100.0 + i * 0.01,
                "type": "quote",
            },
        }
        payloads.append(json.dumps(msg, separators=(",", ":")).encode("utf-8"))
    return payloads


def main() -> int:
    parser = argparse.ArgumentParser(description="Generate a replay pcap for fengchi DPDK source")
    parser.add_argument("--output", "-o", type=Path, default="/tmp/fengchi_replay.pcap")
    parser.add_argument("--symbol", "-s", default="AAPL")
    parser.add_argument("--count", "-n", type=int, default=1000)
    args = parser.parse_args()

    payloads = generate_quote_payloads(args.symbol, args.count)
    write_pcap(args.output, payloads)
    print(f"Wrote {args.count} packets to {args.output}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
