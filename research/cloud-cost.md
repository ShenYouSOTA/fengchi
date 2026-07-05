# Cheapest Cloud Options for a DPDK-Based Market-Data Parsing Prototype

**Date:** 2026-07-05  
**Scope:** Identify the lowest-cost cloud infrastructure that can run a DPDK market-data parsing prototype for a user in mainland China with an overseas IP proxy, and compare access paths for iTick WebSocket data.

---

## 1. Executive Summary / TL;DR

- **Absolute cheapest production-like path:** a **dedicated server from Kimsufi (OVH) starting at ~$11.10/month** or a **Hetzner Cloud CX23/CAX11 at ~€3.49–3.79/month (~$3.80–4.15)**. Both give full root access and let you load kernel modules, bind NICs to `vfio-pci`, and run real DPDK PMDs.[^kimsufi-ks][^hetzner-costopt]
- **Cheapest hyperscaler VM that can run DPDK:** **AWS t3.micro** ($0.0104/hr on-demand ≈ **$7.60/month**, spot ≈ **$3.00/month**) or **t3.small** ($0.0208/hr ≈ **$15.20/month**, spot ≈ **$5.35/month**). All Nitro-based instances expose ENA, which has a first-party DPDK PMD.[^aws-t3micro-price][^aws-ena-readme][^aws-enhanced-networking]
- **Best free-tier option:** AWS gives **750 hours/month of t2.micro or t3.micro for 12 months** (accounts created before 2025-07-15) or **t3.micro/t3.small/t4g.micro/t4g.small/c7i-flex.large/m7i-flex.large for 6 months** (accounts created on/after 2025-07-15).[^aws-free-tier-repost]
- **Best balance of cost, DPDK support, and latency to mainland China:** **Hetzner (EU/Singapore), AWS Tokyo/Hong Kong/Singapore, or Alibaba Cloud Hong Kong**. If you already have a working overseas IP proxy, an international provider is usually cheaper and easier to pay for than a mainland-Chinese cloud account.
- **For iTick:** use `wss://api-free.itick.net/stock` (free) or `wss://api.itick.org/stock` (paid), authenticate with a `token` header, send a heartbeat `ping` every ≤30 s, and subscribe to ≤500 symbols per connection.[^itick-ws-docs]

---

## 2. What “DPDK-capable” Means at Minimum Cost

DPDK does **not** require a physical 10 Gbps NIC for a prototype. You have three practical tiers:

| Tier | Requirements | Cost | Suitability |
|------|--------------|------|-------------|
| **Virtual PMD / no-PCI** | `net_pcap`, `net_tap`, `net_virtio`, `net_vdev_netvsc` | Free on any Linux VM | Parser development, replay tests, CI |
| **Para-virtual NIC with DPDK PMD** | VirtIO-Net, AWS ENA, Azure MANA/NetVSC, GCP gVNIC | Starting ~$3–8/mo | Functional DPDK on cloud VM |
| **SR-IOV / bare metal** | `vfio-pci`, IOMMU, dedicated NIC | Starting ~$11/mo | Real kernel-bypass latency |

For a prototype, the first two tiers are usually sufficient. Real single-digit-microsecond latency requires bare metal or SR-IOV.[^cloud-dpdk-notes]

---

## 3. Cheapest DPDK-Capable Options by Provider

### 3.1 Bare-metal / dedicated servers (best real DPDK)

| Provider | SKU | Specs | From price | DPDK notes |
|----------|-----|-------|------------|------------|
| **Kimsufi (OVH)** | KS-B | Xeon E5-1620v2, 4c/8t, 32 GB, 120 GB SSD, 500 Mbps | **$11.10/mo** + setup[^kimsufi-ks] | Full root; physical NIC can be bound to `vfio-pci` |
| **Kimsufi (OVH)** | KS-C | Xeon E5-1650v2, 6c/12t, 32 GB, 120 GB SSD, 500 Mbps | **$13.30/mo** + setup[^kimsufi-ks] | Same as above |
| **OVH So You Start** | Eco entry | Xeon/EPYC, 32 GB, 2×1 TB SSD or NVMe | **~$30–33/mo**[^sys-home] | Modern hardware, unmetered bandwidth |
| **Hetzner** | AX41-NVMe | Ryzen 5 3600, 64 GB, 2×512 GB NVMe, 1 Gbps | **€42.30/mo (~$46)**[^cheap-dedicated-2026] | Best price/performance on modern Ryzen |
| **Hetzner** | Server Auction | Used Xeon/Core i7, 32–64 GB | **€30–45/mo**[^hetzner-vs-ovh] | Older hardware, no setup fee |

**Verdict:** For the cheapest *real* DPDK environment, **Kimsufi KS-B at $11.10/mo** is the entry point. For modern CPU/RAM, **Hetzner AX41-NVMe at ~$46/mo** is the value leader.

### 3.2 Cloud VMs (cheapest functional DPDK)

| Provider | Cheapest DPDK-capable SKU | On-demand | Spot / preemptible | DPDK driver / notes |
|----------|---------------------------|-----------|--------------------|---------------------|
| **Hetzner Cloud** | CX23 (2 vCPU / 4 GB / 40 GB) | **€3.49/mo (~$3.80)** | N/A | KVM; virtio-net; full root; load `vfio-pci` / use `net_virtio`[^hetzner-costopt] |
| **Hetzner Cloud** | CAX11 (2 Ampere / 4 GB / 40 GB) | **€3.79/mo (~$4.15)** | N/A | Same; ARM64 build of DPDK required[^hetzner-costopt] |
| **AWS** | t3.micro (2 vCPU / 1 GB) | **$0.0104/hr ≈ $7.60/mo** | **$0.0041/hr ≈ $3.00/mo** | ENA PMD (`net_ena`); free-tier eligible[^aws-t3micro-price][^aws-ena-readme] |
| **AWS** | t3.small (2 vCPU / 2 GB) | **$0.0208/hr ≈ $15.20/mo** | **$0.0073/hr ≈ $5.35/mo** | ENA PMD; more RAM for builds/tests[^aws-t3small-price] |
| **GCP** | e2-micro (2 vCPU / 1 GB) | Free tier (1 instance) | Dynamic, ~60–91% off | gVNIC PMD (`net_gve`) or VirtIO-Net; no SR-IOV/IOMMU[^gcp-free][^gcp-dpdk][^gve-pmd] |
| **Azure** | B1s (1 vCPU / 1 GB) | Free tier (750 hr/mo) | **~$0.0038/hr** typical | Accelerated Networking / MANA PMD on supported sizes[^azure-dpdk-setup][^azure-student] |
| **Alibaba Cloud** | ecs.g7.large (2 vCPU / 8 GB) | **~$0.1188/hr ≈ $86/mo** in Hong Kong[^sparecores-hk] | Up to 90% off list | eRDMA is RDMA/verbs, not DPDK; use DPDK over VirtIO or bare-metal EBM[^alibaba-baremetal] |
| **Tencent Cloud** | SA2.SMALL1 (1 vCPU / 1 GB) | **$0.01/hr ≈ $7.30/mo** | Available | CVM; no official DPDK doc; virtio likely works on KVM[^tencent-cvm-pricing] |
| **UCloud** | UPHost Basic-SSD-V5 | **$628.57/mo** | Contact sales | Bare metal; overkill for prototype[^ucloud-uphost] |

**Verdict:**
- **Cheapest overall:** Hetzner CX23 at ~$3.80/mo.
- **Cheapest hyperscaler:** AWS t3.micro spot at ~$3.00/mo, or free-tier t3.micro at $0.
- **Most RAM for the money:** Hetzner CAX21 (4 GB) at €6.49/mo or CX33 (4 vCPU / 8 GB) at €5.49/mo.

### 3.3 Budget VPS (DigitalOcean, Vultr, Linode/Akamai)

| Provider | Entry SKU | Price | DPDK viability |
|----------|-----------|-------|----------------|
| **Vultr** | Cloud Compute (1 vCPU / 1 GB) | **$5/mo** | KVM; virtio-net; root access; can build DPDK and use `net_virtio` or `net_tap`[^vps-showdown] |
| **Linode/Akamai** | Nanode (1 vCPU / 1 GB) | **$5/mo** | Same; historically permissive about kernel modules[^vps-showdown] |
| **DigitalOcean** | Basic Droplet (1 vCPU / 1 GB) | **$6/mo** | Same, but now slightly more expensive[^vps-showdown] |

Caveat: These are shared-tenant VMs. You can compile DPDK and use virtual PMDs, but you cannot count on SR-IOV or stable low latency.

---

## 4. Cheapest Regions

### 4.1 International providers

| Provider | Usually cheapest regions | Notes |
|----------|--------------------------|-------|
| **AWS** | `us-east-1`, `us-east-2`, `us-west-2` | Spot often cheapest in `us-east-2`/`af-south-1`[^aws-t3micro-price] |
| **Azure** | `East US`, `East US 2`, `West US 2` | Similar pricing pattern to AWS |
| **GCP** | `us-east1`, `us-central1`, `us-west1` | Preemptible discounts highest in US |
| **Hetzner** | Nuremberg (NBG), Falkenstein (FSN), Helsinki (HEL) | Singapore exists but costs more; EU has €1/TB overage after 20 TB[^hetzner-vs-ovh] |
| **OVH / Kimsufi** | France (Gravelines/Roubaix), Poland, UK | Asia-Pacific (Singapore/Sydney) has 25 TB cap on some ranges[^kimsufi-ks] |

### 4.2 Chinese providers

| Provider | Mainland cheapest | Hong Kong / nearby | Notes |
|----------|-------------------|---------------------|-------|
| **Alibaba Cloud** | Hangzhou / Shanghai / Beijing (~15% cheaper than international)[^cloudpricecalculators-alibaba] | Hong Kong / Singapore (baseline) | Mainland requires real-name/ICP for public-facing services |
| **Tencent Cloud** | Guangzhou / Shanghai / Beijing | Hong Kong / Singapore | Pricing similar to Alibaba; free tier for new accounts |
| **Huawei Cloud** | Mainland regions | Hong Kong / Singapore | General-computing-plus (Arm-DPDK) ECS supports DPDK[^huawei-dpdk] |
| **UCloud** | Beijing / Shanghai | Hong Kong / London | Bare metal only at high price points[^ucloud-uphost] |

**Rule of thumb:** Chinese mainland regions are cheapest on Chinese clouds, but require local identity verification and ICP for public services. Hong Kong is the easiest cross-border option.

---

## 5. Mainland China Access: Latency vs Cost Tradeoffs

### 5.1 Latency benchmarks (mainland → overseas)

| Route | Typical RTT | Source |
|-------|-------------|--------|
| South China → Hong Kong | **20–50 ms** | Geographic proximity; often best mainland path[^chinafy-hk] |
| East China → Hong Kong | **30–60 ms** | Depends on ISP and cross-border gateway congestion |
| South China → Tokyo | **40–70 ms** | Often more stable than Hong Kong in peak hours[^00shark-apac] |
| East China → Tokyo | **30–60 ms** | Good trans-Pacific routing |
| South China → US West (LAX/SJC) | **140–170 ms** | Physical distance dominated[^varidata-latency] |
| East China → US West | **150–185 ms** | Submarine-cable limited |
| East China → US East | **230–260 ms** | Much worse for trading applications |

### 5.2 Hong Kong vs US West for a market-data prototype

| Factor | Hong Kong | US West |
|--------|-----------|---------|
| **Latency to mainland** | 20–60 ms | 140–185 ms |
| **Latency to US exchanges** | ~150 ms | <1 ms (if co-located) |
| **iTick data source** | Closer to Asian gateways | Works via proxy |
| **Cost (cloud)** | 10–30% premium over US East | Cheapest AWS/GCP/Azure regions |
| **Payment / signup** | International providers accept foreign cards; Chinese providers may need real-name | Easiest for international users |
| **Cross-border stability** | Can congest during peak hours; routing varies by ISP | Stable once outside China |

**Conclusion:** For a mainland-China user, **Hong Kong is almost always better than US West** for latency and interactive WebSocket work, unless the target market-data source is physically in the US and you need the lowest possible RTT to that source.

---

## 6. Cost-Reduction Alternatives

### 6.1 Student / free tier / startup credits

| Program | What you get | Best for |
|---------|--------------|----------|
| **AWS Free Tier** | 750 hr/mo t2.micro/t3.micro for 12 mo (old accounts) or t3.micro/t3.small/t4g.micro/t4g.small/c7i-flex.large/m7i-flex.large for 6 mo (new accounts)[^aws-free-tier-repost] | Cheapest possible start |
| **AWS Educate / GitHub Student Pack** | Varies; often $30–100 credits + labs | Students |
| **AWS Activate** | $1,000–$200,000 credits for eligible startups[^aws-activate] | Startups with entity |
| **Azure for Students** | $100 credit + free B1s/B2ats v2/B2pts v2 750 hr/mo; no credit card required[^azure-student] | Students |
| **Microsoft for Startups** | Up to $150,000 Azure credits[^microsoft-startups] | Startups |
| **Google Cloud Free Tier** | $300 credit + always-free 1× e2-micro[^gcp-free] | Experimentation |
| **Google for Startups** | Up to $2,000–$200,000 credits[^google-startups] | Startups |

If you qualify for any of these, they can fund the prototype for months at no cash cost.

### 6.2 Spot / preemptible instances

- **AWS Spot** can be **60–90% cheaper** than on-demand and works with DPDK/ENA, but instances can be interrupted with 2 minutes’ notice. Ideal for dev/test and batch replays, not for a 24×7 feed.[^aws-spot-pricing]
- **GCP Preemptible / Spot VMs** offer similar **60–91% discounts** and support gVNIC DPDK.[^gcp-spot]
- **Alibaba Cloud Spot** offers up to **90% off** pay-as-you-go.[^alibaba-billing]

For a non-24×7 prototype, run on spot during market hours and automate checkpoint/restart.

### 6.3 Small VPS providers

Providers like **Vultr, Linode/Akamai, DigitalOcean, BuyVM, HostHatch, and Contabo** offer VMs from $4–6/mo. DPDK will work in virtual-PMD mode (`net_tap`, `net_pcap`, `net_virtio`) on most KVM-based platforms if you have root. Real SR-IOV is rare at this price. Contabo and Hetzner are frequently cited as the cheapest per GB of RAM.

---

## 7. Chinese Cloud vs International Provider with an Overseas Proxy

Given that the user has a working overseas IP proxy:

| Consideration | Chinese provider (Alibaba/Tencent/Huawei) | International provider (AWS/Azure/GCP/Hetzner/OVH) |
|---------------|-------------------------------------------|----------------------------------------------------|
| **Cost** | Mainland regions cheaper; Hong Kong 10–30% premium | Hetzner/OVH dramatically cheaper; AWS/GCP/Azure comparable in US/EU |
| **Payment** | May require Chinese ID/Alipay/WeChat Pay for mainland accounts; international sites take Visa/MasterCard/PayPal | Foreign cards accepted; easier for overseas proxy users |
| **Signup friction** | Higher (real-name, ICP for public services) | Lower |
| **Latency to mainland** | Excellent in mainland/HK | Good in HK/Japan/Singapore; acceptable via proxy |
| **iTick access** | Direct if iTick endpoints are reachable from China; otherwise use proxy | Use proxy if needed |
| **DPDK documentation** | Less DPDK-specific guidance; eRDMA is RDMA/verbs | First-party DPDK docs for ENA/MANA/gVNIC |
| **Bare-metal options** | ECS Bare Metal / CBM / BMS available but enterprise-priced | Kimsufi/Hetzner/OVH much cheaper for individuals |

**Recommendation:** For a cost-minimized prototype, **use an international provider**. Hetzner (EU or Singapore) or AWS (Tokyo/Hong Kong/Singapore) offers the best combination of low cost, documented DPDK support, and reasonable latency to mainland China. Choose a Chinese provider only if you need mainland peering or can use mainland pricing and identity.

---

## 8. iTick WebSocket Access Considerations

### 8.1 Endpoints

| Plan | WebSocket URL |
|------|---------------|
| Free | `wss://api-free.itick.net/stock` |
| Paid | `wss://api.itick.org/stock` |

REST base URL is `https://api.itick.org` (paid) / `https://api-free.itick.org` (free).[^itick-ws-docs][^itick-rest-guide]

### 8.2 Access from mainland China / via proxy

- iTick hosts on `itick.net` / `itick.org`. These domains are outside the Chinese mainland ICP system; reachability from mainland depends on ISP and time of day.
- **Hong Kong/Tokyo/Singapore server + overseas proxy** is the most robust combination: the proxy gives you a stable egress path, and a nearby server minimizes RTT.
- WebSocket over TLS (port 443) usually traverses proxies better than plain TCP; ensure the proxy supports CONNECT tunneling or SOCKS5.
- If the free endpoint is unstable, the paid endpoint is the fallback.

### 8.3 Protocol notes

- Authenticate by passing the API token in the WebSocket handshake header: `-H "token: <API_KEY"`.
- Server sends `{"code":1,"msg":"Connected Successfully"}` then an auth confirmation.
- Subscribe with `{"ac":"subscribe","params":"AAPL$US","types":"tick,quote,depth"}`.
- One connection supports up to **500 symbols**.
- Send a heartbeat `{"ac":"ping","params":"<timestamp>"}` at least every **30 seconds**.[^itick-ws-docs]

### 8.4 Free-tier limits

The free tier is **personal use only**: 1 WebSocket connection, 3 subscriptions, 5 REST calls/minute.[^feasibility-itick] For anything beyond a 3-symbol prototype, budget for a paid tier.

---

## 9. Concrete Recommendations

1. **If cost is the only constraint and you need real DPDK:**  
   **Kimsufi KS-B (~$11.10/mo)** or **Hetzner CX23 (~$3.80/mo)**. Both give root and full kernel-module control. Kimsufi gives you a physical NIC to bind; Hetzner gives you newer cloud tooling and 20 TB traffic.

2. **If you want documented cloud DPDK with minimal cash and can tolerate interruption:**  
   **AWS t3.micro Spot (~$3/mo)** or **AWS Free Tier t3.micro ($0)**. Use the ENA PMD. This is the cheapest way to learn the official DPDK cloud workflow.

3. **If you want stability + low latency to mainland China:**  
   **AWS Tokyo or Hong Kong c5.large/c5n.large** (≈$60–160/mo on-demand, much less on spot), or **Alibaba Cloud Hong Kong ecs.g7.large** (≈$86/mo). Both are close to mainland and support DPDK-capable networking.

4. **If you are a student:**  
   Start with **Azure for Students** (free B1s + $100 credit) or **AWS Free Tier** (free t3.micro). You can run DPDK over MANA/ENA in the free tier.

5. **For iTick specifically:**  
   Deploy in **Hong Kong or Tokyo**, connect through your overseas proxy if direct access from mainland is flaky, and upgrade from `api-free` to `api` once you need more than 3 symbols or a persistent feed.

---

## References

[^kimsufi-ks]: Kimsufi by OVHcloud, “KS dedicated servers,” https://www.kimsufi.com/en/ks/
[^hetzner-costopt]: Hetzner, “Cost-Optimized: Cheap Entry Level,” https://www.hetzner.com/cloud/cost-optimized
[^aws-t3micro-price]: Holori, “t3.micro pricing and specs,” https://calculator.holori.com/aws/ec2/t3.micro
[^aws-t3small-price]: AWS Pricing / CloudBench, t3.small on-demand ≈ $0.0208/hr, spot ≈ $0.0073/hr, https://aws-pricing.com/t3.small.html
[^aws-ena-readme]: Amazon, “DPDK driver for Elastic Network Adapter (ENA),” https://github.com/amzn/amzn-drivers/blob/master/userspace/dpdk/README.md
[^aws-enhanced-networking]: AWS, “Enhanced networking on Amazon EC2 instances,” https://docs.aws.amazon.com/AWSEC2/latest/UserGuide/enhanced-networking.html
[^aws-free-tier-repost]: AWS re:Post, “What is correct for EC2 free-tier instance?” https://repost.aws/questions/QUlaKi-MimTo-3OjekpKMWiA/what-is-correct-for-ec2-free-tier-instance
[^aws-spot-pricing]: AWS, “Amazon EC2 Spot Pricing,” https://aws.amazon.com/ec2/spot/pricing/
[^aws-activate]: AWS, “AWS Activate Credits,” https://aws.amazon.com/startups/credits/
[^hetzner-vs-ovh]: Pickuma, “Hetzner vs OVH for Side Projects: Bare-Metal Value in 2026,” https://pickuma.com/for-dev/hetzner-vs-ovh-for-side-projects-bare-metal-value-2026/
[^cheap-dedicated-2026]: Dmytro Klymentiev, “Cheap Dedicated Server 2026: Kimsufi, OVH, Hetzner AX,” https://klymentiev.com/blog/cheap-dedicated-server-2026
[^sys-home]: So You Start, https://www.soyoustart.com/en/
[^gcp-free]: Google Cloud, “Free Trial and Free Tier Services,” https://cloud.google.com/free
[^gcp-dpdk]: Google Cloud, “Enable faster network packet processing with DPDK,” https://docs.cloud.google.com/compute/docs/networking/use-dpdk
[^gve-pmd]: DPDK, “GVE poll mode driver,” https://doc.dpdk.org/guides/nics/gve.html
[^azure-dpdk-setup]: Microsoft Learn, “DPDK in an Azure Linux VM,” https://learn.microsoft.com/en-us/azure/virtual-network/setup-dpdk
[^azure-student]: Microsoft, “Azure for Students,” https://azure.microsoft.com/en-us/free/students
[^microsoft-startups]: Microsoft, “Microsoft for Startups,” https://www.microsoft.com/en/startups
[^google-startups]: Google Cloud, “Startups program eligibility and benefits,” https://cloud.google.com/startup/benefits
[^sparecores-hk]: Spare Cores, Alibaba Cloud Hong Kong pricing listing, https://sparecores.com/server_prices?regions=cn-hongkong
[^alibaba-baremetal]: Alibaba Cloud, “ECS Bare Metal Instance,” https://www.alibabacloud.com/en/product/ebm
[^alibaba-billing]: Alibaba Cloud, “Instance type billing,” https://www.alibabacloud.com/help/en/ecs/instance-types
[^cloudpricecalculators-alibaba]: CloudPriceCalculators, “Alibaba Cloud Pricing Calculator: Real Costs Explained,” https://cloudpricecalculators.com/alibaba-calculator/
[^tencent-cvm-pricing]: Tencent Cloud, “CVM Pricing (Linux),” https://intl.cloud.tencent.com/document/product/213/30011
[^ucloud-uphost]: UCloud Global, “Bare Metal Elastic Compute (UPHost),” https://www.ucloud-global.com/en/docs/uphost/type/baremetal
[^huawei-dpdk]: Huawei, “General Computing-plus ECSs (Arm-DPDK),” https://support.huawei.com/enterprise/en/doc/EDOC1100452338
[^vps-showdown]: Joshtronic, “VPS Showdown – February 2025 – DigitalOcean vs. Linode vs. Vultr,” https://joshtronic.com/2025/02/02/vps-showdown-february-2025-digitalocean-vs-linode-vs-vultr/
[^gcp-spot]: CloudBolt, “Google Cloud Spot VMs,” https://www.cloudbolt.io/gcp-cost-optimization/google-cloud-spot-vms/
[^varidata-latency]: Varidata, “Normal Network Latency from Mainland to US Servers,” https://www.varidata.com/blog-en/normal-network-latency-from-mainland-to-us-servers/
[^00shark-apac]: 00Shark, “Japan vs Singapore vs Hong Kong: Choosing the Best APAC Cloud Server in 2026,” https://www.00shark.com/news/25
[^chinafy-hk]: Chinafy, “Is hosting a website in Hong Kong the same as China?” https://www.chinafy.com/blog/is-hosting-a-website-in-hong-kong-the-same-as-china
[^itick-ws-docs]: iTick, “Real-Time Stock API for US, HK & A-Shares | WebSocket,” https://docs.itick.org/en/websocket/stocks
[^itick-rest-guide]: Volcengine developer community, “全球股票行情API：如何高效获取实时与逐笔成交数据,” https://developer.volcengine.com/articles/7615555443913392154
[^feasibility-itick]: Fengchi research, “C++23 / DPDK Market-Data Parsing Engine — WSL2 Feasibility Research,” `/home/Sota/infra/fengchi/research/feasibility.md`
[^cloud-dpdk-notes]: Fengchi research, “DPDK Kernel-Bypass on Public Cloud: Research Notes,” `/home/Sota/infra/fengchi/research/cloud-dpdk.md`
