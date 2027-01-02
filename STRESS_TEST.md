# Animated character stress test

UE 5.9 Win64 Shipping probe, DirectX 12, GeForce RTX 4050 Laptop GPU (6141 MiB), driver 610.78. NewMap rendered offscreen at 1920 x 1080 with VSync off. [Detailed CSV](Tests/Win64-DX12-stress.csv) includes separate ascending and descending FPS measurements and GPU p95.

## Measured throughput

| Characters | Tier | FPS | Frame ms | Frame p95 ms | GPU ms | Local MiB | Hair captures/frame |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | Low | 319.19 | 3.13 | 3.82 | 2.75 | 735.66 | 0.88 |
| 1 | Medium | 300.08 | 3.33 | 4.10 | 2.86 | 735.91 | 0.88 |
| 1 | High | 294.13 | 3.40 | 3.77 | 3.04 | 736.91 | 0.89 |
| 1 | Cinematic | 248.57 | 4.02 | 4.47 | 3.64 | 740.91 | 1.00 |
| 5 | Low | 56.70 | 17.64 | 24.52 | 5.04 | 821.31 | 4.49 |
| 5 | Medium | 56.90 | 17.57 | 23.58 | 5.19 | 822.31 | 4.49 |
| 5 | High | 55.13 | 18.14 | 24.30 | 5.46 | 826.87 | 4.52 |
| 5 | Cinematic | 52.93 | 18.89 | 23.35 | 6.71 | 845.27 | 5.00 |
| 10 | Low | 33.28 | 30.05 | 38.35 | 8.33 | 814.72 | 8.99 |
| 10 | Medium | 34.20 | 29.24 | 36.59 | 8.44 | 817.10 | 9.01 |
| 10 | High | 34.18 | 29.26 | 35.54 | 8.70 | 827.04 | 9.06 |
| 10 | Cinematic | 30.18 | 33.13 | 40.38 | 11.11 | 866.79 | 10.00 |
| 20 | Low | 18.51 | 54.02 | 66.45 | 14.59 | 815.39 | 18.01 |
| 20 | Medium | 20.36 | 49.12 | 60.14 | 13.21 | 820.39 | 18.06 |
| 20 | High | 23.26 | 42.99 | 66.80 | 13.98 | 840.39 | 18.14 |
| 20 | Cinematic | 17.33 | 57.70 | 68.41 | 19.74 | 920.14 | 20.00 |

## What the numbers measure

- One fresh process per population, 1, 5, 10, then 20 instances of the same character. Each character has 16 skeletal mesh components, its own Idle animation player and a separate dynamic fringe target. Modular parts follow the head mesh within each character. The clip starts at staggered phases. All instances use the same source assets.
- Camera distance, lens and lighting stay fixed. The camera moves vertically to center up to four rows of five characters. A High screenshot is saved during warm-up. This is a rendering workload, without AI, navigation or independent cloth simulation.
- Each process runs Low, Medium, High, Cinematic, Cinematic, High, Medium, Low. Every block warms up for 96 frames and measures 240. Each cell contains 480 frames. Simulation advances 1/60 second per tick. FPS uses measured wall time between ticks, independent of simulation time. GPU times cover the whole frame.
- The test requests full-scene Stylized Bloom and Contact Shadow. Quality controls their availability and fringe mask resolution. Head movement can invalidate idle reuse every frame. The test checks animation playback, head movement, face proxies, live capture, target widths, pass state and output resolution.
- Local MiB is the larger of two end-of-block DXGI process-local samples across adapters. It includes the scene and cached resources. It is neither peak usage nor incremental character memory. Results include host scheduling and instrumentation. One launch per population cannot establish small differences between tiers.

## Reproduce

Run from the sample project in PowerShell with the local character and Idle assets installed.

```powershell
./BuildShipping.ps1 -Stress
./Tests/RunStress.ps1
```

The runner writes summary.csv under Saved/Stress-*. Each count has a Saved/VRLValidation folder with events.txt, grid.png and stress.csv. Per-frame columns are count, block, tier index, wall ms, GPU ms and hair captures. Use ./BuildShipping.ps1 without switches to build the regular game.

## Repeatability at 20 characters

The High blocks diverged in the first launch, so a second 20-character process repeated the complete sweep. All four block results are retained in the [first CSV](Tests/Win64-DX12-stress.csv) and [repeat CSV](Tests/Win64-DX12-stress-repeat.csv). The median below weights each 240-frame block equally.

| Tier | First sweep FPS | Repeat FPS | Median block FPS | Block range FPS |
| --- | ---: | ---: | ---: | ---: |
| Low | 18.5 | 15.7 | 17.4 | 15.1 to 18.7 |
| Medium | 20.4 | 16.1 | 18.6 | 15.2 to 20.7 |
| High | 23.3 | 16.5 | 17.0 | 16.2 to 35.9 |
| Cinematic | 17.3 | 16.1 | 16.9 | 15.5 to 17.8 |

## Interpretation

In the first sweep High averaged 55.1 FPS for five characters and 34.2 FPS for ten. Their p95 frame times were 24.3 and 35.5 ms. Neither count reliably maintained a 16.7 ms frame budget. At 20 characters, even Low submitted about 18 fringe captures per frame. Idle throttling rarely applies while bones move. GPU time alone does not explain the elapsed frame time. Profile game and render threads, animation evaluation and scene capture submission separately before attributing this gap to any one subsystem.
