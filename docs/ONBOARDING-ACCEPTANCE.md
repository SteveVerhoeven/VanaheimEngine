# Vanir Session 20: Windows onboarding acceptance

Use the exact isolated candidate [5c443bf8](https://github.com/SteveVerhoeven/VanaheimEngine/commit/5c443bf8d6e3920f216a089d7cca1e568bf01c85) from [Windows build 51051209212](https://github.com/SteveVerhoeven/VanaheimEngine/actions/runs/51051209212). This is a hands-on test candidate, not an engine release.

1. Sign in to GitHub and download the original [Windows x64 ZIP](https://github.com/SteveVerhoeven/VanaheimEngine/actions/runs/51051209212/artifacts/17543832667), or use the [Windows x86 ZIP](https://github.com/SteveVerhoeven/VanaheimEngine/actions/runs/51051209212/artifacts/17544770405) if needed. Do not unzip or re-zip it first.
2. In Windows PowerShell, from this acceptance-kit checkout, point the helper at your downloaded file. Replace the filename if your browser renamed it.

~~~
powershell.exe -NoProfile -File .\scripts\Test-VanirOnboardingAcceptance.ps1 -Package "$HOME\Downloads\vanaheim-windows-x64-5c443bf8d6e3920f216a089d7cca1e568bf01c85.zip"
~~~

The helper checks the ZIP's published SHA-256, BUILD-COMMIT.txt, BUILD-ARCH.txt and Vanir.exe's PE machine architecture. It extracts to a new temporary folder and launches the same executable and working directory as Launch-Vanir.cmd. It never needs a source build or an existing project. Use Windows 10/11 with DirectX 11 support and the Microsoft Visual C++ 2015–2022 runtime matching the package. Append -VerifyOnly to check provenance without extracting or launching.

## What to check before closing Vanir

- **Inspector help:** Select an object with a supported component (for example the character in a starter), open **Component help (offline)**, and confirm the overview and example render.
- **Empty scene:** In the scene tabs, **New from template → Empty scene** opens a blank independent tab.
- **First-person course:** Open its own tab; start Play, move, then Stop.
- **Third-person movement:** Start Play and move. The visible avatar moves and its camera follows. Stop before proceeding.
- **Lighting showcase:** Confirm lights and a camera render. Save As within the printed disposable folder, then close and reopen that copy. Check that the other tabs are independent.
- **Offline changelog:** Open the editor changelog; test, review and planned entries are distinguished without network access. If you did not check offline or could not locate it, leave the result pending.

Open or save only disposable scenes within the printed folder; do not browse to an existing project, overwrite a reference scene, or save over any other fixture. The editor's Recovery folder is relative to the extracted copy. The original ZIP is read-only in this process.

After you close Vanir, the helper prompts for pass/fail/pending for each check; Enter leaves it pending. Add observations or screenshot filenames as needed. Only an operator may type **SIGN OFF** after all six passes and a normal editor exit. This is a named attestation, not a digital signature. The helper prints the local JSON report path; attach it to the acceptance record yourself if you want to share it. It does not upload files or modify GitHub. Keep reports/screenshots before cleaning up the disposable folder.

CI verifies the acceptance kit against pinned package artifacts but does not play through these manual checks or sign off the report. A passing package-integrity check is not hardware or manual acceptance.
