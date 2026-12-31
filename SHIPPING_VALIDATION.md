# Win64 Shipping validation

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
