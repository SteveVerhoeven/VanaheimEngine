# Bound Vanir profiler export (Session 26 review)

Start Vanir from a fresh disposable working directory with `VANAHEIM_BOUND_PROFILER_EXPORT=1`; use **Performance → Export CSV**. Without explicit opt-in, the usual `frame-profile.csv` export is unchanged. F8 still only toggles the overlay.

Each bound export writes a new exclusive `profiler-export-<id>` directory containing `frames.csv` and a manifest sealed last. The manifest ties the fresh CSV's SHA-256, frame interval, count and mode to one process launch ID, PID, export ID and actually observed DXGI adapter class. It includes no device model, serial, LUID, local paths or driver version. Treat raw profiler data and local metadata as private. Missing or contradictory adapter observations are never presented as hardware. Failed exports never produce a sealed manifest.

A CI-generated compiled header can record the exact checked-out commit and architecture. Unstamped or architecture-mismatched binaries report unverified source. This stamp is not external attestation; a user must independently verify a released inner ZIP's pinned hash and build evidence before launching it. Checking the supplied manifest and files does not authenticate their author or prove what happened before they were sealed.

Validation takes explicitly identified directories and independently observed expected process identity, architecture and verified checkout SHA. Reused, incomplete, mismatched and modified records are rejected. CI uses an opt-in fixture invoking the same Export CSV handler twice on real forced WARP, not a simulated click, physical device, performance measurement or manual acceptance.
