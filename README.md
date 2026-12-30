# Unreal Stylized Tools

**VRL Stylized Tools** is a character shading toolkit for **Unreal Engine 5.9**. Convert a character to Toon materials, shape its face and hair shadows, then freeze an animation frame and rotate the light to inspect how the shadows meet.

The project includes a C++ Slate editor, runtime components, HLSL shading code, Python material builders and a sample level. It adapts the workflows of the Unity version to Unreal's material system and scene captures.

[Quick start](#quick-start) · [Feature guide](#feature-guide) · [Face and hair](#face-and-hair) · [Before and after](#before-and-after) · [Development](#development)

## Quick start

The tested setup is Windows with Unreal Engine 5.9 and a C++ toolchain configured for Unreal. Clone the full project. The plugin references materials, render targets and parameter collections in [Content/VRL](Content/VRL).

```powershell
git clone https://github.com/XinyiRan0001/UnrealStylizedTools.git
cd UnrealStylizedTools
.\BuildEditor.ps1 -Engine "C:\Program Files\Epic Games\UE_5.9\Engine"
```

Adjust the engine path to your installation. Close the editor before building. Open [UnrealStylizedTools.uproject](UnrealStylizedTools.uproject), load **/Game/NewMap** and choose **Tools → VRL Stylized Tools**. The generated materials are included. You can start without running a Python builder.

1. Select the character root in the Outliner and click **Use selected model**. Include the head, hair and clothing in the same hierarchy. Check **Material to edit** to confirm which component and slot you are changing.
2. In **Setup**, run **Model Compatibility Checker**. For an imported character, use **Apply Toon to selected models** or **Apply Toon to This Slot**. Supported base textures and tints are carried over. Check the conversion summary for skipped transparent or unsupported slots.
3. Select the face slot and choose **Apply Body Skin to This Slot** if needed. Follow [Face and hair](#face-and-hair) for calibration. On the sample character, inspect the existing materials before converting anything.
4. In **Lighting**, choose a directional light and click **Add Lighting Controller**. Rotate the light to check the shading. Enable viewport **Realtime** for live previews.
5. Use **Save All** to keep generated assets and level bindings. To return to the recorded assignments, choose **Restore originals and end comparison**. Generated assets remain available for reuse.

## Feature guide

Use the panel search to find a control by name. Pin frequently used sections to Favorites. A material edit affects every mesh using that instance.

| Tab | What you can do |
| --- | --- |
| **Setup** | Check UV0, normals, tangents, skeleton bindings and material slots. Convert individual slots or multiple models, compare Original, Toon and Cool / Warm, restore backed-up assignments and open the split view. |
| **Material** | Edit base color, texture simplification, color steps, saturation, light bands, ramps, shadow boundaries, shadow masks, normals, highlights, emission, rim lighting and outlines. |
| **Character** | Calibrate the head, generate a face SDF, position eye shadows, bake or animate bangs shadows, blend shadows and bind animation-driven outlines. |
| **Lighting** | Control the directional key, fill and rim. Try Studio, Daylight, Sunset or Night. Restore the original key or use material-local lighting when no controller is active. |
| **Rendering** | Inspect debug views and configure inner outlines, screen-space rim, contact shadows, brow visibility, bloom, grading and the preview environment. |
| **Performance** | Inspect LOD 0 triangles, renderers, slots, materials, texture estimates and active features. Review optimization changes before applying them. |
| **Presets** | Save and apply material styles, local skin settings or a character preset. Review role mappings and optionally include scene lighting and shared rendering settings. |

### Material controls

- **Base Shading and Custom Toon Ramp Editor** — tune the light threshold and band softness. Add gradient stops, choose hard, linear or smooth transitions and adjust widths. Cool / Warm replaces the Toon ramp while preserving the saved gradient.
- **Shadows & Boundary** — control shadow tint, boundary color, width, feather and opacity. Use **Shadow Mask** to darken or lift painted areas. **Normal Editing** adjusts shading normals using shape, axis, center, radii, weight and a mask.
- **Hair Shading** — set strand direction, flow, breakup, primary and secondary highlights, hair rings and normal smoothing. **MatCap** adds a view-dependent reflection with a mask, tint, rotation and blend mode. Pearl, Steel and Satin are included.
- **Stylized Specular and Cloth Shading** — shape highlights or tune fabric sheen, gloss, roughness and fiber direction. Hair shading takes priority on hair materials. The cloth mask controls where fabric reflections replace standard highlights.
- **Emission and Rim Light** — mask emissive color and control its bloom contribution. Material rim follows the surface normal. Use **Rendering → Screen Space Rim Light** for a pixel-width silhouette.
- **Outline** — tune color and thickness. Bind **Animation-driven outlines** to vary width with mesh stretch and compression. Smooth Normal Outline is available under **Rendering → Inner Outline**.

### Body and skin

In **Material → Shadows & Boundary**, choose **Auto** for shared face and body skin with clean face lighting and two configured socket regions. Use **Match Face** on separate skin materials. **Original** uses the regular band transition. Body Shadow Softness defaults to 0.09.

Enable **Material → Skin Shading** for diffuse wrap and edge transmission. Start with **Soft Face**, **Body** or **Ears** and rotate the light behind the model. **Artistic Skin** provides separate Soft Toon, Hard Cel and Artistic Skin controls on Body Skin materials.

| Linear mask | White | Black |
| --- | --- | --- |
| Mask (R) | Apply both skin effects | Suppress scatter and transmission |
| Thin Areas (R) | Allow backlighting | Block backlighting and retain scatter |

Empty masks act as white. Disable sRGB for data masks. **Create and Assign Linear PNG** creates an editable skin mask. Paint the PNG externally and reimport it.

## Face and hair

### Face SDF and eyes

1. Start in a neutral pose. In **Character → Face shading**, calibrate from eye bones, manual eye anchors or both socket UV regions. Use the tracked-frame flip if the projection faces backwards.
2. Check **Preview Face Coverage**. Adjust the face boundary and click **Generate and assign Face SDF**. The signed distance field controls where the light-to-shadow transition crosses the face.
3. Adjust strength, softness, offset and vertical light influence. **Clean Face Lighting** suppresses competing highlights. **Match Material Shadows** shares the material palette. Disable it to choose a separate face tint.
4. Use **Socket UV Regions → Open UV Region Picker** to locate both eyes on UV0. Inspect **Socket Mask**, then adjust socket fill, lid shadow height, angle, softness, pupil projection size and light response. These controls preserve the eye artwork.

### Bangs Shadow

1. Keep the character root targeted and the calibrated face slot selected. Under **Character → Bangs Shadow**, choose **Bangs material**. Check **Source meshes** and the zero-based slot numbers.
2. All slots using that material under the target contribute together. Static and skeletal meshes can contribute to the same mask. If the back hair uses the same material, assign a separate instance to the fringe first.
3. Click **Bake and Assign Bangs Mask** for a fixed silhouette that moves with the light. Use **Preview Bangs Shadow** to check the projection. Tune tint, strength, light travel, vertical drop and edge softness.
4. For animated hair, click **Dynamic Hair Shadow → Bind Dynamic Hair** in a neutral pose. Binding creates a baked fallback when needed. Disable **Enable Dynamic Hair Shadow** to use the fallback. Rebind after changing meshes or slot assignments.
5. Compare **Multiply**, **Min**, **Unified** and **Artistic** blending as the fringe crosses the SDF boundary. Inspect **Shadow Overlap** to see where both shadows apply.

Give each character its own face material instance. Legacy whole-mesh bindings remain active until rebound. Mixed-slot capture uses **M_VRLHairCaster** and follows the source bone pose. Validate cloth simulation and morph-only hair deformation separately.

### Hair Transparency

To reveal brows through the fringe, assign **Bangs** to the hair and **Feature** to the brows in **Material → Hair Transparency**. Isolate the brow using UV regions or masks. Enable **Rendering → Hair Transparency** and return the inner-outline debug view to **Final**. Adjust visibility, maximum gap and side fade to avoid revealing unrelated features.

## Before and after

Open **Setup → Open Before / After** with Toon or Cool / Warm active. Compare the original and converted appearance from the scene or a camera. Drag the divider, swap sides, change orientation, toggle labels or pause the view.

**To inspect the shadow crossing the nose**

1. Switch to **Shadow Comparison**. The panels show **Face SDF** and **SDF + Bangs**.
2. Choose a compatible animation sequence or drag one into the preview. Play, loop, scrub or step through frames. Use **Freeze Pose** to hold the geometry while lighting remains live.
3. Sweep **Light Yaw** across the face or enable **Auto Light Rotation**. Change elevation to check the fringe shadow under different light angles.
4. Use **Reset Light** and **Stop & Return to Scene Pose** when finished.

Animation preview uses temporary copies of compatible skeletal meshes. Additive sequences are excluded. Pieces with incompatible skeletons need their own rig or animation setup. The split view is an editor inspection tool.

## Rendering and diagnostics

- **Inner Outline** combines depth and normal edges. Compare Depth Edges, Normal Edges and Combined Edges before returning to Final. Smooth Normal Outline reduces noise in normal edges.
- **Screen Space Rim Light** supports the key direction, a manual angle or all sides. **Contact Shadow** adds short-range occlusion with face and socket protection and per-material receive strength.
- **Stylized Bloom** can isolate visible Toon emission. Enable **Material → Emission** first. **Stylized Color Grading** supports **Character Only**, character filtering, tonal colors and look presets. Shared rendering settings can affect other characters in the level.
- **Rendering Debug View** isolates base color, world normals, shadow, face SDF, specular, rim, UV checker, emission, hair shadow, shadow mask and overlap. **Body Skin Diagnostics** adds face coverage, socket masks, lid shadows, pupil projection and boundary checks.
- **Environment** provides studio preview and exposure controls. Exposure and tone mapping affect the final image. The Unlit Toon materials use a custom lighting rig, so additional lights and cast shadows can differ from Unity URP.

## Performance and presets

Run **Analyze Current Model** after edits. Texture estimates count assigned mip chains and exclude render targets. Use an on-device profiler to measure GPU time and residency.

**Shader Feature Optimization** offers Standard, Mobile and High Quality. Standard disables hair flow. Mobile reduces more shading layers. High Quality restores values reduced by the window when they have not been edited since. Save a character preset before making batch changes.

**Character Preset Manager** maps materials by identity, name and role. Review ambiguous matches and skip unrelated slots. Lighting and rendering options affect the scene. Use **Material Presets** for individual styles.

## Development

| Location | Contents |
| --- | --- |
| [Editor](Plugins/VRLStylized/Source/VRLStylizedEditor) | Slate panels, conversion, calibration, comparison, animation preview, presets and analysis |
| [Runtime](Plugins/VRLStylized/Source/VRLStylizedRuntime) | Face tracking, dynamic captures, lighting, deformation, material backups and render effects |
| [Shaders](Plugins/VRLStylized/Shaders) | HLSL fragments embedded in generated materials |
| [Python](Plugins/VRLStylized/Content/Python) | Material builders, upgrades and texture generation |
| [Tests](Tests) | Shader checks, editor workflows and offscreen rendering tests |

After C++ edits, close Unreal and rebuild with **BuildEditor.ps1**. Shader fragments are embedded in material graphs. Back up modified assets before running the relevant builder under **Tools → Execute Python Script**. If the mixed-slot capture material is missing, run **build_hair_caster.py**.

For editor regression tests, open **NewMap** and run `Automation RunTests VRL.Editor.` from the Unreal console. Python rendering tests use specific maps, fixtures and launch flags. Run them in a disposable editor session and leave test changes unsaved.

The project uses assets under **/Game/VRL**. When moving to another project, migrate the referenced content with the plugin and verify the cooked build on your target platform.
