# Clean game screenshots

1. Open a scene in Vanir and enter **Play**.
2. Press **Ctrl+Shift+F12** to open **Game screenshot**.
3. Choose native size or enter an output size up to 4096 × 4096 and select **Save BMP**. Custom dimensions resize the existing rendered frame with aspect-preserving black bars; they do not increase the render resolution.
4. Collect the new image from `Screenshots` in the Vanir working directory. The capture uses the completed game target, not editor panels, profiler or ImGui overlays. Existing images are not replaced. The readback runs only when requested, and can briefly pause rendering.

For automated verification, the isolated Windows workflow uses the actual packaged editor's Play path with DX11 WARP and verifies a 640 × 360 BMP and image contents. The portable tests verify BMP headers, row pitch, channel order, bounds and aspect handling. Hardware performance and manual interaction with the shortcut and dialog are separate checks.
