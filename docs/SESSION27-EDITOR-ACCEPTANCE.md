# Session 27 x64: guided Vanir acceptance

Use the original [private Session 27 x64 editor artifact](https://github.com/SteveVerhoeven/VanaheimEngine/actions/runs/51090922334/artifacts/17560073271). Extract the **outer** GitHub wrapper once; leave the inner `vanir-session27-onboarding-review-x64.zip` untouched. This companion accepts only that exact x64 inner ZIP; it does not accept the stripped x86 shell, Session 23 capture kit, or an archive you repacked. The helper is independent of the existing Session 20/23 helper.

On Windows, run from the isolated companion checkout. To verify only, without launching or writing a report:

~~~powershell
powershell.exe -NoProfile -File .\scripts\Test-VanirSession27Acceptance.ps1 -Package "C:\path\to\vanir-session27-onboarding-review-x64.zip"
~~~

To verify, launch the actual portable launcher in a fresh writable temporary folder and collect your observations locally:

~~~powershell
powershell.exe -NoProfile -File .\scripts\Test-VanirSession27Acceptance.ps1 -Package "C:\path\to\vanir-session27-onboarding-review-x64.zip" -Launch -Report ".\session27-observations.json"
~~~

Verify the open editor yourself. Use only disposable scenes, make no edits to an existing project, and close Vanir before deleting the printed temporary folder (the helper does not delete it). Onboarding checks are offline Inspector help, Empty, First-person, Third-person, Lighting Showcase save/reopen, and the offline Development changelog. Leave any unobserved check blank. Report `hardware` or `software` only if you separately confirmed the adapter class; otherwise leave it blank. A software pass and a human observations report do not prove physical GPU acceptance.

The JSON contains pinned build identity, earlier Windows software-WARP evidence, six categorical observations, and an optional categorical renderer report. It omits free text, credentials, names, local paths and machine/device identifiers. It never uploads anything, updates Control Center, or signs off. You may choose to share only the JSON as a handoff. If reviewing an already opened exact build, `-Report` can be used without `-Launch`.

`-Rehearsal -Report` runs a fixed synthetic example, cannot launch the editor, and writes a document clearly marked `synthetic-rehearsal`. Never use it as acceptance. CI exercises this path with the original exact private package; it does not provide human or hardware sign-off.
