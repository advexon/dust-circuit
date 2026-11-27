# Windows performance measurements

The reference and updated measurements use the Windows Shipping game, Cinder Basin, Solo Medium bots and seed 79741. Each run includes ten live buggies, combat, loot and the shrinking zone through a recorded winner. Graphics were set to Low (called Performance in 0.9), DirectX 12, 1920×1080 output, 85% primary resolution, uncapped, VSync off, normal simulation speed. The HUD and minimap use full output resolution. The executable rendered through the RTX 4070 into an offscreen viewport and captured real pixels.

The test PC has an Intel Core i7-14700F, 64 GiB RAM, a 12 GB GeForce RTX 4070 and NVIDIA driver 621.14. No other playtest shared the GPU during either timed match. The different round lengths reflect physics and AI variation even when the grid seed is fixed. Each value describes one full run per version.

| Full-match measurement | 0.9.0 | 0.10.0 |
| --- | ---: | ---: |
| Rendered frames | 80,565 | 98,024 |
| Wall duration (s) | 154.8 | 176.4 |
| Mean throughput (FPS) | 520.4 | 555.6 |
| Median frame (ms) | 1.86 | 1.76 |
| 95th percentile frame (ms) | 2.32 | 2.08 |
| 99th percentile frame (ms) | 2.58 | 2.39 |
| Working set, median / peak (MiB) | 1,798 / 1,919 | 1,820 / 1,914 |
| Committed private memory, median / peak (MiB) | 3,508 / 3,915 | 3,578 / 3,831 |
| Whole-adapter VRAM use, median / peak (MiB) | 2,912 / 3,218 | 2,800 / 3,026 |

Resource sampling ran approximately every two seconds and returned 80 baseline and 90 updated samples. Windows working set includes resident pages. Adapter-wide VRAM includes desktop and driver allocations. The updated 99th-percentile frame took 2.39 ms. A 144 Hz display has a 6.94 ms frame budget. Display presentation latency and 1% minimum FPS require separate displayed-window testing.

### Engine timings

The updated build sampled native Unreal thread and GPU counters about four times per simulated second. Game, render and GPU timings overlap.

| Counter | Samples | Median (ms) | 95th percentile (ms) |
| --- | ---: | ---: | ---: |
| Game thread | 701 | 0.95 | 1.31 |
| Render thread | 701 | 1.08 | 1.36 |
| GPU frame | 701 | 1.63 | 1.84 |

### Development profiling

An instrumented Cinder match emitted a 47.1 MiB Unreal Insights trace through 18 simulated seconds. The offline analyzer exported 6,567 timing rows and 100 named thread rows. The game then completed the match. Several open-ended scope maxima in the full trace are invalid in Unreal Insights. A bounded 11.302–15.302 s export covers 315 complete world ticks and 1,600 scopes without those anomalous maxima. Development ran at accelerated simulation speed with named events and a full memory capture. That run measures resource composition and scope activity; the Shipping table above supplies player performance.

- Process Physical Memory: 2045.41 MB used, 2082.85 MB peak
- Process Virtual Memory: 3869.68 MB used, 3903.52 MB peak

[Bounded timer statistics](../output/pc-0.10/profiling/timers-bounded.csv) · [Raw timer export](../output/pc-0.10/profiling/timers.csv) · [Portable Unreal trace](../output/pc-0.10/profiling/Depot.utrace) · [Threads](../output/pc-0.10/profiling/threads.csv) · [Full memory report](../output/pc-0.10/profiling/Depot.memreport) · [Trace location and size](../output/pc-0.10/profiling/trace.json)

### Scaling and remaining tests

The options menu cycled Medium, High, Ultra, Cinematic, Low and back to Medium. The checks read back engine shadow, foliage, view-distance and effects quality at every stop. Medium through Cinematic use 100% primary resolution. Low reconstructs an 85% scene. Low uses a 600 MiB streamer pool and one near shadow cascade. Cinematic budgets 3,000 MiB of streaming textures and 3,072 virtual shadow pages. Frame caps remain available through 144 FPS.

The reference PC exceeded the 60–144 FPS throughput target on this Low run. Physical RTX 2070 and RTX 3060 results, mobile power/thermal tests, multi-hour stability, and per-map real-time frame-time distributions are still open. Concurrent district matches and accelerated vehicle fixtures assess behavior. They cannot establish a GPU performance ranking.

[Baseline telemetry](../output/pc-0.10/before/match.json) · [Updated telemetry](../output/pc-0.10/after/match.json) · [Baseline resource samples](../output/pc-0.10/before/resources.json) · [Updated resource samples](../output/pc-0.10/after/resources.json) · [Options check](../output/pc-0.10/quality/tiers.json) · [Reproduction steps](PRODUCTION_GUIDE.md)
