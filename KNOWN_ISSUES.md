# Known issues and test limits for v0.9.0-beta

## Installation and builds

- The binary package was built for UE 5.9.0 Win64, build ID 61469031. Other engine builds, operating systems, consoles, mobile devices and VR are unverified. The Mobile material optimization preset does not establish mobile platform support.
- Keep the precompiled metadata. Cleaning the plugin's Intermediate folder can break precompiled builds. Re-extract the original ZIP if that happens.
- The standalone test covers editor workflows. DX11 and DX12 Shipping measurements come from the sample project. Verify the cook and runtime in your own host, especially for assets loaded by path.
- A clean user directory does not clear the GPU driver cache. Published startup observations cannot predict a first launch on a new machine.

## Character setup

- Automatic classification can confuse combined materials, unusual names and shared skin, hair or eye slots. Review **Preview Detected Slots** and adjust ambiguous assignments manually.
- Conversion supports common base texture and tint inputs. Custom graphs, virtual textures, layered materials and complex alpha graphs may need manual reconstruction. Inspect lashes and transparent edges before saving.
- Calibrate Face SDF for each rig. Unusual eye placement, asymmetric geometry and stylized proportions may need manual anchors or curve edits. Mouth response needs recognized animated morphs. Bone-only jaw motion does not drive lip SDF.
- If fringe and back hair share a material, separate their assignments before binding. Rebind dynamic hair after changing the mesh or slots. Apply runtime material edits to the active instance after binding.
- Modular animation preview depends on compatible skeletons and transforms. Check each mesh during playback. A common parent alone does not guarantee compatible skinning.

## Rendering and performance

- Use one VRL Screen Effects actor per persistent level. Quality applies to the current world. Low pauses Contact Shadow and Stylized Bloom. Medium pauses Contact Shadow. Checkboxes retain authored values while paused.
- The shadow system uses captures. Material-only hair motion can lag when bones stay still. An idle interval of one forces refresh at extra cost. Cinematic allocates a 1024 x 1024 mask per active character.
- Animated crowds can remain expensive on Low. In the sample stress test, 20 independently animated instances still triggered about 18 fringe captures per frame on Low. Reducing mask resolution alone did not guarantee higher FPS. Profile your target scene and consider baked masks for background characters.
- Capture-based scene shadows have finite coverage. Adjust the lighting controller's focus, width and depth bias if a character falls outside the capture.

## Reporting a problem

Include the engine version and build ID, plugin version, GPU and driver, graphics API, quality tier, affected mesh and material type, minimal reproduction steps and a screenshot. State whether it happens in the editor, Play or a packaged game. Remove sensitive paths and private assets from logs before sharing.
