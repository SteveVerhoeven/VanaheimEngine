# Game-view cinematic recorder

In Vanir **Play**, press **Ctrl+Shift+F11**, then choose **Start recording**. Close the dialog to play normally, reopen it to stop and save, or let the recorder stop after 10 seconds. Leaving Play also saves a running recording. The game target is captured without editor, modal, profiler, or gameplay UI overlays drawn by the editor.

Exports are silent 320 × 180 uncompressed AVI clips in the `Recordings` folder, at a 10 FPS playback cadence, up to 100 frames. The existing game frame is aspect-fitted, not rendered again. Capture is synchronous and may cause short stalls. Sampling uses elapsed monotonic time. When the renderer misses a 100 ms slot it repeats the previous frame rather than claiming a new sample. The CSV beside each clip records the playback time, measured source time, and whether a previous sample was reused. No existing files are replaced.

The automated packaged-editor probe enters its generic benchmark in Play, pans the active render camera on a test-only path, records for 1.5 real seconds using DX11 WARP, and checks container dimensions, timestamps, motion, and decoding. Physical GPU performance and manual interaction remain separate checks.
