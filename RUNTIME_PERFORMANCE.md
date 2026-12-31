# Shipping performance sample

Win64 Shipping, RTX 4050 Laptop GPU, DX12, requested 1920 x 1080 offscreen, no VSync, one character in NewMap. Three launches in fixed order, 38 cases per launch, 160 consecutive samples per case after mesh readiness and 40 additional warm-up ticks. No screenshots during measurement.

[Measurements](Tests/Win64-DX12-profile.csv)

- Mean FPS is throughput from wall time between game-world ticks. P95 is the 95th percentile of those intervals. Neither measures display presentation latency. Background CPU load, clock changes and scene work can affect them.
- GPU time comes from Unreal RHI frame cycles converted to milliseconds. Each row reports the median of three run medians. Differences use the median of within-run differences. This measures changes in whole-frame GPU time, including any scene passes, not isolated shader instructions. Treat deltas near the repeated baseline drift as inconclusive.
- Sample uses the initial scene settings. Repeat and FinalRepeat use controlled lighting with dynamic hair capture active and fringe strength zero. NoShadow disables capture. Bangs changes strength only. Baked uses a fixed mask. FaceSDF disables face weighting. Other rows follow the [capture definitions](Source/UnrealStylizedTools/ShippingProbe.inl).
- DXGI local memory is sampled once at each case boundary and uses the highest process usage across adapters. It includes retained resources and caches. It cannot establish per-effect allocation or transient peak memory.
- These are single-model tests with uncontrolled power settings. They do not establish performance on mobile, other scenes, DX11 or a full game.

## Reproduce

Run `./BuildShipping.ps1 -Profile` from PowerShell. The sample driver writes events.txt, frames.csv and profile.csv into the printed validation directory. Use `python Tests/profile_shipping.py <run1> <run2> <run3>` with those directories to combine runs into the first directory. Run `./BuildShipping.ps1` without switches to return to an ordinary build.

## Original findings

Repeat averaged 143.4 FPS with a 2.550 ms median GPU frame. FinalRepeat drift was +0.002 ms by paired median. Disabling dynamic hair capture saved 0.426 ms, while baked shading added 0.003 ms relative to NoShadow. Test skipping capture for inactive receivers before reducing visual quality. Validate reactivation during animation. ExtraSun (+0.413 ms) and Cast (+0.342 ms) are the next candidates for pass-level profiling.

The maximum sampled local usage was 883.74 MiB. The second FinalRepeat memory reading was absent. All 18,240 frame records were present.

## Dynamic Hair Shadow follow-up

[Before and after, 38 cases](Tests/Hair-DX12-comparison.csv). The original measurements above predate capture reuse. Both builds used the same three-run protocol and cooked content. Each case has 480 frames per build. The comparison pools frame samples and reports means as well as percentiles because periodic refresh makes the median alone misleading.

| Case | Before GPU mean (ms) | After GPU mean (ms) | Before FPS | After FPS |
|---|---:|---:|---:|---:|
| Repeat, zero strength | 2.5675 | 2.1305 | 143.4 | 234.0 |
| Bangs, stationary | 2.5597 | 2.2464 | 163.2 | 204.5 |
| Blend, stationary | 2.5433 | 2.2170 | 157.5 | 209.7 |
| NoShadow, capture off | 2.1315 | 2.1435 | 237.1 | 241.8 |

Bangs minus NoShadow fell from 0.4282 to 0.1029 ms, an estimated 76% reduction in incremental cost. Total mean GPU frame time for Bangs dropped 12.2%. Its GPU P95 was nearly unchanged (2.6051 to 2.6124 ms). Refresh frames still pay for the pass. FPS is sensitive to system load.

In game worlds, zero strength and explicitly hidden receivers pause rendering while retaining the material and render target. Visible receivers resume with a fresh capture. Camera-frame, source transform and skeletal pose changes invalidate the cache. Otherwise coverage refreshes every fourth frame. No resolution change or distance cutoff. Morph-only, cloth-only and material animation can lag by up to three frames. Moving hair and hidden receivers still need a dedicated animated test.

Two 800x600 image runs confirmed pause and restart. 23 and 34 of 38 images matched the original RGB exactly. The second run matched both Bangs and Blend. Early differences also affected control images and varied between launches. Their cause remains unconfirmed.

Run `python Tests/compare_hair_profile.py old1 old2 old3 new1 new2 new3` with the six validation directories. The first new directory receives hair-comparison.csv.
