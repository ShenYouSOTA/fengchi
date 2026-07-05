# DPDK Kernel-Bypass on Public Cloud: Research Notes

**TL;DR:** DPDK kernel-bypass is technically possible on the major public-cloud VMs, but it is *not* the same experience as on-premises bare metal. Most cloud vNICs are paravirtual or SR-IOV-based and require provider-specific drivers (AWS ENA, Azure MANA/netvsc, GCP gVNIC/VirtIO-Net). Realistic end-to-end latencies on cloud VMs are in the **tens of microseconds** (e.g., 18–105 µs round-trip in published benchmarks), not the single-digit microseconds achievable on dedicated bare-metal RDMA clusters. Costs for a low-latency-capable instance start around **$150–250/month** for small VMs and climb to **$2,000–8,000/month** for bare-metal options. For true market-data co-location, exchange-hosted racks and AWS Outposts are enterprise-grade offerings that are generally unrealistic for individuals or small projects.

---

## 1. Which cloud providers offer SR-IOV or DPDK-capable virtual NICs?

| Provider | vNIC / acceleration technology | DPDK driver |
|----------|--------------------------------|-------------|
| **AWS** | Elastic Network Adapter (ENA), available on most modern instances; ENA presents a PCIe VF (`1d0f:ec20` / `1d0f:ec21`) to the guest[^ena-pmd] | `net_ena` in DPDK |
| **Azure** | Accelerated Networking uses SR-IOV; hardware has moved from Mellanox mlx4/mlx5 to the Microsoft Azure Network Adapter (MANA)[^azure-an-overview] | MANA: `net_mana`; legacy mlx4/mlx5 plus `netvsc`/`vdev_netvsc`[^azure-dpdk-setup][^mana-pmd] |
| **GCP** | gVNIC (recommended) or VirtIO-Net; gVNIC is Google’s paravirtual NIC[^gcp-dpdk] | `net_gve` for gVNIC, `net_virtio` for VirtIO-Net[^gve-pmd] |
| **Alibaba Cloud** | eRDMA (Elastic RDMA Interface) provides RDMA/verbs-based kernel bypass over the VPC, not a classic DPDK NIC[^alibaba-erdma] | N/A (use RDMA verbs / librdmacm) |

All four therefore offer a form of kernel-bypass networking, but only AWS, Azure, and GCP expose a path that DPDK can drive directly through a PMD.

---

## 2. Can you bind the vNIC to `vfio-pci` / `uio` and run a DPDK PMD?

The answer is provider-specific:

### AWS ENA
**Yes.** The ENA PMD supports `vfio-pci`, `igb_uio`, and `uio_pci_generic`. For best performance on ENAv2 (5th-gen instances and newer) the device requires **write-combining (WC)** memory mapping, so `igb_uio` must be loaded with `wc_activate=1`. For `vfio-pci` on newer kernels that lack WC, AWS provides a patch script. `vfio-pci` can run in no-IOMMU mode if IOMMU is unavailable. On `*.metal` instances IOMMU is supported on x86_64, but `uio_pci_generic` does not work there because it lacks IOMMU support.[^aws-ena-readme][^ena-pmd]

### Azure MANA
**Not via classic `vfio-pci`.** The MANA PMD operates in an SR-IOV context but relies on the kernel RDMA/verbs stack (`mana`, `mana_ib`, `ib_uverbs`) and userspace `libibverbs`/`libmana` from rdma-core. These kernel modules **must remain loaded and bound to the device**; the PMD does not take exclusive control with `vfio-pci`. Setup requires Linux kernel ≥ 6.14 (or a backport) and rdma-core ≥ v44, plus a `--vdev` argument that combines the MANA PCI bus address with the target MAC address.[^azure-dpdk-setup][^mana-pmd]

### GCP
**Yes, but with a provider-specific twist.** GCP Compute Engine explicitly states that VMs **lack SR-IOV and IOMMU**, so you cannot use host-virtual-address VFIO. Instead you bind DPDK to **guest physical addresses** using either the UIO driver (`igb_uio`) or an **IOMMU-less VFIO** (`vfio-pci` with `enable_unsafe_noiommu_mode`). The documented flow uses `dpdk-devbind.py --bind=vfio-pci` or `--bind=igb_uio` after bringing the interface down.[^gcp-dpdk]

### Alibaba Cloud eRDMA
**No DPDK `vfio-pci` path.** eRDMA exposes an RDMA HCA to the guest. Applications bypass the kernel TCP/IP stack through the RDMA verbs API (`libibverbs`, `rdma_cm`), not through DPDK PMDs. It supports RC QPs, RDMA read/write, send/recv, and atomic operations.[^alibaba-erdma]

**Summary:**
- AWS and GCP let you use the familiar `dpdk-devbind.py` workflow.
- Azure MANA is a verbs/RDMA-based PMD, not a `vfio-pci` takeover.
- Alibaba eRDMA is RDMA/verbs, not DPDK at all.

---

## 3. What is the realistic latency improvement? Can you get single-digit microseconds end-to-end?

**On a public-cloud VM, single-digit-microsecond end-to-end latency is generally not realistic** for the full application path. Published measurements from Microsoft’s Machnet project show the following round-trip latencies for 1 KB request-response traffic using DPDK on cloud VMs:[^machnet-perf]

| Platform | NIC / PMD | p50 | p99 | p99.9 | Notes |
|----------|-----------|-----|-----|-------|-------|
| **Azure F8s_v2** | CX4-Lx / netvsc | 18 µs | 19 µs | 25 µs | single in-flight message |
| **Azure F8s_v2** (loaded) | CX4-Lx / netvsc | 41 µs | 54 µs | 61 µs | 750K RPC/s |
| **AWS c5.xlarge** | ENA / ena | 42 µs | 66 µs | 105 µs | single in-flight message |
| **AWS c5.xlarge** (loaded) | ENA / ena | 61 µs | 132 µs | 209 µs | loaded |
| **Bare metal E810 PF** | ice | 18 µs | 21 µs | 22 µs | — |
| **Bare metal BlueField-2** | mlx5 | 9 µs | 12 µs | 13 µs | — |

For comparison, Red Hat has reported **3–12 µs** round-trip DPDK latency on a Single Node OpenShift cluster with an Intel E810 dual-port adapter, but that is on-premises/controlled hardware, not a multi-tenant public cloud.[^redhat-dpdk-latency]

**Bottom line:** DPDK on a cloud VM typically improves latency versus the kernel stack and can deliver **sub-100 µs tail latency**, but it does not reach the single-digit-microsecond regime unless you move to bare-metal RDMA clusters.

---

## 4. What do low-latency-capable instances cost?

Prices below are on-demand Linux estimates for representative regions; actual pricing depends on region, OS, reservations, and spot discounts.

| Provider / SKU | vCPUs / RAM | Approx. on-demand price | Source |
|----------------|-------------|-------------------------|--------|
| **AWS c5n.xlarge** | 4 vCPU / 10.5 GiB | **~$0.216/hr ≈ $158/mo** | AWS pricing aggregators[^aws-c5n-price] |
| **AWS c5n.metal** (bare metal) | 72 vCPU / 192 GiB | **~$3.888/hr ≈ $2,838/mo** | AWS pricing aggregators[^aws-c5n-metal-price] |
| **Azure F8s_v2** | 8 vCPU / 16 GiB | **~$0.338/hr ≈ $247/mo** | Azure pricing aggregators[^azure-f8sv2-price] |
| **GCP c2-standard-60** | 60 vCPU / 240 GiB | **~$3.13/hr ≈ $1,830/mo** | Google Cloud pricing page[^gcp-c2-price] |
| **OCI BM.Standard.E5.192** | 192 OCPU-equivalent bare metal | **~$10.47/hr ≈ $7,643/mo** | Public Cloud Reference[^oci-bm-price] |
| **Equinix Metal** (example plan) | bare metal | example **~$6.43/hr ≈ $3,289/mo** | Third-party report[^equinix-sunset] |

Notes:
- The small VM SKUs are affordable for experiments, but they are shared-tenant VMs with hypervisor noise.
- Network-egress, data-transfer, disk, and licensing costs are on top of compute.
- Spot/preemptible pricing can be 50–90% lower but is not suitable for persistent low-latency services.

---

## 5. Are bare-metal cloud options more suitable?

**Yes, if the goal is deterministic, single-digit-microsecond latency.**

- **AWS Bare Metal** (`*.metal` instances, e.g., `c5n.metal`, `c6i.metal`) expose the physical host. DPDK can be run on the ENA devices, and IOMMU is available. For financial co-location, AWS also offers **AWS Outposts** racks with bare-metal accelerated-networking instances (`Bmn-sf2e`, `Bmn-cx2`) that support PTP, native L2/L3 multicast, and equal-length cabling; Nasdaq has reported **low double-digit microsecond** end-to-end/order-to-trade latency on this platform.[^aws-outposts-trading]

- **Oracle Cloud Infrastructure (OCI) Bare Metal** runs workloads directly on dedicated hardware with no hypervisor. OCI’s **RDMA cluster networks** connect bare-metal nodes with an RDMA network delivering **latency as low as single-digit microseconds**.[^oci-hpc] This is the closest public-cloud equivalent to an on-premises HPC cluster.

- **Equinix Metal** was a popular bare-metal-as-a-service platform, but **Equinix sunset the service on 30 June 2026**, so it is not a viable long-term option for new projects.[^equinix-docs-sunset][^equinix-sunset]

**Suitability summary:**
- Shared VMs: good for learning, prototyping, and moderate latency reduction.
- Cloud bare metal / RDMA clusters: required for HFT-style, single-digit-µs, deterministic performance.
- AWS Outposts: purpose-built for regulated financial co-location, but sold as an enterprise solution.

---

## 6. Market-data use case: exchange co-location, proximity hosting, and financial clouds

For market-data and low-latency trading, three routes exist:

### A. Exchange co-location / proximity hosting
Exchanges such as **HKEX** operate dedicated hosting data centres (e.g., Tseung Kwan O) that provide low-latency access to trading and market-data systems, equal HSN cable lengths for fairness, and PTP timing services. HKEX pricing examples (as of the published fee schedule):[^hkex-pricing]

- Full rack with 4 kVA power: **HK$41,080–47,250/month** (≈ US$5,200–6,000)
- Pair of 1G HKEX Service Network ports: **HK$16,290–18,740/month**
- Pair of 10G HSN ports: **HK$32,570–37,460/month**
- PTP timing service: **HK$5,430–6,250/month**

These are institutional-grade services with minimum commitments and onboarding requirements; they are **not realistic for an individual or unfunded small project**.

### B. AWS Outposts / financial-cloud offerings
AWS Outposts with accelerated-networking instances are designed for exchanges and trading venues that need AWS APIs and bare-metal latency in a co-location or on-premises facility. The platform includes:
- Bare-metal compute (`Bmn-sf2e` for ultra-low latency)
- Native L2/L3 multicast for market-data distribution
- PTP for nanosecond-level synchronization
- Equal-length cabling for regulatory fairness

Nasdaq’s deployment achieved **low double-digit microsecond** latency, but Outposts racks are sold as multi-year enterprise contracts with professional services, not as a per-hour cloud VM.[^aws-outposts-trading]

### C. Public-cloud VMs for non-co-located market data
You can ingest exchange market-data feeds from a normal cloud VM, but you will not be co-located. Latency will be dominated by the physical distance from the exchange’s matching engine and by the cloud provider’s virtualized network. DPDK can reduce the *software* portion of that latency, but it cannot overcome geography or multi-tenant jitter.

**Feasibility for an individual/small project:**
- Running a DPDK test bench on a **single AWS c5n.xlarge / Azure F8s_v2 / GCP c2 VM** is feasible and costs a few hundred dollars per month.
- Achieving production-grade, co-located, single-digit-microsecond market-data latency requires **bare-metal RDMA clusters or exchange co-location**, with costs starting in the **thousands of US dollars per month** and usually requiring exchange membership or vendor relationships.

---

## References

[^ena-pmd]: DPDK documentation, “ENA Poll Mode Driver,” https://doc.dpdk.org/guides/nics/ena.html
[^aws-ena-readme]: Amazon, “DPDK driver for Elastic Network Adapter (ENA),” https://github.com/amzn/amzn-drivers/blob/master/userspace/dpdk/README.md
[^azure-an-overview]: Microsoft Learn, “Azure Accelerated Networking Overview and Benefits,” https://learn.microsoft.com/en-us/azure/virtual-network/accelerated-networking-overview
[^azure-dpdk-setup]: Microsoft Learn, “Microsoft Azure Network Adapter (MANA) and DPDK on Linux,” https://learn.microsoft.com/en-us/azure/virtual-network/setup-dpdk-mana
[^mana-pmd]: DPDK documentation, “MANA poll mode driver library,” https://doc.dpdk.org/guides/nics/mana.html
[^gcp-dpdk]: Google Cloud, “Enable faster network packet processing with DPDK,” https://cloud.google.com/compute/docs/networking/use-dpdk
[^gve-pmd]: DPDK documentation, “GVE poll mode driver,” https://doc.dpdk.org/guides/nics/gve.html
[^alibaba-erdma]: Alibaba Cloud, “elastic Remote Direct Memory Access network communication-eRDMA,” https://www.alibabacloud.com/help/en/ecs/user-guide/elastic-rdma-erdma/
[^machnet-perf]: Microsoft Machnet, “PERFORMANCE_REPORT.md,” https://github.com/microsoft/machnet/blob/main/docs/PERFORMANCE_REPORT.md
[^redhat-dpdk-latency]: Red Hat, “DPDK latency in OpenShift - Part II,” https://www.redhat.com/en/blog/dpdk-latency-in-openshift-part2
[^aws-c5n-price]: Holori / Vantage EC2 pricing data for `c5n.xlarge` (≈ $0.216/hr, ≈ $157.68/mo)
[^aws-c5n-metal-price]: Holori / Vantage EC2 pricing data for `c5n.metal` (≈ $3.888/hr, ≈ $2,838.24/mo)
[^azure-f8sv2-price]: Holori / CloudPrice data for `Standard_F8s_v2` (≈ $0.338/hr, ≈ $246.74/mo)
[^gcp-c2-price]: Google Cloud, “Compute-optimized VM pricing,” https://cloud.google.com/products/compute/pricing/compute-optimized
[^oci-hpc]: Oracle Cloud Infrastructure, “High Performance Computing,” https://docs.oracle.com/en-us/iaas/Content/Compute/References/high-performance-compute.htm
[^oci-bm-price]: Public Cloud Reference, “BM.Standard.E5.192 pricing,” https://pcr.cloud-mercato.com/providers/oracle/flavors/bm.standard.e5.192/pricing
[^equinix-docs-sunset]: Equinix Metal documentation, “Equinix Metal was sunset on June 30, 2026,” https://docs.equinix.com/metal/
[^equinix-sunset]: Latitude.sh, “Equinix Metal sunset: How to reduce the migration burden,” https://www.latitude.sh/blog/equinix-metal-sunset-how-to-reduce-the-migration-burden
[^aws-outposts-trading]: AWS for Industries, “Modernizing trading workloads with next-generation AWS Outposts racks,” https://aws.amazon.com/blogs/industries/modernizing-trading-workloads-with-next-generation-aws-outposts-racks/
[^hkex-pricing]: HKEX, “Hosting – Fees,” https://www.hkex.com.hk/Services/Rules-and-Forms-and-Fees/Fees/Securities-(Hong-Kong)/Hosting?sc_lang=en
