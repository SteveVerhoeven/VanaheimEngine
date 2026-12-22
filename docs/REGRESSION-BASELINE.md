# Windows regression baseline

Baseline commit: `36109d79e9f0cccf8b629b12cafc6a72e17e090c`. [Windows test run](https://github.com/SteveVerhoeven/VanaheimEngine/actions/runs/50777161779) · [Verification workflow at the baseline](https://github.com/SteveVerhoeven/VanaheimEngine/blob/36109d79e9f0cccf8b629b12cafc6a72e17e090c/.github/workflows/coldwatch-windows.yml) · [Runtime checks](TESTING.md).

| Capability | Evidence at this baseline | Not established by this evidence |
| --- | --- | --- |
| Windows packages | x64 and x86 Release built; native machine type checked. x64 Debug also compiled. | Startup on every supported desktop configuration. |
| DX11 packaged editor | Both packages passed automated startup, rendering and editor interaction checks under WARP. | Physical GPU timings, real pointer interactions, multi-monitor/DPI behavior. |
| Scene compatibility | Scripted scene roundtrip included in packaged checks. | Manual acceptance, and external or historical project coverage. |
| Standalone runtime | Separate no-editor packaged WARP test on x64. | An equivalent no-editor run on x86; audible playback; physical GPU performance. |
| Frame profiler | F8 overlay, completed-frame history and CSV instrumentation are documented in the frame profiler test procedure. | A hardware performance baseline or a memory metric supplied by the overlay. |

## Reproduce a hardware baseline

1. Extract the full package. Record `BUILD-COMMIT.txt`, `BUILD-ARCH.txt`, OS, CPU, GPU and driver, output/window resolution, render settings and whether the adapter is hardware or WARP. Use the same setup on comparison runs. Do not mix x64 and x86 results.
2. Run `Launch-Vanir.cmd` to open the existing industrial lighting benchmark. Use its default scene and camera without edits. Target a 1920 × 1080 viewport where possible; record the actual viewport size and any differences. Leave screenshot capture off during measurement.
3. Warm up for 60 seconds. Open the F8 profiler, clear history, collect a full 240-frame window, then use **Export CSV**. Archive the resulting CSV before the next export overwrites it. Record CPU frame time P95 and GPU render duration when available, with sample counts. An empty GPU cell is missing data, not zero.
4. Record process private bytes and GPU memory separately using named OS counters or tools, with units. Enter **N/A** if a counter isn't available. Keep CPU, GPU and memory values separate; don't infer one from another.
5. For scene acceptance, save and reopen a disposable copy using each Windows package; record the result and any visible differences separately from performance. Preserve the reference scene.

Record one row per run (commit, architecture, setup, samples, CPU P95, GPU measure, process private bytes, GPU memory, evidence path). No hardware readings are recorded here. WARP smoke timings verify instrumentation and behavior only; they are not a physical GPU baseline.

## Summarize an export

Run with Python 3.10+ and use the exact SHA from the package (not the reporting script's commit). Example below uses the checked-in synthetic fixture and a pinned source reference; it does not indicate that a package ran.

```powershell
python scripts/report_regression_baseline.py tests/fixtures/regression_baseline_profiler.csv --commit 36109d79e9f0cccf8b629b12cafc6a72e17e090c --arch x64 --scene "Industrial lighting benchmark fixture" --viewport 1920x1080 --provenance fixture
```

For a physical capture use `--provenance physical`, a descriptive `--adapter` GPU/driver label and the actual viewport. The source CSV must contain only one mode; capture editor and Play separately. Missing GPU cells remain null/absent from timing statistics. For memory use paired `--private-bytes` / `--private-counter` and `--gpu-bytes` / `--gpu-counter` only with observed values and named counter sources; otherwise omit them. Input and output files may be archived privately; report JSON omits its input path. Review scene, adapter, and counter labels before publishing because those fields are copied verbatim. Record independent physical x64/x86 results separately; the architecture argument is an operator label, not a Windows execution test.
