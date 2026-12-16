# VanaheimEngine architecture contract

This development policy preserves the design intent in README.md and Robert Nystrom's Game Programming Patterns.

## Dependency direction

Game and editor depend on engine interfaces; engine must not depend on Coldwatch or editor-specific logic. Platform and graphics APIs belong behind engine-owned boundaries. Existing DX11 implementation is retained until an incremental migration is validated.

## Patterns

- Command: input dispatch is independent of gameplay actions.
- Observer: notifications avoid unnecessary concrete dependencies; define subscription lifetimes.
- Double Buffer: use where producer/consumer state requires isolation.
- Game Loop and Update Method: retain explicit frame ownership and component lifecycle.
- Component: compose game behavior rather than extending engine core for one game.
- Service Locator: preserve existing services; document dependencies and handle missing services. Prefer explicit inputs for new pure algorithms.
- Dirty Flag: invalidate derived data on dependency changes; avoid redundant per-object work.

## Rendering boundaries (target, not current implementation)

Scene extracts render data; renderer owns frame passes and lighting; materials describe surface properties; backend owns GPU resources and API-specific operations. Keep shadow passes, HDR targets and post-processing out of gameplay components. Avoid introducing Coldwatch-specific shader policy into general engine interfaces.

## Review gates

Before promoting changes: review dependency direction, ownership and lifecycle, shader compatibility, C++ and HLSL CI, and runtime smoke tests. Record unverified behavior explicitly. Develop on coldwatch/development, promote to coldwatch/test for user testing, and require explicit user approval for each main merge. No automatic main promotion.

## Known audit work

Review effect variable ownership, repeated shader lookups, transform invalidation, material/scene coupling, and GPU resource lifetime. This document states design goals; it does not certify existing compliance.
