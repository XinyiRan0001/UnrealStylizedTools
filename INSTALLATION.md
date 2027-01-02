# Install VRL Stylized Tools v0.9.0-beta

## Choose a package

The precompiled archive targets Windows x64 and Unreal Engine 5.9.0, editor build ID 61469031. It contains the plugin, its source, core materials, shaders and build metadata. The sample map, characters and test harness live outside the plugin. You can use a Blueprint project with the matching editor.

Check the engine build ID in `Engine/Binaries/Win64/UnrealEditor.modules`. For another build, use the source route below. Test upgrades on a project copy and back up any customized plugin assets.

## Install the Win64 archive

1. Close Unreal Editor. Keep a backup of the project, including the existing plugin. Move older copies outside all project and engine plugin directories.
2. In PowerShell, run `Get-FileHash .\VRLStylized-v0.9.0-beta-UE5.9-Win64.zip -Algorithm SHA256` in the download folder. Compare the hash with SHA256SUMS.txt. Stop if it differs.
3. Create a `Plugins` folder beside your .uproject if needed. Extract the ZIP directly into that folder. Keep the packaged Binaries, Intermediate, Source, Content, Resources and Shaders directories together.
4. Verify that the descriptor is at `YourProject/Plugins/VRLStylized/VRLStylized.uplugin`. An extra folder between Plugins and VRLStylized prevents the expected layout.
5. Open the project. In **Edit > Plugins**, enable **VRL Stylized** and accept the Python Editor Script Plugin and Editor Scripting Utilities dependencies. Restart when prompted.
6. Open **Tools > VRL Stylized Tools**. Let shader compilation finish. Enable **Show Plugin Content** in the Content Browser to inspect `/VRLStylized/Core`. No Python builder or sample map is required.

## Verify on a disposable level

1. Place a character and a directional light in the level. Select the character's common root in the Outliner. Click **Use selected model** and check the material slots.
2. Run **Setup > Automated Character Validation > Validate Character**. In **Automatic Character Setup**, select **Preview Detected Slots**. Verify the face, hair, eyes and clothing before applying automatic setup.
3. Open **Lighting**, choose the light and use **Add Lighting Controller**. Enable viewport **Realtime** and rotate the light. Calibrate Face SDF separately for your rig.
4. In **Rendering > Performance Scalability Settings**, select Medium. Save the level, close the editor and reopen the level. Confirm the material assignments and Medium setting persisted. Return to High if desired. Test dynamic hair mask resolution in Play.
5. Cook and test your own target map before distributing a game. Check for missing materials, shader warnings and unsaved bindings in the packaged result.

## Build from source

Use the matching Unreal C++ toolchain and a C++ host. Copy the repository's `Plugins/VRLStylized` source folder without build outputs into the host's Plugins directory. Generate project files and build the host Editor target for Win64 Development. For a Blueprint-only host, build a fresh plugin package with the target engine's RunUAT BuildPlugin command in the repository README. Keep the generated Intermediate folder in precompiled installs.

## Troubleshooting and removal

- **Missing modules** — Check the engine build ID, both Win64 editor DLLs and the folder layout. Re-extract the complete archive or rebuild from clean source.
- **Missing panel** — Confirm that the project has enabled the plugin and both dependencies. Restart the editor and inspect the Output Log for VRLStylized module errors.
- **Missing slots** — Select the level actor and use **Parent model** until the expected parts appear. Check custom material graphs manually.
- **Rollback** — Restore the project backup and its matching plugin version together. To remove the plugin permanently, first restore original materials, remove plugin actors, components and dependent asset references, and save affected levels. Disable the plugin, close Unreal and move its folder outside the project. Reopen and inspect load warnings. Removing the plugin alone leaves broken references.
