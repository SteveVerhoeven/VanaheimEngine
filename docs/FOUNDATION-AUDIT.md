# Foundation audit and release gates

Baseline: development 09617bcbef9687bdc6930148e7e4a5ded2b5169e, 54 commits ahead of main 5099cad0daaa14546030877945379ea86788da4a. CI run 54 succeeded on Windows 2022 Release x86, including FXC validation and binary upload. It did not launch the executable.

First foundation batch 20a3639b3ebd69bbd0905ad22e9ed67c50b217aa passed CI run 55 including packaged WARP editor smoke and artifact upload. The HDR/steel batch requires separate validation.

## Findings and current batch
- Window class name borrowed a temporary string; graphics initialization logged through an uninitialized service; shutdown destroyed graphics before scene resources. Correct lifecycle ordering and explicit initialization success.
- Cached mesh/material/texture IDs were used as vector positions even after erasure; corrected lookup positions and line type null guard. Material names remain sharing keys; distinct mutable instances require distinct names.
- Scene cleanup erased elements during range iteration. Use iterator-based erase; scene helper transforms default to unit scale.
- Shadow direction was hard coded separately from material lighting. Scene-owned, API-neutral LightingSettings is now the source for basic material and shadow projection; editor changes settings independently of surface properties.
- Camera view-projection and inverse view are reused from existing dirty-flag camera cache rather than recalculated per object.
- Smoke tests check staged Windows distribution, WARP rendering, shadow status, non-black game target, normal process exit and runtime error reporting. Successful smoke is not evidence of hardware or visual quality.
- The demo starts closer to its geometry. Second batch adds floating-point HDR targets, a separate filmic composite for each scene view, distinct textured steel material, and slower camera navigation. These additions require their own CI and visual validation.

## Eight patterns preserved
Command: editor movement and actions still dispatched through commands.
Observer: existing Subject/Observer notifications retained.
Double Buffer: swap-chain and frame presentation retained; no redesign of producer/consumer exchange.
Game Loop: explicit fixed/update/render loop preserved; smoke adds a bounded opt-in exit.
Update Method: scene/component lifecycle retained.
Component: model/render/transform/camera composition retained.
Service Locator: existing services remain, with corrected lifetime order.
Dirty Flag: camera cached matrices and transform invalidation remain.

## Remaining work before v0.2.0
Validate runtime and fix any failures. Separate render-pass orchestration from Scene, improve material asset/instance ownership and color-space handling, verify HDR target and composite, expand realistic demo assets, test editor/camera and resize paths, add GPU timing and per-pass counters, and check Windows hardware. No claim of complete backend abstraction or DX12 support.

Promotion requires exact-commit build, shader and runtime success, package availability and a review of remaining limitations. Main remains subject to Steve's explicit approval for that exact tested release.
