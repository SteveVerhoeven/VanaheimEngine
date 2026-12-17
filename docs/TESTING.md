# VanaheimEngine Windows test instructions (v0.3 / v0.4 DX11 candidate)

The Windows CI artifact is built from the commit recorded in BUILD-COMMIT.txt. A development artifact is not a promoted release candidate.

1. Extract the entire archive to a writable folder; do not move Vanir.exe outside the Vanir directory.
2. On Windows 10/11 with DX11 support and Microsoft Visual C++ 2015–2022 **x86** runtime installed, double-click Launch-Vanir.cmd.
3. In the scene viewport, hold right mouse button and use WASD and mouse to navigate the industrial lighting benchmark.
4. Open Lighting and diagnostics. Change sun intensity, ambient color, exposure and fog; toggle directional shadows. Compare the concrete and textured steel; HDR exposure is applied during the full-screen composite. Compare the scene and confirm the shadow pass status.
5. Check hierarchy, inspector, content browser, camera preview, scene save/open and normal editor exit. Report any freezes, visual artifacts, crashes or unexpected changes with screenshots, GPU/driver and BUILD-COMMIT.txt.

CI sets VANAHEIM_SMOKE=1 to request DX11 WARP, small window, 12 frames, nonzero indexed/shadow submissions, shadow status and a non-black scene-target BMP readback and independent opaque HDR geometry coverage. This is a startup/render/exit check, not a hardware performance or image fidelity test. The diagnostics window reports frame interval, delayed GPU render duration when available, indexed draws and shadow draws.
Do not enable that environment variable for normal play.

## Vanir v0.3

- New layouts focus the scene viewport. The camera tab falls back to the scene when no preview camera is selected. Window reopens closed panels. File shares New, Open and Save As commands with keyboard shortcuts.
- Smoke checks undo, redo, branching, selection reset and camera component removal on a temporary object. See smoke-history.txt. This exercises the underlying commands without simulating mouse input.
- Filter the hierarchy, select an object and drag a colored axis endpoint in the viewport. A click on empty hierarchy space deselects. Rotation and scale use Inspector fields.
- Undo transform and Redo store up to 64 poses for the current selection. One continuous mouse drag is one edit. Selecting another object clears history. Material edits, component changes and deletion are outside this stack.
- Select a camera for preview. Check that a 60-degree FOV remains 60 after save and reload. The editor keeps its own navigation camera when switching scenes. Check diagonal WASD movement and mouse rotation while holding RMB.
- Repeat create, open, delete and close with the debug allocator enabled to investigate leaks. The automated Release job does not measure leaks.

## Renderer v0.4

- Lighting > Sky reflections controls a procedural HDR cubemap with six GGX-filtered roughness levels. Changing the horizon, zenith or clouds rebuilds the probe. Performance reports availability. The probe represents the sky and ground gradient, excluding local geometry. External HDRI import is outside this version.
- Inspector > Surface > Opacity (dithered) uses ordered 4x4 coverage in the main, preview and directional shadow passes. It preserves HDR depth. Expect stippling on thin surfaces. This is unsuitable for clear refractive glass.
- Both settings persist in scene YAML. Older scenes default to 0.65 sky reflections and opaque surfaces. Setting bloom to zero skips the highlight sampling loop.
- The smoke scene requires a ready probe. Frame 3 disables reflections and frame 4 sets basic materials to 50% coverage. Both captures must differ from restored frame 5. CI also compares frame 5 with reloaded frame 12. A difference proves that a control affects the frame, without establishing artistic quality or physical accuracy.
