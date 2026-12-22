# Vanir Session 23: hands-on capture acceptance

Candidate source: [e6d2d36](https://github.com/SteveVerhoeven/VanaheimEngine/commit/e6d2d36a38c28ed6dec0c2dad0005323f5dfddea). The [candidate run](https://github.com/SteveVerhoeven/VanaheimEngine/actions/runs/51059562310) produced genuine screenshot, AVI and timing evidence, not the installable ZIPs. Do not feed an evidence ZIP to the launcher. Session 20 continues to use its original pinned binaries and [onboarding checks](ONBOARDING-ACCEPTANCE.md).

Download the [x64 artifact](https://github.com/SteveVerhoeven/VanaheimEngine/actions/runs/51061978052/artifacts/17547897970) (or the [x86 artifact](https://github.com/SteveVerhoeven/VanaheimEngine/actions/runs/51061978052/artifacts/17548588319)) while signed in. Extract the **outer** GitHub artifact wrapper once to get the untouched inner `vanir-session23-x64.zip` or `vanir-session23-x86.zip` plus its `.sha256` sidecar. Do not extract/repack the inner ZIP before passing it to the helper. The launcher checks its exact digest, embedded source commit and architecture and Vanir's PE machine. Run it from this kit branch and pass the actual ZIP path:

~~~
powershell.exe -NoProfile -File .\scripts\Test-VanirOnboardingAcceptance.ps1 -Package "C:\path\to\vanir-session23-x64.zip" -ExpectedSession 23 -ExpectedArchitecture x64
~~~

For x86, substitute the filename and architecture. Add `-VerifyOnly` to inspect provenance without opening an editor. The editor runs in a new disposable folder. Do not open or save an existing project. Perform the six existing onboarding checks in that folder, then these two checks before closing Vanir:

1. **Clean still.** In Play, open **Ctrl+Shift+F12**, set 640 × 360 and save the BMP. Verify a nonblank game frame, no tool UI/profiler/dialog, and a distinct filename on a second save. A custom size fits the existing frame, not a higher-resolution render.
2. **Moving clip.** Play the third-person starter, open **Ctrl+Shift+F11**, start recording, close the dialog and move the avatar with the follow camera. Reopen to stop, or leave Play to save. Play back the silent 320 × 180, 10 fps AVI and verify visible motion. Keep its matching CSV; note reused frames or visible hitches rather than concealing them.

To check the retained BMP, AVI and CSV together without uploading them, use Python 3 and FFmpeg on PATH:

~~~
python scripts/check_vanir_capture_acceptance.py --still "game.bmp" --clip "cinematic.avi" --trace "cinematic.csv"
~~~

The validator checks BMP structure/color, actual decoded clip motion and silence, and frame numbering, sample timing and repeated-frame flags. It cannot prove the game scene, overlay absence, trustworthy provenance of a hand-captured file or physical GPU responsiveness. Inspect those yourself and keep them pending otherwise. Enter pass/fail/pending for each check in the launcher prompt. Sign-off requires an explicit named operator and all eight observed passes; automation does not sign off.
