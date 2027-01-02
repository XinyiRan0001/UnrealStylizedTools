# VRL Stylized Tools v0.9.0-beta

**Unreal Engine 5.9.0 · Windows x64 · Editor and runtime plugin**

Convert character materials, shape face and fringe shadows, and compare the result while scrubbing an animation or rotating the key light. The Slate editor handles authoring. Runtime components drive lighting, face and hair tracking and screen effects.

[Installation and upgrades](INSTALLATION.md) · [Known issues](KNOWN_ISSUES.md) · [Changelog](CHANGELOG.md) · [Performance](RUNTIME_PERFORMANCE.md) · [Crowd benchmark](STRESS_TEST.md)

[Download v0.9.0-beta for Win64](https://github.com/XinyiRan0001/UnrealStylizedTools/releases/tag/v0.9.0-beta) · Choose the plugin ZIP under **Assets** for a precompiled install.

## Quick start

**Using the precompiled plugin** — Close the editor. Extract `VRLStylized-v0.9.0-beta-UE5.9-Win64.zip` into the project's `Plugins` directory. Confirm `Plugins/VRLStylized/VRLStylized.uplugin` exists and keep the packaged Intermediate folder. Enable **VRL Stylized** in **Edit > Plugins**, restart and open **Tools > VRL Stylized Tools**. The tested editor build ID is 61469031.

**Using source** — Copy the [plugin source](Plugins/VRLStylized) into a C++ host and rebuild the Editor target with a matching Unreal toolchain. The [installation guide](INSTALLATION.md) covers upgrades, verification and rollback.

The plugin ships its core materials under `/VRLStylized/Core`. Bring your own character. The repository's sample scene, character assets and test harness are separate. No material generation step is required for the supplied templates.

### First character

1. Select the character root in the Outliner and click **Use selected model**. Include the head, hair and clothing in the same hierarchy. Check **Material to edit** to confirm which component and slot you are changing.
2. In **Setup**, run **Automated Character Validation > Validate Character**. For an imported character, use **Apply Toon to selected models** or **Apply Toon to This Slot**. Supported base textures and tints are carried over. Check the conversion summary for unsupported slots.
3. Select the face slot and choose **Apply Body Skin to This Slot** if needed. Follow [Face and hair](#face-and-hair) for calibration. On the sample character, inspect the existing materials before converting anything.
4. In **Lighting**, choose a directional light and click **Add Lighting Controller**. Rotate the light to check the shading. Enable viewport **Realtime** for live previews.
5. Use **Save All** to keep generated assets and level bindings. To return to the recorded assignments, choose **Restore originals and end comparison**. Generated assets remain available for reuse.

### Sample project from source

To build the sample project instead, run the following commands.

```powershell
git clone https://github.com/XinyiRan0001/UnrealStylizedTools.git
cd UnrealStylizedTools
.\BuildEditor.ps1 -Engine "C:\Program Files\Epic Games\UE_5.9\Engine"
```

Adjust the engine path to your installation. Close the editor before building. Open [UnrealStylizedTools.uproject](UnrealStylizedTools.uproject), load **/Game/NewMap** and choose **Tools → VRL Stylized Tools**. The generated materials are included. You can start without running a Python builder.

### Adapting a different character

Start with the imported actors in the level. If only one hair or clothing piece appears in **Material to edit**, click **Parent model** one level at a time. Confirm the slot count before applying a batch. Keep unrelated characters outside the selected hierarchy. Empty mesh components and editor helpers are skipped in the slot picker.

The compatibility checker and converter inspect simple Base Color inputs, including a texture multiplied by a tint, and common texture and color parameter names. For custom graphs, expose a non-virtual sRGB Texture2D as **Base Texture** and an optional **Base Color Factor**. Procedural layers, UV transforms and paint masks may require manual adjustments. Opaque, Masked and Translucent surfaces retain their blend mode. Translucent opacity uses Albedo alpha multiplied by Base Tint alpha. Separate opacity maps, refraction and procedural opacity are not transferred. Other blend modes keep their original materials.

**Automatic skin detection.** Select the attached character root and choose **Setup > Apply Toon to selected models**. The converter checks material and slot names such as Face, Body, Skin and VRoid SKIN, excludes common facial features and clothing, and upgrades matching Toon slots to Body Skin. Review ambiguous names before saving. For unnamed skin slots, use **Apply Body Skin to This Slot** manually.

### Automated Character Validation

Select one character root in **Setup > Automated Character Validation** and click **Validate Character**. Include attached parts under the same root. **Sample UV overlap** adds a sampled UV0 check. **Ping** selects the component owner and focuses the relevant slot. Run validation again after editing.

**Auto Fix and Revalidate** scans the current selection again in edit mode. One undo step covers successful repairs. Save the level after reviewing the results.

- Recover empty material slots only when the component backup has the same slot name and index and a valid original material.
- Recover missing head and eye bindings from recognized anchors. Manual markers are preserved.
- Match dynamic lip calibration to the assigned anatomical SDF when exactly one active face has valid baked detail data.

Shading classifications, skin shadow differences, alpha changes, hair bindings and missing mouth morphs require review. The checker compares settings and bindings. Inspect the actual result in Before / After, especially on shared UV atlases. Auto Fix does not rewrite textures, reimport meshes or run Automatic Character Setup.

### Automatic Character Setup

Select the character root and open **Setup > Automatic Character Setup**. Click **Preview Detected Slots** to review classifications, then **Apply Automatic Character Setup**. Check the result before Save All. The existing **Apply Toon to selected models** action remains available for a generic conversion.

- Skin and face slots use Body Skin and skin sync. Calibrate Face SDF separately for the current rig.
- Hair enables Hair Shading. Explicit fringe names also set the Bangs role. Clothing enables Cloth Shading.
- Eye slots retain the original base and opacity workflow with reduced specular and contact shading. Dedicated brow, lash, liner, iris, highlight and sclera slots can participate in Hair Transparency. Enable that effect separately in Rendering. For a shared face atlas use the UV Region Picker manually.
- Detection uses names, including common VRoid conventions. Generic or conflicting slots may be skipped. Review ambiguous names, especially accessories, before applying. Original backups are retained for Restore.

**Unified skin lighting.** Pin one character root with **Use selected model**. In **Setup**, apply Toon or click **Sync Skin Parameters** once for existing Body Skin instances. A calibrated face takes priority over a named face. Separate body materials use Match Face when Clean Face Lighting is on. Face shadow softness controls Body Shadow Softness, and the face ramp position drives the body ramp start. Face SDF and body normals still determine their own shadow shapes.

**Live Skin Sync** is enabled by default in Setup. Edit the source face in this panel to preview linked shadow colors, custom ramp, softness and lighting on the attached body. Disable it for independent edits. Manual sync works in either mode. Albedo, base tint, masks and eye projection remain local. Select the full character hierarchy and use distinct material instances for different characters. Editing a shared asset affects every user of that asset. Save All to keep the result.

Use **Calibrate from eye bones** for a rig with distinct eye anchors. Namespaces, common side suffixes, VRM-style names and several Chinese and Japanese names are supported. Check orientation with **Preview Face Coverage**. With missing or ambiguous eye bones, choose the head manually and use two marker actors or the socket UV regions. Use your own UV0 layout in **Open UV Region Picker** before enabling **Socket Fill**. The original sample atlas is not applied to new characters.

## Feature guide

The target, material slot and **Before / After** shortcut stay at the top. A material edit affects every mesh using that instance. Check the status message below the controls after each action.

- **Basic** hides specialized groups. **Advanced** shows every group on the active tab. The editor remembers this preference per project.
- Search across tabs using group names, common parameter labels, shader keys or actions. Try `Lip Motion Strength` or `HairRingSoftness`. Matching groups open automatically. Clear the search to restore their previous state. Some controls require a particular material or enabled feature.
- **Pin** saves a group. The **+** beside a material number or color saves a shortcut to that control. Open **Favorites** to use these shortcuts or filter pinned groups. Use **-** to remove a shortcut.
- **Reset** beside a material control copies the parent value. It affects linked skin settings when Live Skin Sync is enabled. Use Ctrl+Z to undo.
- **Expand** and **Collapse** affect the visible groups. Choose a tab to leave search or Favorites.

| Tab | What you can do |
| --- | --- |
| **Setup** | Check UV0, normals, tangents, skeleton bindings and material slots. Convert individual slots or multiple models, compare Original, Toon and Cool / Warm, restore backed-up assignments and open the split view. |
| **Material** | Edit base color, texture simplification, color steps, saturation, light bands, ramps, shadow boundaries, shadow masks, normals, highlights, emission, rim lighting and outlines. |
| **Face & Eyes** | Calibrate face shading, generate the SDF, adjust lip motion and place eye shadows. |
| **Hair** | Edit hair highlights and transparency roles, bake bangs shadows or bind moving hair. |
| **Motion** | Open Before / After for animation preview, pose freezing and shadow comparison. Configure animation-driven outlines. |
| **Lighting** | Control the directional key, fill and rim. Try Studio, Daylight, Sunset or Night. Restore the original key or use material-local lighting when no controller is active. |
| **Rendering** | Inspect debug views and configure inner outlines, screen-space rim, contact shadows, brow visibility, bloom, grading and the preview environment. |
| **Diagnostics** | Inspect LOD 0 triangles, renderers, slots, materials, texture estimates and active features. Review optimization changes before applying them. |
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

1. Start in a neutral pose. In **Face & Eyes → Face shading**, calibrate from eye bones, manual eye anchors or both socket UV regions. Calibration measures the selected LOD 0 skin section in eye spans and fits projection width, height, both shifts and depth. For an existing binding, click **Refit Face Projection** to measure again without replacing the anchors. Use the tracked-frame flip if the projection faces backwards, then refit. The fit changes the material instance, so use separate instances for different heads. If there are too few usable vertices, the previous projection is retained.
2. Check **Preview Face Coverage**. Click **Generate and Apply Anatomical SDF** for a new texture, then **Save All**. For a draft, click **Preview Anatomical Curve Only** to sample the nose and cheeks of the selected skin slot. The estimate uses the current projection and a neutral expression. A flat or heavily stylized nose may need manual refinement. Drag control points or edit their tangents. **Undo Edit** restores the previous curve. **Load Curve** reads the curve stored with a generated texture. To apply the preview, click **Generate and assign Face SDF**. The signed distance field controls where the light-to-shadow transition crosses the face.
3. Use **Contour Smoothness** to round the boundary before baking. Cyan is the editable curve and gold is the filtered result. Zero follows the original keys. **Load Curve** restores both the original keys and the smoothing value (zero for older assets). **Generate and assign Face SDF** creates a new 512 x 512 linear half-float texture. **Shadow Softness** adjusts the light transition live without rebaking. The shader applies a pixel-scale minimum to reduce aliasing on hard edges. Adjust strength, offset and vertical light influence. **Clean Face Lighting** suppresses competing highlights. **Match Material Shadows** shares the material palette. Disable it to choose a separate face tint.
4. Use **Socket UV Regions → Open UV Region Picker** to locate both eyes on UV0. Inspect **Socket Mask**, then adjust socket fill, lid shadow height, angle, softness, pupil projection size and light response. These controls preserve the eye artwork.

**Anatomical Face SDF 2.0** samples the front of the selected skin section in a neutral pose. For existing artwork, click **Load Curve**, then **Fit Facial Details to Draft**. This preserves manual keys while estimating nose, lip and chin relief. **Preview Anatomical Curve Only** also replaces the base curve. Use **Undo Edit** to recover the previous draft.

**Lip Height** positions the seam in projected texture space. **Lip Width** controls its vertical extent. **Lip Definition** scales the upper and lower lobes and the crease after smoothing. For a flat or open mouth, the estimate may be weak or disabled. Position the seam manually and raise definition if needed. **Chin Definition** adjusts the lower bulge. **Nose Definition** defaults to 1 for the fitted nose. Bake with **Generate and assign Face SDF**. The baked contour is the rest shape for Dynamic Facial SDF.

### Dynamic Facial SDF

Select the calibrated face slot in **Face & Eyes > Dynamic Facial SDF** and enable the effect. **Auto Detect Morph Targets** reads the face mesh and the assigned SDF's stored lip position and width. Generate an anatomical SDF with visible lip detail first. Save the level to keep the face component settings. Use **Debug Mouth Preview** in edit mode to animate one detected shape for two seconds.

Runtime reads evaluated morph weights and component overrides, including common VRoid Fcl_MTH vowels, jawOpen, mouthPucker, mouthFunnel, mouthSmile and selected viseme names. **Lip Motion Strength** scales the local displacement. **Lip Volume** controls rounding and stretching. **Jaw Influence** controls lower-lip travel and **Expression Smoothing** is a response time in seconds (zero for immediate response). A GPU warp adjusts the face distance field around the mouth. No texture is baked per frame. Custom Primitive Data indices 24 through 29 are reserved on enabled face meshes.

This effect requires animated morphs. It does not infer speech from audio, solve bone-only jaw rigs or animate the mouth interior. Unknown targets leave the static SDF unchanged. Retune for unusual rigs and re-detect after changing the face texture.

### Bangs Shadow

1. Keep the character root targeted and the calibrated face slot selected. Under **Hair → Bangs Shadow**, choose **Bangs material**. Check **Source meshes** and the zero-based slot numbers.
2. All slots using that material under the target contribute together. Static and skeletal meshes can contribute to the same mask. If the back hair uses the same material, assign a separate instance to the fringe first.
3. Click **Bake and Assign Bangs Mask** for a fixed silhouette that moves with the light. Use **Preview Bangs Shadow** to check the projection. Tune tint, strength, light travel, vertical drop and edge softness.
4. For animated hair, click **Dynamic Hair Shadow → Bind Dynamic Hair** in a neutral pose. Binding creates a baked fallback when needed. Disable **Enable Dynamic Hair Shadow** to use the fallback. Rebind after changing meshes or slot assignments.
5. Compare **Multiply**, **Min**, **Unified** and **Artistic** blending as the fringe crosses the SDF boundary. Inspect **Shadow Overlap** to see where both shadows apply.

Give each character its own face material instance. Legacy whole-mesh bindings remain active until rebound. Mixed-slot capture uses **M_VRLHairCaster** and follows the source bone pose. Validate cloth simulation and morph-only hair deformation separately.

### Hair Transparency

Enable **Rendering > Hair Transparency Pass** and set the inner-outline debug view to **Final**. In **Hair > Hair Transparency**, assign **Bangs** to the fringe. Use **Bangs Strength** as a master multiplier and a red-channel mask to limit coverage.

Assign **Eyebrow**, **Eyelash**, **Eyeliner**, **Iris**, **Highlight** or **Sclera** to individual Toon material slots. Select **Dedicated Mesh** only for isolated features. On a shared face, choose **UV Regions** or **Painted Mask** to limit the effect. A shared material has one visibility setting for its selected regions. The original **Feature** role remains available.

Select a character root and choose **Subtle**, **Anime** or **Strong** to update its named feature materials. Fine-tune **Feature Visibility**, **Maximum Gap** (metres) and **Side Fade** on each slot. Material instances shared by several characters affect all users. The capture uses the nearest visible masked layer, including alpha from translucent base textures, without changing the main material blend mode. Avoid separate procedural opacity graphs.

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

In **Rendering > Performance Scalability Settings**, choose Low, Medium, High or Cinematic for the current world. High is the default. Save the level to persist the choice. Use **Set VRL Quality** in Blueprint to switch at runtime. These settings control live fringe masks and screen effects. The material optimization presets below edit individual features.

| Tier | Live hair mask | Contact Shadow | Stylized Bloom |
| --- | ---: | --- | --- |
| Low | 128² | Paused | Paused |
| Medium | 256² | Paused | As configured |
| High | 512² | As configured | As configured |
| Cinematic | 1024² | As configured | As configured |

Test the mask in Play. Motion can force frequent captures even on Low. See [quality behavior](RUNTIME_PERFORMANCE.md) and the [animated stress test](STRESS_TEST.md).

Run **Analyze Current Model** after edits. Texture estimates count assigned mip chains and exclude render targets. Use an on-device profiler to measure GPU time and residency.

**Shader Feature Optimization** offers Standard, Mobile and High Quality. Standard disables hair flow. Mobile reduces more shading layers. High Quality restores values reduced by the window when they have not been edited since. Save a character preset before making batch changes.

**Character Preset Manager** maps materials by identity, name and role. Review ambiguous matches and skip unrelated slots. Lighting and rendering options affect the scene. Use **Material Presets** for individual styles.

## Standalone plugin validation

The v0.9.0-beta archive was extracted and tested without compiling in a fresh Blueprint-only host. The checks loaded 33 core assets, checked package dependencies, opened the Slate panel, exercised navigation and favorites, and verified a converted tint and Medium quality after reopening the level in a new process. Ten editor automation tests reported success. Manny and Quinn each converted two material slots from the installed High Characters template. The imported Body fixture was skipped because it requires the sample project.

This check covers the editor. The [Shipping regression](SHIPPING_VALIDATION.md) and [stress test](STRESS_TEST.md) use the sample project. Validate a cooked build of your own map before deployment.

Use a clean Win64 package built for the same Unreal Engine build as the destination project. For a precompiled install, copy the complete package into `Plugins/VRLStylized` with the editor closed. The descriptor belongs directly inside that folder. Keep the packaged binaries, intermediate build metadata, content, shaders and source together. Enable VRL Stylized, restart the editor and open **Tools > VRL Stylized Tools**.

To rebuild and test from the repository root, use PowerShell and a new output path. Building requires the Unreal C++ toolchain. The validation script runs a precompiled package in a fresh Blueprint project and leaves logs and test assets in the printed directory.

```powershell
$engine = "$HOME/Epic Games/UE_5.9/Engine"
$package = Join-Path $env:TEMP ("VRLPackage-" + [guid]::NewGuid().ToString('N').Substring(0,8))
& "$engine/Build/BatchFiles/RunUAT.bat" BuildPlugin "-Plugin=$PWD/Plugins/VRLStylized/VRLStylized.uplugin" "-Package=$package" -TargetPlatforms=Win64 -HostPlatforms=Win64 -Rocket -NoP4
if ($LASTEXITCODE) { throw "Plugin build failed" }
./ValidatePlugin.ps1 -Engine $engine -Package $package -TemplateCharacters
```

Omit `-TemplateCharacters` if the High Characters template is unavailable. The optional test mounts the installed template content temporarily for Manny and Quinn. The asset check reads [the core asset manifest](Tests/core_assets.txt) and rejects hard or soft package dependencies on `/Game/`. The editor test converts a generated material, saves its measured tint on a separate Body Skin instance, then reloads that instance and its level in another process. Conditional tests requiring the original sample assets may skip those cases. This test does not launch a cooked game or verify visual quality.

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
