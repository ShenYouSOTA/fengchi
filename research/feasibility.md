# C++23 / DPDK Market-Data Parsing Engine — WSL2 Feasibility Research

**Date:** 2026-07-05  
**Scope:** Assess whether a DPDK 23.11+ based market-data parser can run meaningfully on Windows 11 WSL2 (Arch Linux kernel 6.6.114, `hv_netvsc` virtual NIC only), and whether the cited iTick WebSocket data source is viable.

---

## 1. Executive Summary

- **Physical NIC kernel-bypass in WSL2 is effectively impossible.** WSL2 is a lightweight utility VM built on a subset of Hyper-V; it does not expose physical PCIe devices to the guest and does not support Discrete Device Assignment (DDA) / SR-IOV passthrough for a NIC. There is nothing to bind to `vfio-pci` or `uio`. [^1][^2]
- **DPDK can be compiled and run on WSL2, but only via virtual/emulated PMDs.** The Hyper-V `netvsc` PMD exists, yet using it on the single WSL2 `eth0` requires rebinding the VMBUS device from the kernel `hv_netvsc` driver to `uio_hv_generic`, which is unsupported by Microsoft and would break normal WSL2 networking. [^3][^4]
- **Practical WSL2 path: `pcap`, `tap`, `virtio-user` / `vhost-net`, or the `net_vdev_netvsc` fallback.** These let you exercise the DPDK API, run unit/integration tests, and feed traffic into a DPDK app without a physical NIC, but they do **not** provide kernel-bypass latency. [^5][^6][^7][^8]
- **iTick is active and offers a free tier.** The free tier is personal-use only, very small (1 WebSocket connection, 3 subscriptions, 5 REST calls/minute), but documentation is public and A-share tick/quote/depth streams are advertised. [^9][^10][^11]
- **OpenTelemetry C++ can export metrics to Prometheus and traces to Jaeger via OTLP.** There is a first-party Prometheus pull exporter; for Jaeger the recommended path is the OTLP gRPC/HTTP exporter because Jaeger natively consumes OTLP. Build integration is moderate, especially when enabling gRPC/OTLP. [^12][^13][^14]

---

## 2. DPDK 23.11+ on WSL2

### 2.1 WSL2 supports binding a physical PCIe NIC to vfio-pci / uio?

**No.**

Microsoft’s WSL2 FAQ explicitly says WSL2 uses a *lightweight utility VM* and *virtualized networking components*. The only hardware acceleration exposed to the guest is GPU access through `/dev/dxg`; serial ports and USB devices are not natively exposed (USB is available separately via USB/IP). [^1] There is no documented support for Discrete Device Assignment (DDA) or SR-IOV NIC passthrough in WSL2. [^2]

Because WSL2 does not present the host physical PCIe NIC as a PCI device inside the guest, `lspci` will not show it, `dpdk-devbind.py` has no device to bind, and the `vfio-pci` / `igb_uio` / `uio_pci_generic` flows from the DPDK Linux Drivers Guide do not apply. [^15]

### 2.2 Can DPDK work with the Hyper-V virtual NIC (`hv_netvsc`) on `eth0`?

There is a DPDK **Netvsc PMD** for Hyper-V paravirtual NICs. It works by binding the underlying VMBUS device to the `uio_hv_generic` kernel driver and then driving the NetVSC ring directly from userspace. [^3]

For a normal Hyper-V VM this is documented and supported. In WSL2, however:

- `eth0` is the *only* network path to the host and to the Internet.
- Rebinding it to `uio_hv_generic` would take it away from the Linux kernel network stack, breaking SSH, package installs, and normal host/guest networking.
- The host-side Hyper-V configuration (e.g. allowing MAC address spoofing, promiscuous mode, SR-IOV) is not user-configurable in WSL2.
- The WSL2 kernel is custom-built by Microsoft; while `uio_hv_generic` support exists upstream since Linux 4.18, it is not guaranteed to be enabled in the WSL2 kernel config.

**Verdict:** Technically the Netvsc PMD may probe on a WSL2 instance, but it is an unsupported, host-breaking configuration. It should not be the project’s default path.

### 2.3 Exception / test paths without a physical NIC

DPDK provides several virtual PMDs that are viable for development, CI, and functional testing in WSL2:

| PMD | What it does | Viability in WSL2 |
|---|---|---|
| **`net_pcap`** | Reads/writes packets via libpcap from files or Linux interfaces (`rx_iface=eth0`, `tx_iface=eth0`). | **Best no-hardware test path.** No driver rebinding; packets go through the kernel stack, but the DPDK app sees a normal ethdev. Good for replaying captures and verifying the parsing pipeline. [^5] |
| **`net_tap`** / **`net_tun`** | Creates a kernel TAP/TUN interface that appears as a DPDK port. | Useful for feeding traffic from the kernel into DPDK or as an exception path. Supports TC flow rules to redirect traffic from `eth0` to the tap. Not kernel-bypass. [^6] |
| **`virtio_user` with `vhost-net`** | Creates a virtio port backed by the kernel `vhost-net` module; packets are moved between DPDK and a kernel netdev (`tap0` by default) via kernel threads. | Good exception-path alternative to KNI. Requires `vhost`/`vhost-net` modules and works only with DPDK’s virtio PMD. No physical NIC required for the virtio side. [^7] |
| **`net_vdev_netvsc`** | Auto-detects Hyper-V NetVSC interfaces and builds a failsafe-style device that prefers an SR-IOV VF and falls back to a TAP PMD over NetVSC. | In WSL2 there is no SR-IOV VF, so it falls back to the TAP/NetVSC path. It can make a WSL2 DPDK app runnable without manual binding, but again without hardware bypass. [^8] |

A realistic WSL2 workflow is therefore:

1. Build DPDK with virtual PMDs enabled.
2. Run the app with `--no-pci --vdev=net_pcap0,rx_iface=eth0` to capture live (but non-bypass) traffic, or with `--vdev=net_pcap0,rx_pcap=capture.pcap` for replay.
3. Use `net_tap` or `virtio_user` for any traffic that must be handed back to the kernel.

### 2.4 Practical latency limitations

- **No real kernel-bypass.** All usable WSL2 paths go through the Windows host vSwitch / Hyper-V VMBus.
- **Host polling.** The Netvsc PMD has a `latency` devarg that controls how often the host scans the transmit mailbox, defaulting to 50 µs. [^3]
- **Clock and scheduling.** WSL2 is a managed VM; it is not tuned for real-time scheduling, CPU isolation, or low-jitter interrupts. DPDK best-practice tuning (core isolation, `isolcpus`, disabling C-states, pinned NUMA memory) is not applicable in the same way as on bare metal.
- **Expected latency:** Microsecond-scale tick-to-trade latency is not achievable. Sub-millisecond may be possible for *relative* measurements, but absolute latency will be dominated by the host vSwitch and VM scheduling. Treat WSL2 as a **development / correctness environment**, not a performance target.

---

## 3. iTick WebSocket API Feasibility

### 3.1 Service existence and free tier

iTick is currently operating. Product pages are hosted on `itick.net` and `itick.io`; documentation is on `docs.itick.net` and `docs.itick.org`. The footer shows © 2026 iTick. [^9][^10]

A **Free** plan exists and is advertised as:

- `$0/month`, "Time Limited Free", "for personal use only".
- Includes stocks, forex, precious metals, indices, crypto, and “in-demand A-share products”.
- REST API: **5 calls / minute**.
- **Max WebSocket connections: 1**.
- **Max WebSocket subscriptions: 3**.
- Includes EOD/historical/reference data and fundamentals. [^9]

### 3.2 A-share tick-level data

The stock WebSocket documentation explicitly lists **Shenzhen Stock Exchange, Shanghai Stock Exchange, Hong Kong Stock Exchange, and United States** markets. Subscription types include `tick` (trade execution data), `quote`, `depth`, and `kline`. [^10]

Therefore A-share tick-level data is advertised as available.

### 3.3 Connection, authentication, subscription, and fields

**Base WebSocket URL (free trial):**

```text
wss://api-free.itick.net/stock
```

Production URL: `wss://api.itick.net/stock`. [^11]

**Authentication:**

The API key is passed as an HTTP header at connection time:

```text
wscat -c wss://api-free.itick.net/stock -H "token: <API_KEY>"
```

On success the server responds `{"code":1,"msg":"Connected Successfully"}` followed by an auth confirmation `{"resAc":"auth","msg":"authenticated"}`. [^10]

**Subscription message:**

```json
{
  "ac": "subscribe",
  "params": "AAPL$US,TSLA$NASDAQ$US",
  "types": "depth,quote,tick"
}
```

- `params`: `symbol$region` or `symbol$exchange$region`; comma-separated.
- `types`: `depth`, `quote`, `tick`, `kline` (and `kline@1` for 1-minute bars, premium-only).
- A single connection may subscribe to up to **500 symbols**. [^10]

**Trade (tick) response fields:**

```json
{
  "code": 1,
  "data": {
    "s": "AAPL",
    "r": "US",
    "ld": 225.215,
    "v": 16742235,
    "t": 1731689407000,
    "e": "NASDAQ",
    "d": 0,
    "te": 0,
    "type": "tick"
  }
}
```

`d` indicates trade side (0=default, 1=sell, 2=buy) and is documented as supported for HK, US, and **China A-Share** markets. [^10]

**Keep-alive:**

Ping every ≤30 seconds:

```json
{ "ac": "ping", "params": "<timestamp>" }
```

Server responds with `pong`. [^10]

### 3.4 Rate limits and commercial restrictions

- Free tier: 1 WebSocket connection, 3 subscriptions, 5 REST calls/minute.
- Base/Professional/Premium tiers scale to 3–12 connections, 200–2,000 subscriptions, and 120–1,200 REST calls/minute. [^9]
- Data is "for informational reference only" and "does not constitute trading or investment advice."
- "Redistribution without permission is prohibited."
- Free tier is personal-use only. [^9][^10]

### 3.5 Status

The service is **not discontinued**. Public docs, SDKs (`@itick/node-sdk`, Python/Java/Go/JS SDKs), GitHub org (`itick-org`), and a status page (`status.itick.org`) are all referenced on the site. [^9][^10][^16]

---

## 4. Secondary Checks

### 4.1 OpenTelemetry C++ SDK — Prometheus and Jaeger

- **Prometheus:** Supported via the first-party `opentelemetry_exporter_prometheus`. Enable with `-DWITH_PROMETHEUS=ON`. It depends on `prometheus-cpp` (included as a submodule) and exposes a pull endpoint, defaulting to `http://localhost:9464/`. [^12][^13]
- **Jaeger:** There is **no dedicated Jaeger exporter** in modern opentelemetry-cpp. Jaeger has native OTLP support, so the recommended path is the OTLP gRPC (`-DWITH_OTLP_GRPC=ON`) or OTLP HTTP (`-DWITH_OTLP_HTTP=ON`) exporter pointing at the Jaeger collector on ports 4317/4318. [^13][^14]
- **Build complexity:** Moderate. CMake ≥3.16 is required. The OTLP gRPC exporter pulls in Abseil, Protobuf, and gRPC, which must be built/installed in a compatible configuration. The project provides `find_package(opentelemetry-cpp CONFIG REQUIRED COMPONENTS ...)` and `FetchContent` integration, and is also packaged on vcpkg/Conan. [^12]

### 4.2 Useful open-source DPDK references

1. **DPDK official IPv4 Multicast sample application** — canonical reference for multicast packet processing, indirect mbufs, and FBK hash-based forwarding. [^17]
2. **`gsauthof/dpdk-examples`** — contains `mcast_send`, a small C program that sends UDP multicast packets efficiently with pre-initialized mbufs and checksum offloading. Good reference for UDP multicast header construction. [^18]
3. **`anthonysharpy/net-book`** — a work-in-progress C++ market-data packet sender/receiver built on DPDK. Claims ~1.3 M packets/sec on an 8-core CPU and includes hugepage setup helpers. Useful as a learning/starting point, but code quality is explicitly described as WIP. [^19]

---

## 5. Conclusions & Recommendations

1. **Do not plan for hardware kernel-bypass inside WSL2.** The platform lacks PCIe device passthrough. The only way to run DPDK is through virtual PMDs.
2. **Use `net_pcap` for initial parser development and replay tests.** It gives a real DPDK ethdev without rebinding the WSL2 network interface.
3. **If you must exercise a “real” DPDK receive path on `eth0`, evaluate `net_vdev_netvsc` or `net_tap` with TC redirection**, but expect normal VM networking latency.
4. **Budget for a Linux bare-metal or SR-IOV-capable VM for performance work.** DPDK’s value proposition is only realized with `vfio-pci` / SR-IOV and CPU isolation.
5. **iTick is a plausible free data source for A-shares**, but the free tier is extremely limited. Plan to subscribe to at least the Base tier for anything beyond a 3-symbol prototype.
6. **OpenTelemetry C++ is viable** for metrics/traces; prefer Prometheus exporter for metrics and OTLP exporter for Jaeger traces.

---

## References

[^1]: Microsoft, *FAQ's about Windows Subsystem for Linux* — “WSL 2 does not include serial support, or USB device support… USB support is now available through the USBIPD-WIN project.” GPU access is via `/dev/dxg`. (2024-07-16) https://learn.microsoft.com/en-us/windows/wsl/faq

[^2]: Microsoft, *Deploy devices by using Discrete Device Assignment* — DDA is supported on Windows Server / Hyper-V, not WSL2. https://learn.microsoft.com/en-us/windows-server/virtualization/hyper-v/plan/plan-for-deploying-devices-using-discrete-device-assignment

[^3]: DPDK, *Netvsc poll mode driver* — requires binding the VMBUS device to `uio_hv_generic`; supports SR-IOV VF acceleration; `latency` devarg default 50 µs. https://doc.dpdk.org/guides/nics/netvsc.html

[^4]: Microsoft, *WSL 2 Post BUILD FAQ* — “In initial releases of WSL 2 hardware access support will be limited, e.g: you will be unable to access the GPU, serial or USBs.” https://devblogs.microsoft.com/commandline/wsl-2-post-build-faq/

[^5]: DPDK, *Pcap Poll Mode Driver* — supports `rx_pcap`, `tx_pcap`, `rx_iface`, `tx_iface`, `iface`; usable on VMs without Ethernet ports. https://doc.dpdk.org/guides/nics/pcap.html

[^6]: DPDK, *TAP Poll Mode Driver* — creates kernel TAP/TUN interfaces, supports TC flower flows and `remote` redirection. https://doc.dpdk.org/guides/nics/tap.html

[^7]: DPDK, *Virtio_user as Exception Path* — uses `virtio_user0,path=/dev/vhost-net` to move packets between DPDK and the kernel via kthreads. https://doc.dpdk.org/guides/howto/virtio_user_as_exception_path.html

[^8]: DPDK, *VDEV_NETVSC driver* — auto-detects Hyper-V NetVSC, builds a failsafe device over tap PMD + optional SR-IOV VF. https://doc.dpdk.org/guides/nics/vdev_netvsc.html

[^9]: iTick, *Stocks API product page* — Free tier details and commercial restrictions. https://itick.io/en/products/stocks

[^10]: iTick, *Real-Time Stock API for US, HK & A-Shares WebSocket docs* — connection URL, token auth, subscription format, response fields, keep-alive. https://docs.itick.net/en/websocket/stocks

[^11]: iTick, *API URL list* — free and production base URLs for REST/WebSocket. https://docs.itick.net/en/api-url

[^12]: OpenTelemetry C++, *INSTALL.md* — CMake options `-DWITH_PROMETHEUS=ON`, `-DWITH_OTLP_GRPC=ON`, `-DWITH_OTLP_HTTP=ON`; package components; package-manager support. https://github.com/open-telemetry/opentelemetry-cpp/blob/main/INSTALL.md

[^13]: OpenTelemetry C++, *GettingStarted.md / exporters/otlp/README.md* — Prometheus exporter example; OTLP is the vendor-neutral protocol for backends including Jaeger. https://github.com/open-telemetry/opentelemetry-cpp/blob/main/docs/public/sdk/GettingStarted.md

[^14]: OpenTelemetry + Jaeger, *Supporting Jaeger with native OTLP* — Jaeger natively supports OTLP; Jaeger client exporters are deprecated. https://opentelemetry.io/blog/2022/jaeger-native-otlp/

[^15]: DPDK, *Linux Drivers Guide* — `dpdk-devbind.py` binds PCI devices to `vfio-pci`/`uio`; irrelevant when no physical PCIe NIC is exposed. https://doc.dpdk.org/guides/linux_gsg/linux_drivers.html

[^16]: iTick GitHub organization — `https://github.com/orgs/itick-org` (referenced from itick.net).

[^17]: DPDK, *IPv4 Multicast Sample Application* — http://doc.dpdk.org/guides-17.05/sample_app_ug/ipv4_multicast.html

[^18]: Georg Sauthoff, *dpdk-examples* — `mcast_send` UDP multicast example. https://github.com/gsauthof/dpdk-examples

[^19]: Anthony Sharpy, *net-book* — DPDK market-data packet sender/receiver. https://github.com/anthonysharpy/net-book
