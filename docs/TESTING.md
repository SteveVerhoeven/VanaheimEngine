# VanaheimEngine Windows test instructions (v0.2.0 development)

The Windows CI artifact is built from the commit recorded in BUILD-COMMIT.txt. A development artifact is not a promoted release candidate.

1. Extract the entire archive to a writable folder; do not move Vanir.exe outside the Vanir directory.
2. On Windows 10/11 with DX11 support and Microsoft Visual C++ 2015–2022 **x86** runtime installed, double-click Launch-Vanir.cmd.
3. In the scene viewport, hold right mouse button and use WASD and mouse to navigate the industrial lighting benchmark.
4. Open Lighting and diagnostics. Change sun intensity, ambient color, exposure and fog; toggle directional shadows. Compare the concrete and textured steel; HDR exposure is applied during the full-screen composite. Compare the scene and confirm the shadow pass status.
5. Check hierarchy, inspector, content browser, camera preview, scene save/open and normal editor exit. Report any freezes, visual artifacts, crashes or unexpected changes with screenshots, GPU/driver and BUILD-COMMIT.txt.

CI sets VANAHEIM_SMOKE=1 to request DX11 WARP, small window, 12 frames, nonzero indexed/shadow submissions, shadow status and a non-black scene-target BMP readback and independent opaque HDR geometry coverage. This is a startup/render/exit check, not a hardware performance or image fidelity test. The diagnostics window reports frame interval, delayed GPU render duration when available, indexed draws and shadow draws.
Do not enable that environment variable for normal play.
