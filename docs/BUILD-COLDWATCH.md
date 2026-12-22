# Build a standalone Coldwatch package

On a Windows x64 development machine with PowerShell 7, Git, CMake, Python 3.9 or later, and Visual Studio 2022's Desktop development with C++ workload and Windows SDK:

```powershell
.\scripts\Build-Coldwatch.cmd
```

The command uses the existing pinned DX11/physics setup, generates the Visual Studio solution, builds only the standalone Release x64 target, and calls the existing runtime packer. First builds may need network access for the pinned dependencies. The resulting `dist/Coldwatch-OneClick` directory contains the game, launcher, packed assets, license notices, and build metadata. Run its `Launch-Coldwatch.cmd`. A prebuilt package requires the x64 Visual C++ 2015–2022 runtime, not the build toolchain.

Use `-OutputDirectory "dist/Another Build"` for another build. Relative paths resolve from the checkout root. An existing output is never overwritten, and a failed build or packing attempt does not publish an output directory. Generated solution files, dependencies and binaries remain available for reuse. The separate x86 Vanir editor fallback is unchanged; this command creates only the standalone x64 game.

If asset preflight fails, the packer lists each affected checkout-relative file and one repair step. Fix the listed files and rerun the same build command. Asset preflight failures do not replace any previous pack or manifest, and their diagnostics omit local absolute paths and model contents.
