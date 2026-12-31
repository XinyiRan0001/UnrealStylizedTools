# Unity to Unreal feature parity audit

Source snapshot of the local working trees, including uncommitted changes. Unity HEAD 1f46565, Unreal HEAD 987aff4. Paths below are relative to Unity Assets/VRLStylized and Unreal Plugins/VRLStylized. Editor paths on Unreal refer to Source/VRLStylizedEditor, runtime paths to Source/VRLStylizedRuntime. Panel refers to VRLStylizedEditor.cpp. Generator refers to Content/Python/build_toon.py.

This review traces source paths and selected formulas. It does not certify that saved Unreal material graphs contain the current generated code, that existing instances use template defaults, or that rendered images match. No new editor, GPU or packaged build tests were run for this audit.

## P0 - Visible shading differences

| Finding | Unity evidence | Unreal evidence | Acceptance check |
|---|---|---|---|
| Missing Body Shading mode selector | Editor/StylizedModelWindow.cs 1039-1064 and Shaders/Toon.shader 592-605. Auto uses clean lighting plus two socket regions. Match Face also works for separate skin. Original keeps the regular path. | Panel 1466 and 1900 onward relabel Softness on Body Skin. Shaders/BodySkin.ush 13-18 uses a softened normal band. No corresponding three-way dispatch found. FaceMatchShadow controls the palette, not this branch. | Compare a shared head/body slot and separate arm slot under a moving key, with MatCap and a cast shadow. Test each mode and independent body softness. |
| Skin masks exist but lack dedicated assignment controls and have different scope | Editor/StylizedModelWindow.cs 751-780 and Toon.shader 686-694. Skin Mask scales the added scatter and transmission. Thin Areas scales transmission only. | Generator 609-616 creates SkinMask and ThinMap. Panel 1878-1898 exposes amount, tint, scatter, width and backlight. The diagnostic at 2447 only previews the mask. BodySkin.ush 93-119 mixes the broader skin result using max(faceMix, saturate(SkinMask.r * SkinAmount)). | Test black, gray and white maps on face, neck and ears. A black skin mask should suppress added skin light without switching the base palette. Provide assign and clear for both maps. |
| Hair caster selection has different granularity | Editor/BangsShadowEditor.cs 196-199 filters submeshes. Runtime/FaceFrame.cs 100-103 draws slots matching the chosen material across renderers. | Panel 810-862 iterates LOD0 indices. Panel 2133-2149 binds one source mesh. VRLFaceFrame.cpp 102-110 captures the entire component. HairSlot identifies the receiver and does not filter caster sections. | Test both baked and live shadows with bangs and rear hair in different slots on one mesh, then bangs split across two components. Compare against isolated bangs. Shared slots may require an explicit region mask. |
| Main and additional light response differs | Toon.shader 535-537, 568-575, 646-649 and 686-729 use SH, shadow attenuation and additional lights in applicable variants. Clean lighting deliberately suppresses some effects. | Generator 578 uses MSM_UNLIT. Shaders/BaseLighting.ush, Lighting.ush and VRLLightingController.cpp implement a custom rig. No equivalent general scene light loop or URP attenuation input found. Contact Shadow serves a separate purpose. | Compare key only, a moving occluder, a point light and sky illumination independently. Decide whether to add equivalent inputs after measuring the difference. |

Template defaults also differ. Toon.shader 49, 58 and 110-113 starts with Face Enabled off, Body Softness 0.09, Skin Enabled off and scatter 0.18. Generator 124 and 613-616 specifies FaceEnabled 1, Softness 0.081, SkinAmount 1 and Scatter 0.25 for the body path. FaceWeight and calibration affect visible coverage. Compare actual instance overrides before changing defaults.

## P1 - Workflow and portability

- **Material scope.** Unity uses one Toon shader. Unreal distinguishes Toon, Toon Auto and Body Skin (Panel 193-195). Toon.ush has a UV face path, while the full tracked face, shadow blending and skin controls require Body Skin (Panel 561, 1879, 2111, 2244). Check that batch conversion makes the required material type apparent.
- **Packaging.** Panel 193-195 recognizes specific /Game/VRL paths. VRLInnerOutline.cpp 167-208 loads project materials there. Copying the plugin folder alone does not provide those assets. Verify in a clean project and cooked build with no sample character. The frontHair string in Panel 2594-2604 is under VRLBangsTest, not evidence of a production naming requirement.
- **Animation and comparison.** Editor/AnimationPreviewController.cs resolves Unity clip roots. AnimationPreview.inl 68-107 filters compatible skeletons, rejects additive sequences and creates preview components. SplitComparison.inl 453-531 exposes view, camera, shadow comparison, freeze, orbit and frame controls. Check a multi-part character with different skeleton assets, including clothing. Matching controls cannot repair incompatible rigs.
- **Screen effects.** Runtime/StylizedOutlineFeature.cs uses URP render passes. VRLInnerOutline.cpp 27-75, 122-149 and 335 onward uses filtered captures including character layers. Character Only exists. Compare occlusion, overlapping characters, layer filtering, camera switching and GPU cost. Layer names and Unity layer masks are distinct data.
- **Documentation.** The Unreal README still describes a 5.8 prototype. Confirm the supported engine range against tested builds before publishing.

## P2 - Missing convenience tools

- No equivalent dedicated character depth-of-field workflow found. Unity Runtime/StylizedDepthOfField.cs 8-19, Editor/StylizedModelWindow.cs 210-257 and Shaders/OutlineComposite.shader 413 onward implement target tracking, near/far transitions and focus preview. Unreal BEFORE_DOF specifies ordering only. Native camera settings remain available.
- No equivalent one-click sphere and light demo or add-target-to-scene action found in the Slate panel. See Unity Editor/StylizedModelWindow.cs 1327-1357. Standard Unreal placement is available.

## Counterparts found - no claim of pixel parity

| Area | Unity source | Unreal source and verification notes |
|---|---|---|
| Base, Cool / Warm, painted shadows, edited normals, rim | Toon.shader, StylizedModelWindow.cs | ArtControls.ush, BaseLighting.ush, MaterialRim.ush and generator. Verify transformed normals and mask polarity. |
| Hair, MatCap, cloth, specular and emission | Toon.shader 308-344 and material sections | Hair.ush 7-44 mirrors flow weighting and ring latitude. HairNormals.ush, MatCap.ush, Cloth.ush, Specular.ush, Emission.ush exist. Compare mesh axes and imported normals before adjusting highlights. |
| Face SDF, eye sockets, pupil, fringe blending | FaceSdfEditor.cs, FaceFrame.cs, BangsShadowEditor.cs | FaceSDF.inl, VRLFaceFrame.cpp, BodySkin.ush, generator 383-398. Check UV orientation and calibrated forward direction. |
| UV picking and ramp | UVRegionPicker.cs, UVRegionGeometry.cs, ToonRamp.cs | BrowPicker.inl, ToonRamp.inl and VRLToonRamp.cpp. Both generate 512 by 1 ramps. Compare color space and hard stops. Panel 1760 and 2192 describe different V conventions for brow bounds and eye regions. |
| Outline, strain and inner smoothing | DeformationOutline.cs, StylizedOutlineFeature.cs | VRLDeformationOutline.cpp, DeformationTest.inl, InnerOutline.ush, OutlineCapture.ush. Validate LOD changes and animated seams. |
| Rim, contact, brow reveal, bloom, grading, lighting and debug | OutlineComposite.shader, StylizedLightingController.cs, StylizedModelWindow.cs 49-50 | ScreenRim.ush, ContactShadow.ush, BrowReveal.ush, Bloom.ush, StylizedGrade.ush, VRLLightingController.cpp and Panel 1235-1247. Compare debug outputs before tonemapping. |
| Conversion, restore, presets and navigation | StylizedModelWindow.cs 1188-1303, CharacterPreset.cs, ToolkitNavigation.cs | BatchMaterials.inl, PresetPanel.inl, PresetStyles.inl, Panel 1338-1436. Test restore after reopening and duplicate role mapping. Unsupported inputs may be skipped. |
| Compatibility, performance and optimization | ModelCompatibility.cs, ShaderPerformance.cs | ModelCompatibility.inl, ShaderPerformance.inl and PerformancePanel.inl. Estimates are not GPU timings. Unity keyword checks do not translate directly. |

## Recommended sequence

1. Restore Body Shading modes and independent softness. Align skin mask controls and math using the same neutral material fixture.
2. Add caster selection by component and material section to both baked and live paths.
3. Capture the same pose, camera, exposure, light direction and texture settings in both engines. Compare ungraded base color, shadow coverage, then final color. Repeat with a second model.
4. Resolve project asset dependencies and test deployment. Keep optional camera and demo tools last.
