# Win64 Shipping validation

## Current two-map regression

UE 5.9.0, Win64 Shipping, 800 x 600 offscreen, DX12 and DX11. The final four runs produced 94 images. Each API loaded the 33 core assets on NewMap. All 40 main-scene RGB frames matched across APIs. The seven corresponding speech frames differed by at most 52 pixels above threshold. Counts use a maximum absolute 8-bit RGB channel difference greater than 12.

The regular release cooked only NewMap and ran offscreen for 45 seconds before the test harness stopped it. Visual results below come from a separate Shipping executable with temporary cameras, lights and material settings. They do not establish default player framing or visual parity with Unity.

- Cold DX12 failed the original 120-second mesh wait once. A later speech run needed 91.58 seconds. The harness now waits for proxies and streaming before capture. A warm pass does not resolve the cold-start cost.
- The original VRoid mouth rendered white during speech. Its imported glTF parent had morph support disabled. Only the local test map uses a copied mouth chain with morph support enabled. The original level and engine material are unchanged.
- Eight mouth shapes were recognized. Lower-lip movement reached 0.031886 for A and 0.023277 for O, then returned to zero. Compare OpenA to StaticA for the same pose. Exposure is fixed and reveal is off until its dedicated control.
- Ambient and the isolated Brow test were close to repeat noise. The VRoid reveal test showed a clear response. The default Blend pair barely changed, so Protected compares overlap protection against a deliberately overlapping SDF and fringe.
- Captures show rendering responses. They do not prove continuous animation tracking, cloth simulation, frame pacing, exact grade isolation, every eye role or every individual control. Deformation sampled 4,096 reference vertices at LOD 0.

### Reproduce

Run from the repository root with the editor closed. Use Python with Pillow and NumPy. For the optional local speech fixture, first run Tests/prepare_speech.py in Unreal Python once with the local VRoidEyes source available. The script creates a separate ShippingFace level and materials. Neither VRoid map is required for the main probe.

```powershell
./BuildShipping.ps1 -Probe -Speech
./Tests/RunShippingProbe.ps1 -DX11
./Tests/RunShippingProbe.ps1 -DX11 -Speech
./BuildShipping.ps1
```

Without the optional fixture omit the last speech run and remove -Speech from the first command. Run Tests/shipping_review.py with an output HTML path and four VRLValidation directories in the order main DX12, main DX11, speech DX12, speech DX11. The viewer embeds the frames. Keep private model captures local.

| Capture | Reference | DX12 pixels | DX11 pixels |
|---|---|---:|---:|
| Repeat | Base | 52 | 52 |
| CoolWarm | Repeat | 220050 | 220050 |
| FaceSDF | Repeat | 47693 | 47693 |
| Bangs | Repeat | 7060 | 7060 |
| Sockets | Repeat | 1934 | 1934 |
| Skin | Repeat | 44191 | 44191 |
| Hair | Repeat | 38864 | 38864 |
| MatCap | Repeat | 113175 | 113175 |
| Specular | Repeat | 129156 | 129156 |
| Cloth | Repeat | 35860 | 35860 |
| Rim | Repeat | 852 | 852 |
| Ambient | Repeat | 45 | 45 |
| Point | Repeat | 165928 | 165928 |
| Cast | Repeat | 55637 | 55637 |
| ScreenRim | Repeat | 5495 | 5495 |
| Contact | Repeat | 10236 | 10236 |
| Inner | Repeat | 11745 | 11745 |
| Smooth | Inner | 1755 | 1755 |
| CharacterGrade | Repeat | 215835 | 215835 |
| GlobalGrade | CharacterGrade | 260122 | 260122 |
| Emission | Repeat | 58165 | 58165 |
| Bloom | Emission | 38680 | 38680 |
| Brow | Repeat | 96 | 96 |
| Outline | Repeat | 18830 | 18830 |
| Debug | Repeat | 215987 | 215987 |
| Paint | Repeat | 218257 | 218257 |
| Normals | Repeat | 11485 | 11485 |
| Ramp | Repeat | 4411 | 4411 |
| Spot | Repeat | 174814 | 174814 |
| ExtraSun | Repeat | 179705 | 179705 |
| Body | Repeat | 7775 | 7775 |
| Blend | Bangs | 41 | 41 |
| Overlap | Repeat | 55856 | 55856 |
| Protected | Overlap | 6980 | 6980 |
| FinalRepeat | Repeat | 51 | 51 |
| Baked | NoShadow | 7044 | 7044 |
| NoShadow | Repeat | 45 | 45 |
| ShadowRig | NoShadow | 13319 | 13319 |
| OpenA | Closed | 6020 | 6007 |
| StaticA | Closed | 5544 | 5532 |
| OpenA | StaticA | 555 | 542 |
| OpenO | Closed | 6403 | 6401 |
| Return | Closed | 38 | 45 |
| Reveal | NoReveal | 8429 | 8416 |

## Historical single-map baseline (38 captures)

UE 5.9, /Game/NewMap, 800 x 600 offscreen. Both Direct3D runs exited normally, loaded 31 core assets and wrote 38 frames each. Sample and Base are source frames. FinalRepeat matched Repeat exactly on both devices. The initial Base to Repeat transition changed 13 pixels above threshold. Cold DX12 startup took about 30 seconds for mesh proxies in one run.

The sample now has a native Game target to link the runtime plugin and a default game map. The diagnostic executable uses the cooked Shipping content with a temporary camera, lights and material overrides. The ordinary build excludes the driver. These measurements do not cover ordinary player spawn framing, Editor UI, other maps, hardware or models.

## Reproduce from PowerShell

Close the editor. Use UE 5.9 with Win64 C++ tools and Python with NumPy and Pillow. Pass -Engine with the Engine folder if needed.

```powershell
./BuildShipping.ps1 -Probe
./BuildShipping.ps1 -Probe -DX11
./BuildShipping.ps1
```

Probe builds exit automatically. Inspect events.txt, PNGs and changes.csv under Saved/Run-*/Saved/VRLValidation. Only Saved/ShippingGame/Windows is the regular build. Rebuild without -Probe last. The runner checks completeness, not artistic correctness.

## Interpretation

Counts are pixels where the largest absolute 8-bit RGB channel change exceeds 12. Compare within each API. A response demonstrates a change, not a visual match to Unity or independent verification of every parameter.

- Blend vs Bangs is inconclusive. Retest with a larger overlap between the SDF and fringe. Brow is local and Ambient is subtle. Review both at closer range.
- Dynamic and baked fringe masks both affected the image. Animated hair tracking and deformation over time still need a moving fixture. Deformation captured a reference pose at LOD 0 with 4096 vertices.
- Sockets combines eye controls. Grade differences alone do not prove perfect background exclusion. NoShadow is a control after switching away from the dynamic mask.

| Capture | Reference | DX12 pixels | DX11 pixels |
|---|---|---:|---:|
| Repeat | Base | 13 | 13 |
| CoolWarm | Repeat | 186902 | 186902 |
| FaceSDF | Repeat | 45385 | 45385 |
| Bangs | Repeat | 9506 | 9506 |
| Sockets | Repeat | 1936 | 1936 |
| Skin | Repeat | 56904 | 56904 |
| Hair | Repeat | 39288 | 39288 |
| MatCap | Repeat | 136349 | 136349 |
| Specular | Repeat | 135025 | 135025 |
| Cloth | Repeat | 31278 | 31278 |
| Rim | Repeat | 1653 | 1653 |
| Ambient | Repeat | 24 | 24 |
| Point | Repeat | 177488 | 177488 |
| Cast | Repeat | 48700 | 48700 |
| ScreenRim | Repeat | 6896 | 6896 |
| Contact | Repeat | 9967 | 9967 |
| Inner | Repeat | 10578 | 10578 |
| Smooth | Inner | 1128 | 1128 |
| CharacterGrade | Repeat | 215573 | 215573 |
| GlobalGrade | CharacterGrade | 1017 | 1017 |
| Emission | Repeat | 61583 | 61583 |
| Bloom | Emission | 95275 | 95275 |
| Brow | Repeat | 47 | 47 |
| Outline | Repeat | 17456 | 17456 |
| Debug | Repeat | 213774 | 213774 |
| Paint | Repeat | 212076 | 212076 |
| Normals | Repeat | 13715 | 13715 |
| Ramp | Repeat | 3792 | 3792 |
| Spot | Repeat | 193174 | 193174 |
| ExtraSun | Repeat | 103063 | 103063 |
| Body | Repeat | 9975 | 9975 |
| Blend | Bangs | 9 | 9 |
| FinalRepeat | Repeat | 0 | 0 |
| Baked | NoShadow | 9436 | 9436 |
| NoShadow | Repeat | 13 | 13 |
| ShadowRig | NoShadow | 15039 | 15039 |
