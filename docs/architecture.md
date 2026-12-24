# Architecture

As built on 24 Dec 2026. Direction is in `plan.md`, progress in `milestones.md`.

## Layout

- `engine/core/`: job system
- `engine/core/math.h`: dependency-free vectors and matrices shared by engine/game code
- `engine/assets/`: glTF mesh and base-color image loading
- `engine/render/`: Vulkan 1.3 renderer; the only code that calls Vulkan
- `game/`: SDL3 entry point, fixed update loop, player camera, title/pause/death/settings UI and map/world runtime logic; `torch_battery.*` owns torch charge
- `game/cold_exposure.*`: hidden, non-lethal outdoor exposure state; it affects movement and sends a generic cold-effect scalar to the renderer
- `World` owns map-authored interactable locations and pickup visibility; game systems apply battery, filter and gear effects after a left-click interaction.
- `World` builds the current exterior taiga blockout from JSON-authored pine/bush placements; these are colored box placeholders, not production foliage meshes.
- `game/radiation.*`: fixed-step dose, owned protective gear and mask-filter logic; no renderer dependencies
- `shaders/`: GLSL cube and UI shaders compiled to SPIR-V by CMake and `glslc`
- `assets/maps/`: JSON room maps; nlohmann/json parses map data
- `tests/`: map loading and collision tests

## Rules

- `game/` may include `engine/`; `engine/` never includes `game/`.
- Game code hands the renderer plain data (mesh, material, position, lights). It never includes Vulkan headers.
- `World` and `Player` are owned and updated by the main thread. They share no mutable state with worker threads.
- Minimal comments, no docstrings.

## Threads and ownership

- `JobSystem`: the job queue and `pending` count are owned by `JobSystem` and guarded by one `mutex`; workers pop jobs under the lock and run them outside it. `submit()` and `wait()` may be called from any thread. The destructor waits, then stops the workers through their stop tokens. Workers currently allocate per job, so don't submit per-frame work until that is fixed.
- `Renderer`: main thread only. All Vulkan state lives behind `Impl` in `renderer.cpp`.
- `engine/assets::loadModel`: called on the main thread before rendering; produces CPU-owned vertices, indices and RGBA pixels. It does not call Vulkan.
- The settings menu and `GameSettings` are game-layer data. They do not call Vulkan; `Renderer` receives spans of generic rectangles/text and draws them after the world in the same dynamic-rendering pass.
- The always-on exposure/filter HUD and optional F9 debug HUD are game-layer UI data. F9 is non-pausing; F10 remains the paused settings menu. Debug telemetry currently reports CPU frame-time/FPS, player coordinates, radiation/dose/gear/filter and Vulkan validation errors.
- The player owns torch state and toggles it with F. The renderer receives only a light intensity in `RenderCamera`; torch input/resource rules remain in `game/`.
- The main-thread game state owns title, play, pause, death-grace and death-menu transitions. Retry resets the player, radiation/gear, torch battery and map pickup state. A 1.5-second radiation death warning precedes the retry screen.
- Camera projection targets a 75-degree horizontal FOV and derives vertical FOV from the current aspect ratio.
- `TorchBattery` is main-thread-owned game state. It drains during fixed updates while the torch is on, switches the torch off at empty, and consumes a spare when the player presses R.
- The game maps current room conditions, dose and cold exposure to plain `RenderCamera` effect scalars (normalized exposure, room darkness, elapsed time and cold intensity). The renderer consumes those values without depending on `World`, `RadiationDose` or `ColdExposure`.
- Each frame owns a mapped, host-coherent UI vertex buffer. Menu geometry is batched, and the 8x8 bitmap font atlas is uploaded once during renderer initialization.
- Vulkan validation errors are counted atomically by the debug callback; the game reads the count for the menu telemetry.
- `RadiationDose` and `TorchBattery` are owned by the main thread. The world owns per-room radiation values and interactables; dose queries the room field each fixed step. Renderer receives no radiation types.

## Renderer state

- Vulkan 1.3 with dynamic rendering and synchronization2; validation layers requested when available.
- `FRAMES = 2` frames in flight. Each has a command pool, command buffer, submit fence, acquire semaphore and host-coherent camera uniform buffer. Each swapchain image has a present semaphore and depth target.
- The pipeline uses a descriptor set for the view-projection matrix and push constants for each box transform and color.
- Textured models use indexed vertex buffers and a per-model combined-image-sampler descriptor; their base-color images are uploaded once and sampled by a separate dynamic-rendering pipeline.
- The frame records an explicit depth-only spotlight shadow pass, transitions its 2048² depth image for fragment sampling, then records the lit scene and UI. Cube and model casters have matching shadow pipelines; a 3x3 PCF filter softens shadow edges.
- The current renderer uses a fixed 2048 shadow map and a compact diffuse/ambient spotlight model. A generalized render graph, temporal effects, SSR and hardware ray tracing are later milestones, not hidden capabilities of this path.
- `RenderCamera.lightPosition.w` is the plain spotlight intensity (0 off, 1 on); both cube and model shaders apply it to direct light while retaining their ambient term.
- `RenderCamera` also carries camera position and viewport dimensions for shader-side distance fog and dose grading. This first M7 effect path stays in the material shaders; a full-screen compositor/render graph is deferred until needed.
- The M5 prototype currently loads the first triangle primitive and base-color texture from a glTF model. The checked-in crate is an original `.gltf` fixture with a text PPM texture. cgltf parses both glTF and GLB containers; the current loader ignores node transforms and supports external images or buffer-view embedded images, not data-URI images.
- Per draw: wait fence, acquire image, update that frame's camera buffer, transition color/depth images with synchronization2 barriers, draw with dynamic rendering, transition to present, submit with `vkQueueSubmit2`, present. Swapchain resources are rebuilt on out-of-date or suboptimal acquire/present.
- The swapchain format is the dynamic-rendering pipeline format; viewport and scissor remain dynamic for resize.

## Frame flow

The main thread polls SDL input, updates the player at 60 Hz while gameplay is active, builds a retained-capacity draw list and submits it to the renderer. Camera movement is third person: WASD moves and relative mouse motion looks around. F toggles the player-attached torch; its on/off state is owned by `Player` and passed to the renderer as light intensity.

The title menu starts a run; Esc opens the pause menu; F10 opens live settings without resuming gameplay. The radiation death warning transitions to a retry/main-menu screen. Resolution presets, borderless fullscreen, optional FPS cap and mouse sensitivity apply live; settings are loaded from and saved to `settings.json` beside the executable.

The compact player HUD shows radiation dose and remaining mask filter. F9 toggles a non-pausing top-left developer panel; it is separate from the F10 settings screen and reports CPU frame timing, player coordinates, radiation state and validation errors.

The starter room includes a textured crate loaded through `engine/assets/`. Its axis-aligned collider uses the same center and dimensions as its rendered cube mesh.

The map contains axis-aligned rectangular rooms with an optional radiation value in `[0, 1]` (default zero) and an optional `exterior` flag. Interior room exposed intervals become border walls; exterior room boundaries stay open, and movement remains inside the union of authored room bounds. Partial shared room sides become internal walls. A door has a width and an optional offset from the start of the shared interval (omitted means centered). One door per room connection is currently supported. Wall boxes are also the collision data, so rendered boundaries and player collision stay aligned.

The M4 prototype keeps JSON parsing and runtime world construction in `game/`; extraction into `engine/assets/` is deferred until AI or other engine systems need the same data. The optional `foliage` array accepts `pine` and `bush` placements inside exterior rooms and produces box-geometry blockout props. The optional `warmth_sources` array accepts fireplace positions/radii inside shelters; fireplaces are rendered as simple placeholders and provide faster cold recovery.

The starter radiation values are zero for `safe_room`, `0.3` for `corridor` and `0.1` for the taiga edge. Dose accumulates in `game/` with bare/mask/suit multipliers `1.0/0.10/0.02`; the suit joins the owned gear cycle after its pickup. Filter drain is linear in radiation and tuned to the explicit 60-second full-rate lifetime. Recovery is about `0.501` dose/second in safe rooms. The renderer remains unaware of radiation semantics. Cold exposure is hidden, non-lethal state: after 180 seconds outdoors its visual effect and movement penalty ramp to their caps at 300 seconds. Indoor shelter reduces exposure at the baseline recovery rate; map-authored fireplaces reduce it four times faster.
