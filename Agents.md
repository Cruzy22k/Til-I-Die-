# AGENTS.md

## Project
TIL I DIE: a post-apocalyptic survival-horror exploration game on a custom C++20 engine (Windows, MSVC, Vulkan). The plan, changelog and current thinking are in `docs/PLAN.md`. Read it before starting work.

## What exists now
- `engine/core/`: a simple job system (shared queue, no work stealing yet)
- `game/`: SDL3 window and main loop
- No renderer, tests or shader build yet. Don't assume anything else exists.

## Commands
Run from a Visual Studio Developer PowerShell with `VCPKG_ROOT` set.

```powershell
cmake --preset debug
cmake --build --preset debug
.\build\tilidie.exe
```

## Code rules
- C++20. `game/` may use `engine/`; `engine/` never includes `game/`.
- Game code never calls Vulkan directly.
- Minimal comments, no docstrings.
- Avoid heap allocations in per-frame code. The current job system allocates, so fix that before it runs every frame.
- Shared data between threads needs a clear owner or a lock. Say which in your summary.

## Boundaries
- Ask before adding a dependency or changing the folder structure.
- Keep diffs small. Don't reformat or rewrite files you weren't asked to change.
- Don't commit `build/` or `vcpkg_installed/`. Binary assets go through Git LFS.
- Never delete or weaken a test to make it pass.

## Done means
1. The build succeeds with no new warnings.
2. The game opens and closes cleanly.
3. Once Vulkan is in: no validation errors.
4. `docs/PLAN.md` has a changelog line if the design changed.