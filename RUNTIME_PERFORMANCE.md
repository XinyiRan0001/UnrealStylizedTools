# Performance Scalability Settings

[Animated stress test with 1, 5, 10 and 20 characters](STRESS_TEST.md)

Open Rendering > Performance Scalability Settings. Select a tier and save the level. The first selection creates the VRL Screen Effects actor if needed. Use one such actor in the persistent level. High is the default for existing levels.

| Tier | Dynamic fringe mask per character | Idle update interval | Contact Shadow | Stylized Bloom |
| --- | ---: | ---: | --- | --- |
| Low | 128 x 128 | 16 frames | Paused | Paused |
| Medium | 256 x 256 | 12 frames | Paused | As configured |
| High | 512 x 512 | 8 frames | As configured | As configured |
| Cinematic | 1024 x 1024 | Every frame | As configured | As configured |

These are VRL settings for the current world. Engine scalability, authored materials and baked masks are unchanged. Screen passes update in the editor. Check dynamic fringe resolution in Play or a packaged build. Enable Dynamic Hair Shadow first. Animated poses can invalidate reuse early. The table assumes default console variables and a visible character. Cinematic uses four times the mask pixels of High per character.

For runtime switching, call **Set VRL Quality** on a reference to the level's VRL Screen Effects actor from Blueprint, or call SetVRLQuality in C++. The change lasts for this world. Store the player's preference separately if it should survive a restart. A paused checkbox retains the authored value when changing tiers.

To test, run ./BuildShipping.ps1 -Probe -Speech then ./Tests/RunQuality.ps1. The DX12 probe switches through all tiers and returns to High, checking the bound render target, capture count over 96 static frames, and the presence of the contact and bloom passes.

Win64 DX12 Shipping probe results with both effects configured on and a stationary face

| Sequence | Bound mask width | Captures in 96 frames | Contact pass | Bloom passes |
| --- | ---: | ---: | --- | --- |
| Low | 128 | 6 | Off | Off |
| Medium | 256 | 8 | Off | On |
| High | 512 | 12 | On | On |
| Cinematic | 1024 | 96 | On | On |
| High restored | 512 | 12 | On | On |

These counts verify scheduling and pass allocation. They do not predict FPS for a moving character.

# DX12 startup and multi-character rendering

The sample project enables component PSO precaching and prioritizes outstanding work for registered, visible face and hair meshes. The first capture can wait for a missing face proxy while its PSOs compile. Shader bytecode is still cooked by Unreal. This does not ship a driver cache or guarantee hitch-free first use.

For another project, review the [sample SystemSettings](Config/VRLSampleEngine.template) before merging them into DefaultEngine.ini. The plugin does not modify host project settings. The retention limits are 256 graphics and 64 compute entries. Check memory use on the target hardware.

| Runtime variable | Default | Effect |
| --- | ---: | --- |
| r.VRL.PrioritizeFacePSO | 1 | Boost pending face and fringe mesh requests |
| r.VRL.IdleHairFrames | 8 | Refresh unchanged hair periodically, staggered by component |
| r.VRL.OffscreenHairFrames | 24 | Extend idle reuse after 0.35 s out of view. Set 0 to disable |

Bone and transform changes invalidate reuse. Active skeletal morphs force refresh, and clothing limits reuse to four frames. Material-only animation such as world position offset can lag. Use an idle interval of 1 for those assets. A return to view triggers refresh after visibility is reported.

## Startup observations

Win64 Shipping DX12 at 800 x 600, new user directory each launch, driver caches retained. Seconds from process launch to the Sample readiness marker, polled every 100 ms. This includes loading and stabilization. Two observations per build cannot isolate the effect of PSO scheduling.

| Build | Run 1 | Run 2 |
| --- | ---: | ---: |
| Previous | 13.67 | 9.57 |
| Updated | 8.59 | 9.24 |

Both updated runs reported zero pending sampled PSO slots at the diagnostic checkpoint. All 40 RGB captures matched pixel for pixel between the second runs. The checkpoint does not count every PSO in the game. A true cold launch still needs a clean driver environment.

## Four characters in Shipping

Run ./BuildShipping.ps1 -Probe -Speech then ./Tests/RunCrowd.ps1 -Runs 3 from PowerShell. See [results](Tests/Win64-DX12-crowd.csv). Each run uses DX12 at 1920 x 1080 offscreen with VSync disabled. Four meshes share a static pose and have separate face materials and shadow render targets. Two ABBA cycles alternate idle intervals of four and eight on the same binary. Each block skips 160 ticks and records 320 frames. The validator checks four active captures throughout the sampled frames.

| Per configuration across three launches | 4 frames | 8 frames |
| --- | ---: | ---: |
| Measured frames | 3840 | 3840 |
| Hair captures | 3840 | 1920 |
| Mean GPU frame (ms) | 3.1165 | 2.8678 |
| Mean tick interval (ms) | 3.5430 | 3.2003 |

This isolates refresh policy with staggering enabled on both sides. It does not measure independent animations or a crowded offscreen scene. GPU timing covers the whole frame. The final DX12 main scene also matched all 40 reference RGB images after fixing nested dynamic material binding. When the face receives a dynamic material, the runtime takes a snapshot of its parameters on binding. Apply further changes to the active mesh material.

## Earlier single-character measurements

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
