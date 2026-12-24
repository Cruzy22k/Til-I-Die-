# AGENTS.md

## Project
TIL I DIE: a post-apocalyptic survival-horror exploration game on a custom C++20 engine (Windows, MSVC, Vulkan). Start with `docs/plan.md` (direction, changelog), `docs/milestones.md` (current work) and `docs/architecture.md`, plus the design doc in `docs/`. Read them before starting work. remember to update architecture accordingly.

## What exists now
- `engine/core/`: a simple job system (shared queue, no work stealing yet, allocates per job)
- `engine/render/`: Vulkan 1.3 renderer setup (swapchain, two frames in flight, clears and presents; no geometry yet)
- `game/`: SDL3 window and main loop
- `shaders/`, `assets/`, `src/`, `tests/`: empty
- No tests, physics, input mapping or asset loading yet. Don't assume anything else exists.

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
- Don't commit `build/` or `vcpkg_installed/`, and never commit `opencode.json` or API keys. Binary assets go through Git LFS.
- Never delete or weaken a test to make it pass.

## Done means
1. The build succeeds with no new warnings.
2. The game opens and closes cleanly.
3. Once Vulkan is in: no validation errors.
4. `docs/plan.md` has a changelog line if the design changed.

## Renderer & Vulkan Rules (STRICT)

### 1. Stop Header & Web Exploration
- **Never** list, grep, or read headers inside `build/`, `vcpkg_installed/`, or external SDK directories unless a specific compile error points to an exact line there.
- **Never** download external sample code or precompiled `.spv` binaries from the internet. Write GLSL shaders directly in `shaders/` and compile them via CMake (`glslc` or `glslangValidator`).
- Read the existing files in `engine/render/` and `CMakeLists.txt` **first** before proposing any changes.

### 2. Library Boundaries (Do Not Confuse Responsibilities)
- **SDL3 (`SDL3/SDL_vulkan.h`)**: Window creation and `SDL_Vulkan_CreateSurface` only. Keep window ownership out of `engine/render/`.
- **`vk-bootstrap` (`VkBootstrap.h`)**: Used **only** for `Instance`, `PhysicalDevice`, `Device`, and `Swapchain` initialization. It is NOT a memory allocator (that is VMA) and does NOT wrap drawing or pipeline commands.
- **Vulkan C API (`vulkan/vulkan.h`)**: Use standard free C functions (`vkCreateGraphicsPipelines`, `vkCmdBindPipeline`, `vkCmdDraw`, etc.)—do not use `vk-bootstrap` dispatch tables for rendering commands.

### 3. Locked Architecture: Vulkan 1.3+ Only
- **Dynamic Rendering Only**: Always use `vkCmdBeginRendering` / `vkCmdEndRendering` and `VkPipelineRenderingCreateInfo` (with `pNext` on `VkGraphicsPipelineCreateInfo`, `renderPass = VK_NULL_HANDLE`).
- **Forbidden Legacy APIs**: **Never** introduce `VkRenderPass`, `VkFramebuffer`, `vkCreateRenderPass`, `vkCreateFramebuffer`, or `vkCmdBeginRenderPass`.
- **Synchronization2 Only**: Use `VkImageMemoryBarrier2` + `vkCmdPipelineBarrier2` for layout transitions, and `vkQueueSubmit2` for command submission.
- **Dynamic Pipeline State**: Always enable `VK_DYNAMIC_STATE_VIEWPORT` and `VK_DYNAMIC_STATE_SCISSOR` so swapchain resizes do not require rebuilding pipelines.

### 4. Execution & Verification Workflow
- Keep prototypes dependency-free: use hardcoded vertex arrays (`gl_VertexIndex`) in shaders for early milestones instead of adding math libraries like GLM unless already present in `CMakeLists.txt`.
- Make the smallest possible edit to satisfy the current milestone, build with MSVC/CMake, and verify zero Vulkan validation layer errors before moving on.
