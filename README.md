# Unreal Stylized Tools

**VRL Stylized Tools** is a character shading toolkit for **Unreal Engine 5.9**. Convert a character to Toon materials, shape its face and hair shadows, then freeze an animation frame and rotate the light to inspect how the shadows meet.

The project includes a C++ Slate editor, runtime components, HLSL shading code, Python material builders and a sample level. It adapts the workflows of the Unity version to Unreal's material system and scene captures.

[Quick start](#quick-start) · [Feature guide](#feature-guide) · [Face and hair](#face-and-hair) · [Before and after](#before-and-after) · [Development](#development)

## Quick start

The tested setup is Windows with Unreal Engine 5.9 and a C++ toolchain configured for Unreal. For a standalone install, copy [Plugins/VRLStylized](Plugins/VRLStylized) into your project's Plugins directory. Close the editor and rebuild the Editor target if needed. Enable **VRL Stylized** and open **Tools → VRL Stylized Tools**. Templates, render targets and parameter collections live in the plugin under **/VRLStylized/Core**. No sample map or Python generation step is required.

To build the sample project instead, run the following commands.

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

### Adapting a different character

Start with the imported actors in the level. If only one hair or clothing piece appears in **Material to edit**, click **Parent model** one level at a time. Confirm the slot count before applying a batch. Keep unrelated characters outside the selected hierarchy. Empty mesh components and editor helpers are skipped in the slot picker.

The compatibility checker and converter inspect simple Base Color inputs, including a texture multiplied by a tint, and common texture and color parameter names. For custom graphs, expose a non-virtual sRGB Texture2D as **Base Texture** and an optional **Base Color Factor**. Procedural layers, UV transforms and paint masks may require manual adjustments. Transparent surfaces stay on their original materials.

Use **Calibrate from eye bones** for a rig with distinct eye anchors. Namespaces, common side suffixes, VRM-style names and several Chinese and Japanese names are supported. Check orientation with **Preview Face Coverage**. With missing or ambiguous eye bones, choose the head manually and use two marker actors or the socket UV regions. Use your own UV0 layout in **Open UV Region Picker** before enabling **Socket Fill**. The original sample atlas is not applied to new characters.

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

**Animation Preview Controller** automatically expands an individual skinned part to its parent when the group shares one skeleton and component transform. Choose the common character root manually for more complex hierarchies. Open **Animation Preview Controller → Clips** and select an animation sequence. The largest compatible mesh by bounds supplies the pose. Matching preview components share it via Leader Pose. Parts with morph targets or deformation sampling can evaluate the same clip directly. Unmatched meshes are listed and stay in the scene pose. Choose a narrower **Animation Root** to isolate a branch.

Playback, stepping and Freeze Pose affect preview copies only. Skeleton retargeting and cloth physics are outside this preview workflow.

Open **Setup → Open Before / After** with Toon or Cool / Warm active. Compare the original and converted appearance from the scene or a camera. Drag the divider, swap sides, change orientation, toggle labels or pause the view.

**To inspect the shadow crossing the nose**

1. Switch to **Shadow Comparison**. The panels show **Face SDF** and **SDF + Bangs**.
2. Choose a compatible animation sequence or drag one into the preview. Play, loop, scrub or step through frames. Use **Freeze Pose** to hold the geometry while lighting remains live.
3. Sweep **Light Yaw** across the face or enable **Auto Light Rotation**. Change elevation to check the fringe shadow under different light angles.
4. Use **Reset Light** and **Stop & Return to Scene Pose** when finished.

Animation preview uses temporary copies of compatible skeletal meshes. For local-space or mesh-space rotation additive clips, **Base Pose** accepts a compatible full-pose sequence. Leave it empty for the skeleton reference pose. Set **Base Frame** for a still pose or enable **Sync Playback** to match the two clips by percentage. **Additive Weight** ranges from 0 (base only) to 1 (full delta). Freeze locks both layers. The original additive reference settings are preserved. Pieces with incompatible skeletons need their own rig or animation setup. The split view is an editor inspection tool.

## Ambient lighting

Add a movable **Sky Light** with a captured sky or specified cubemap. Recapture after changing a static sky. In **Material → Base Shading → Lighting**, adjust **Environment fill** from 0 to 2 (default 0.5). This works independently of the directional light controller. Toon uses Shadow Tint and Cool / Warm uses Cool Color. Regular surfaces evaluate diffuse sky harmonics along the edited normal. Clean face and Match Face use the constant terms so small normal changes do not introduce facial shadows.

Existing material instance overrides take priority. For a sky-only comparison, set the separate Body Skin **Ambient Fill** offset to zero. A missing or black sky provides no environment contribution.

## Additional lights

With the **Stylized Lighting Controller** on the main Directional Light, place a Point Light, Spot Light or another Directional Light in the level. Enable viewport Realtime. Start with a colored Point Light a metre in front of a regular Toon surface. Adjust intensity, color and attenuation radius on the light itself. Move it outside its radius to check that the contribution disappears.

The controller selects up to four additional lights per world by estimated strength, using the cast focus pivot when available. New lights are discovered every quarter second. Cel and Cool / Warm diffuse and standard highlights accumulate before MatCap without adding another shadow tint. Clean face overrides still apply. The Unlit path uses centimetres converted to metres for inverse square falloff. Only the key supplies projected shadows. Rect Lights, light functions and lighting channels are not evaluated.

## Real-time cast shadows

Select a character root and open **Lighting → Stylized Lighting Controller**. Add a controller to the directional key, then click **Focus Cast Shadow on Target**. Save the level to keep the focus binding. The feature starts disabled. One shared 1024 × 1024 orthographic depth map covers Toon receivers around the focus actor. The controller follows the combined bounds of its attached mesh components.

1. Enable **Cast Shadows** on the directional light and the occluding mesh. Move an opaque cube between the light and a regular Toon surface. Enable viewport Realtime.
2. Adjust **Shadow Strength** on the key and **Shadow tint** on the material. Use **Edge Softness** to filter the depth comparison. Increase **Depth Bias** for self-shadow speckles or decrease it if contact edges appear detached.
3. Keep **Capture Width** just wide enough for the character. Increase **Caster Distance** to include occluders farther toward the light. Objects outside the capture cannot contribute.
4. **Clean Face Lighting** and **Match Face** deliberately protect their regions. To test scene shadows on the body, choose **Original** under Body Shading. Check **Rendering Debug View → Shadow** and return to **Final**.

The Unlit shader compares receiver depth against a light-space capture. This adds a render pass while active and does not use Unreal's Virtual Shadow Maps. Opaque and masked scene geometry visible to the capture can contribute. Translucent or hidden shadow-only casters and simultaneous independent viewport worlds are outside this implementation. The caster exclusion list refreshes twice per second.

## Rendering and diagnostics

- **Inner Outline** combines depth and normal edges. Compare Depth Edges, Normal Edges and Combined Edges before returning to Final. Smooth Normal Outline reduces noise in normal edges.
- **Screen Space Rim Light** supports the key direction, a manual angle or all sides. **Contact Shadow** adds short-range occlusion with face and socket protection and per-material receive strength.
- **Stylized Bloom** can isolate visible Toon emission. Enable **Material → Emission** first. **Stylized Color Grading** supports **Character Only**, character filtering, tonal colors and look presets. Shared rendering settings can affect other characters in the level.
- **Rendering Debug View** isolates base color, world normals, shadow, face SDF, specular, rim, UV checker, emission, hair shadow, shadow mask and overlap. **Body Skin Diagnostics** adds face coverage, socket masks, lid shadows, pupil projection and boundary checks.
- **Environment** provides studio preview and exposure controls. In Rendering → Rendering Environment, **Unity Style Preset** uses fixed +1.25 EV calibrated for NewMap and the Neutral curve. Use **Game Settings** in the viewport and enable post processing in Before / After. **Unreal Film Curve** at 0 keeps Neutral and at 1 returns to the engine film curve. **Restore Environment** disables the level-wide volume. Adjust exposure for other levels. Exposure and tone mapping affect the final image. The Unlit Toon materials use a custom lighting rig, so additional lights and cast shadows can differ from Unity URP.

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

User-generated instances, masks and presets remain under **/Game/VRL**. Migrate these with your characters. The sample project includes exact package redirects for legacy templates. Verify your cooked build on the target platform.

## Runtime and Shipping checks

See [Win64 Shipping validation](SHIPPING_VALIDATION.md) for the DX11 and DX12 results, limitations and build commands.

[Runtime performance results and profiling commands](RUNTIME_PERFORMANCE.md)
