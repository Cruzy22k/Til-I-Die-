# Milestone Planner

Living checklist for the milestones in `plan.md`. Update the status here when work lands; add a `plan.md` changelog line if the design changes.

Status: **Done**, **In progress**, **Next**, **Not started**.

## Overview

| # | Milestone | Status | Depends on | Done when |
| --- | --- | --- | --- | --- |
| 1 | Window and loop | Done | - | Opens, reads keys and closes cleanly |
| 2 | First triangle | Done | 1 | Vulkan draws with no validation errors |
| 3 | Camera and cubes | Done | 2 | You can move around in 3D |
| 4 | Map loader | Done | 3 | Two rooms appear, with collision, doors and radiation data |
| 5 | Models and textures | Done | 4 | A textured glTF crate shows up correctly |
| 6 | Light and shadow | Done | 5 | The torch casts shadows |
| 7 | Atmosphere and player feedback | In progress | 6 | The torch is controllable and radiation reads on screen |
| 8 | Survival vertical slice | In progress | 6 | Gear, supplies, interaction and a basic Stalker form a playable loop |
| 9 | Taiga environment and art workflow | In progress | 8 | A larger outdoor blockout is ready for authored assets |
| 10 | Ambient occlusion | Next | 9 | Contact shading improves depth without hiding detail |
| 11 | Screen-space reflections | Not started | 10 | Stable reflections with temporal history |
| 12 | Hybrid global illumination | Not started | 11 | Indirect light improves enclosed spaces |
| 13 | Outdoor sky and cloud shadows | Not started | 9, 12 | Moving clouds cast shadows onto the world |
| 14 | Optional path tracing | Not started | 12 | Hardware path-tracing preview runs on supported GPUs |

## Near-term focus

1. Playtest the new title, pause, death and retry flow, then complete M8 with radio and a basic Stalker encounter.
2. Continue M9 by replacing the pine/bush blockout with authored taiga terrain and original assets.
3. Build AO first, then SSR and GI on top of a resize-safe offscreen color/depth path with deliberate history invalidation.

## 1. Window and loop - Done

- [x] SDL3 window and main loop (`game/main.cpp`)
- [x] Job system starts and stops cleanly
- [x] Clean shutdown on quit
- [x] Builds and runs through the debug preset

## 2. First triangle - Done

- [x] vk-bootstrap instance and device (Vulkan 1.3, dynamic rendering, synchronization2)
- [x] Swapchain, image views, two frames in flight
- [x] Clear, dynamic rendering pass and present (`engine/render/renderer.cpp`)
- [x] Verify validation reports no errors at runtime
- [x] Graphics pipeline and GLSL shaders compiled by CMake
- [x] Handle window resize events cleanly

Done when: Vulkan draws geometry with no validation errors and the game opens and closes cleanly.

## 3. Camera and cubes - Done

- [x] Use a small dependency-free maths header
- [x] Fixed-timestep update loop
- [x] Third-person camera and movement input (WASD and mouse)
- [x] Depth buffer and per-frame camera uniform
- [x] Draw cube geometry for the player and rooms

Done when: you can move around the cubes in 3D.

## 4. Map loader - Done

- [x] Get approval and add nlohmann/json through vcpkg
- [x] JSON map format for rectangular rooms, partial shared walls, and offset door gaps
- [x] Optional validated per-room radiation field, defaulting to zero
- [x] `World::radiationAt(x, z)` is the room-field query used by gameplay
- [x] Box collision against walls and door gaps
- [x] Load and draw the two-room starter map

Done when: both rooms appear and are walkable with collision, doors, and validated environmental data.

## 5. Models and textures - Done

- [x] Get approval and add cgltf and stb_image through vcpkg
- [x] Load glTF triangle mesh positions, normals, UVs, indices, and base-color image
- [x] Upload indexed mesh and sampled texture through the Vulkan renderer
- [x] Place the original crate fixture in the starter room with a matching box collider
- [x] Visually verify the crate in-game, collision, and zero Vulkan validation errors

Done when: a textured glTF crate shows up correctly.

## 6. Light and shadow - Done

- [x] Explicit dynamic-rendering shadow and scene passes with synchronization2 barriers
- [x] Pass light position, direction and light view-projection as plain camera data
- [x] 2048² depth shadow target, PCF sampling, cube and glTF shadow casters
- [x] Player-attached spotlight and diffuse/ambient lighting
- [x] User verified lighting, shadows, resize, and zero Vulkan validation errors

Done when: the torch casts shadows.

## 7. Atmosphere and player feedback - In progress

- [x] Always-on player radiation/filter HUD
- [x] F9 non-pausing debug HUD with FPS, frame time, position, radiation/dose/gear/filter and validation errors
- [x] F toggles the player torch; game state passes its intensity as plain camera data
- [x] Reduce the prototype spotlight's peak and tighten its cone; improve HUD spacing
- [ ] Playtest and tune torch range, brightness and shadow readability
- [x] Room darkness drives shader-based distance fog and slight scene darkening
- [x] Dose drives graduated scene desaturation, vignette and grain from 30 to 100
- [x] High-dose warning/death grace screen (1.5-second warning)
- [ ] Playtest and tune safe-room versus irradiated-room readability

Done when: the torch is controllable, and radiation and room atmosphere communicate danger without obscuring play.

## 8. Survival vertical slice - In progress

- [x] Prototype gear cycling (X) between bare and mask
- [x] Fixed-step torch battery drain, automatic shutoff, R replacement, and charge/spare HUD
- [x] Map-authored battery, filter-station, and suit pickups; left-click interaction uses range and facing
- [x] Title, pause, settings, death and retry screens; retry resets player resources and pickups
- [ ] More battery pickups and feedback for items outside interaction range
- [ ] Radio event (Z)
- [ ] Basic Stalker: spawns in dark rooms, hunts by darkness and proximity

Done when: the player can manage exposure and light, use supplies, trigger radio, and survive a basic Stalker encounter.

## 9. Taiga environment and art workflow - In progress

- [x] Add an explicit exterior room type and a larger forest-edge blockout to the starter map
- [x] Add map-authored pine and bush placeholders with trunk/bush collision
- [x] Add a hidden, non-lethal cold response with faster fireplace recovery and no HUD meter
- [ ] Add terrain variation, a readable forest boundary, paths and distinct landmarks
- [ ] Support multi-mesh glTF scenes and node transforms before importing authored environment kits
- [ ] Add material support for normal, roughness and ambient-occlusion textures
- [ ] Author original low-poly proxy assets in Blender, then replace them with textured taiga assets
- [ ] Add snow accumulation to the backs/shoulders of authored high-resolution character models

Art workflow: block out at 1 Blender unit per game meter, keep static environment pieces modular, and export GLB. The current loader only draws the first primitive, ignores node transforms, and samples base-color textures; keep early exports to one mesh/primitive and embedded buffer-view images. Create original textures in Blender or an image editor, and use the current JSON `foliage` entries only for rough placement/prototyping. The current outdoor blockout is an 80-meter-long route, not the final story-world scale; grow it as connected, authored regions rather than an infinite sandbox.

Done when: a navigable taiga area has a clear route, shelter landmarks and authored modular environment assets.

## 10. Ambient occlusion - Next

- [ ] Add a resize-safe sampleable depth/normal input for the scene
- [ ] Implement a scalable screen-space ambient-occlusion pass with quality controls
- [ ] Keep the AO contribution subtle and clamp it to avoid black halos and unstable noise
- [ ] Validate camera motion, resize behavior and zero Vulkan validation errors

Done when: contact shading improves scene depth without replacing direct shadows or crushing the image.

## 11. Screen-space reflections

- [ ] Render the scene to a resize-safe offscreen color target and make depth sampleable
- [ ] Reconstruct view-space positions/normals and add bounded screen-space ray marching
- [ ] Add roughness/specular inputs so reflections are limited to suitable materials
- [ ] Add temporal accumulation with history invalidation on resize, camera cuts and missing hits
- [ ] Keep raster lighting as the fallback when rays leave the screen or miss geometry
- [ ] Verify moving-camera stability, resize behavior and zero Vulkan validation errors

Done when: reflective materials show stable screen-space reflections with a graceful fallback.

## Cold survival - prototype

- Cold cannot kill the player and has no HUD meter.
- Hidden exposure builds only in exterior rooms. The first-pass visual effect begins after 180 seconds outside and reaches full strength at 300 seconds.
- Movement slows gradually with the effect, capped at 20%.
- Any interior room recovers exposure; a map-authored fireplace recovers it four times faster.
- The shader applies a restrained cold grade. Snow accumulation on a character's back/shoulders is deferred until authored high-resolution character assets exist.
- These are first-pass tuning values, not a temperature simulation; revise only after the player tests a long outdoor route and shelter/fireplace recovery.

## Radiation model

- Per-room `radiation` is in `[0, 1]`; omitted values mean zero.
- Dose is a persistent player value in `[0, 100]`: `radiation² × 16.7 × protection × fixedStep`.
- Protection multipliers are remaining dose: bare `1.0`, mask `0.10`, suit `0.02`. The initial owned set is bare and mask; collecting the suit pickup adds it to X's cycle.
- The mask filter is `[0, 100]` and drains linearly with radiation. The explicit 60-second lifetime at radiation `1.0` means `drainRate = 100 / 60` filter points per second per radiation. At corridor radiation `0.3`, a full filter lasts 200 seconds.
- Safe-room recovery uses one-third of unprotected dose accrual at the test corridor level: about `0.501` dose/second.
- Dose/filter/status are visible in the player HUD and F10 settings menu; threshold/gear events log to console. M8 now shows a high-dose warning and retry/death screen; checkpoint persistence remains future work.
- Balancing note: with a 60-second full-rate filter, mask protection and the starter corridor values yield roughly 4× bare survival, not the earlier ~5× target. Tune from playtests rather than silently changing the specified 60-second lifetime.

## Rendering quality direction

- M6 is a raster baseline: player spotlight, 2048² shadow map, PCF and diffuse/ambient material lighting.
- M7's first fog and radiation response is applied in the material shaders using plain camera effect values. A separate full-screen compositor and render graph remain deferred until a specific effect needs them.
- M9 establishes a navigable outdoor taiga and an asset-authoring path before renderer feature work.
- M10 adds subtle screen-space ambient occlusion; M11 adds SSR with temporal stabilization and a graceful fallback when data leaves the screen.
- M12 targets hybrid global illumination. Hardware ray tracing is an optional quality tier with device-feature checks; keep a raster/screen-space fallback.
- M13 adds an outdoor sun/sky and cloud shadowing, then volumetric clouds. Cloud shadows should not be bolted onto the interior torch shadow map.
- M14 is an optional path-tracing preview for supported hardware, not a requirement for the baseline game. Prioritize robust raster/hybrid quality, scalable render resolution, temporal anti-aliasing and high-resolution assets first. 1440p is the near-term quality target; 4K and path tracing are hardware-dependent tiers.

## Cross-cutting tracks

From `plan.md`; pick these up only when the milestone it follows is done.

- Fix per-job allocation in the job system before it runs every frame (before any per-frame scheduling).
- Basic frame-time and Vulkan validation-error counters are available in the F10 settings menu; ask before adding Tracy or other tools.
- Replace per-object push constants and copied scene lists with buffered geometry before large scenes arrive.
- Generalized render graph deferred until a distinct full-screen pass is required; current M7 fog/exposure grading stays in material shaders.
- Task graph after milestone 4.
- Parallel command recording (one command pool per thread per frame) after milestone 5.
- GPU-driven culling and async compute after the offscreen/post-effect path is stable.

## Runtime settings menu - Done

- [x] F10 menu pauses player updates and was verified in-game
- [x] Bitmap-font atlas and batched UI geometry render through Vulkan
- [x] Live resolution preset, borderless fullscreen, FPS cap and mouse sensitivity
- [x] Load `settings.json` before window creation and save when leaving the menu or game
- [x] Show frame time and validation-error count
