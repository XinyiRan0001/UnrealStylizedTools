# Unreal Stylized Tools

UE 5.8 prototype. Open UnrealStylizedTools.uproject and allow the bundled editor plugins to load.
Use Tools > Execute Python Script to run Plugins/VRLStylized/Content/Python/build_toon.py once.
The script creates M_VRLToon and MI_VRLToon under /Game/VRL. It embeds Toon.ush in the graph.
Rename existing assets before regenerating. Shader file edits require regeneration.

1. Apply MI_VRLToon to a sphere. Adjust LightWS, Threshold, Softness and ShadowTint.
2. Set Albedo to your character texture. Duplicate the instance for a separate face slot.
3. Assign a UV0-compatible red-channel FaceMap and set FaceWeight to 1 on the face only.
   Use a colour texture with sRGB enabled for the default colour sampler. For linear data,
   disable sRGB and change the FaceMap node sampler to Linear Color in the master.
   HeadForward and HeadRight are orthogonal world axes, initially +X and +Y.
4. Select a Directional Light in the level and the instances in the Content Browser.
   Run sync_light.py after rotating the light. Save the instances to keep the change.

This unlit prototype does not track animation or lighting at runtime. Exposure and tone mapping
still affect the image. No model, SDF texture, dynamic fringe shadow or custom renderer is included.

Standalone shader check from project root with DirectX Shader Compiler:

    dxc -T ps_6_0 -E main Tests/Smoke.hlsl -Fo Tests/Smoke.dxil
