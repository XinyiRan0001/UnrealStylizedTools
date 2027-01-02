# Changelog

## 0.9.0-beta

First packaged beta of VRL Stylized Tools for Unreal Engine 5.9.0 on Win64. This entry describes the beta feature set. The previous development descriptor used 0.1.0.

### Character workflows

- Added a Slate editor with searchable sections, favorites, validation, targeted repairs and automatic slot classification.
- Added batch Toon conversion, original assignment restoration, character presets and material presets.
- Added Before / After comparisons, pose freezing, light rotation and animation preview with modular mesh support and additive base poses.

### Rendering

- Added face calibration, editable anatomical SDF curves, morph-driven lip response and synchronized skin parameters.
- Added baked and animated fringe shadows, material-slot filtering, hair transparency, eye socket shadows and pupil projection.
- Added hair and cloth shading, MatCap, stylized specular, toon ramps, mask and normal controls, outlines, rim lighting, contact shadows, bloom and color grading.
- Added the lighting controller, capture-based cast shadows, additional lights and ambient controls.

### Performance and reliability

- Added Low, Medium, High and Cinematic world quality settings. High preserves existing defaults. Use Set VRL Quality in Blueprint to change tiers at runtime.
- Staggered idle fringe captures, extended reuse outside the main view and prioritized pending face and fringe pipeline work. Sample project PSO settings are opt-in for other hosts.
- Fixed intermittent live hair mask loss when a character already had a dynamic material instance.
- Added standalone installation tests, quality persistence checks and Shipping benchmarks for 1, 5, 10 and 20 animated characters.

### Upgrade notes

Back up custom plugin content and project assets before replacing a previous development build. Install the full package with Unreal closed. Review the installation guide and known issues before migrating saved levels.
