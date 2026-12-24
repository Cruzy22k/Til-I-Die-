TIL I DIE Engine: Draft Plan
Draft 1 · 23 December 2026
Goal
A small C++ engine that does what TIL I DIE needs and nothing more. First target: one lit room, a door, a torch with shadows and fog, walkable in 3D.
Proposed stack
Job	Choice
Language	C++20
Build	CMake
Window and input	SDL3
Graphics	Vulkan, with vk-bootstrap and Vulkan Memory Allocator
Maths	Small dependency-free prototype maths; revisit GLM when needed
Models and textures	glTF from Blender, loaded with cgltf and stb_image
Debug UI	Small bitmap-font UI for the prototype
Physics	Simple box collision first, Jolt later
Audio	miniaudio
Maps	JSON, using nlohmann/json
Structure
tilidie/
  CMakeLists.txt
  engine/
    core/      app loop, time, logging
    platform/  window, input
    render/    device, pipelines, meshes, lights, shadows
    assets/    model, texture and map loading
    physics/   collision
    audio/
  game/
    player, doors, radiation, torch, stalker
  assets/
    maps/ models/ textures/
  shaders/
  tests/
The rule that matters most: game/ can use engine/, but engine/ never knows about the game.
Each frame
1.  Read input.
2.  Update the game in fixed time steps: movement, collision, doors, radiation.
3.  Build a list of what to draw.
4.  Render shadows, then the scene, then fog and screen effects, then UI.
The game hands the renderer plain data (mesh, material, position, lights), so game code never touches Vulkan.
Carrying over the 2D design
The first JSON maps use axis-aligned rectangular rooms. Partial shared sides become walls, door widths and offsets leave openings, and exposed sides become border walls. Room radiation is a normalized `0.0–1.0` field; dose and filter are player-owned fixed-step state.
Milestones
#	Build	Done when
1	Window and loop	It opens, reads keys and closes cleanly
2	First triangle	Vulkan draws with no validation errors
3	Camera and cubes	You can move around in 3D
4	Map loader	Your rooms appear with collision, doors and validated radiation fields
5	Models and textures	A textured glTF crate shows up correctly
6	Light and shadow	A player-attached torch lights the scene and casts shadows
7	Atmosphere and player feedback	The torch is controllable and radiation reads on screen
8	Survival vertical slice	Gear, supplies, interaction and a basic Stalker form a playable loop
9	Taiga environment and art workflow	A navigable outdoor blockout is ready for authored assets
10	Ambient occlusion	Contact shading improves depth without hiding detail
11	Screen-space reflections	Stable reflections improve material depth
12	Hybrid global illumination	Indirect light reaches enclosed spaces
13	Outdoor sky and cloud shadows	Moving cloud shadows reach the world
14	Optional path tracing	A path-tracing preview runs on supported GPUs

Progress, task breakdown and current status: `docs/milestones.md`.

## Rendering quality target

The baseline remains Vulkan 1.3 rasterization and must run without ray-tracing hardware. M6 establishes direct lighting and shadow maps; M7 tunes the player light and adds shader-based distance fog and dose feedback; M8 builds the survival loop; M9 establishes the taiga environment and asset workflow; M10 adds subtle ambient occlusion; M11 adds temporally stabilized SSR on a resize-safe offscreen color/depth path; M12 explores hybrid GI with an optional hardware-ray-tracing tier and a non-RT fallback; M13 builds outdoor sun/sky and cloud shadowing; M14 is an optional path-tracing preview. The playable loop and authored environment take priority over advanced render features.

High visual quality also needs scalable render resolution, temporal anti-aliasing, high-resolution source textures, good materials and profiling. 1440p is a practical high-quality target; 4K and RT/path-tracing are hardware-dependent quality tiers, not universal requirements. Add advanced passes only when their inputs (depth, normals, motion/history, scene scale) and fallbacks are ready.

Left out for now
Level editor, skeletal animation, open-world streaming and other platforms. Add each only when the game needs it.
Open decisions
• Camera: third person (decided in the design doc).
• Graphics: Vulkan (chosen).
Other design questions are tracked in `docs/TIL I DIE Game Design Doc.md`.
Raising the bar: threads and GPU
The engine is now meant to make full use of the CPU and GPU, which goes beyond the minimal goal above. Vulkan is the choice.
System	What it does	When
Job system	A pool of worker threads with per-thread queues and work stealing	From the start, simple version first
Task graph	Jobs declare what they depend on, so the scheduler orders them	After milestone 4
Parallel command recording	One Vulkan command pool per thread per frame	After milestone 5
Frames in flight	CPU prepares the next frame while the GPU draws, using timeline semaphores	Milestone 2 onwards
Explicit render passes	Shadow and scene passes with synchronization2 barriers; generalize after post-processing dependencies exist	Milestone 6
GPU-driven drawing	Compute shader culling and indirect draws	After milestone 7
Async compute	Effects such as fog run alongside graphics work	After milestone 7
Profiling	Built-in frame-time and validation telemetry; ask before adding Tracy, RenderDoc or Radeon GPU Profiler	From the start
Current thoughts
Claude’s view as of 23 December 2026:
• The biggest risk is building engine systems before anything is on screen. Get a triangle, then your two rooms, before improving the scheduler.
• The “nothing more” goal at the top is now narrower than your ambition. The threads and GPU section is the direction, added one system at a time.
• Keep the job system simple until profiling shows it is the limit.
• Third-person camera is chosen; tune the follow distance and mouse sensitivity during playtesting.
• The world is a linear story told through connected, authored regions that feel open; do not build an infinite sandbox just to increase map size.
• Cold is non-lethal and has no HUD meter: outdoor exposure slowly adds visual effects and up to 20% movement slowdown; shelters recover it and fireplaces recover it faster.
• Map parsing and runtime world construction currently live in `game/`; revisit extraction into `engine/assets/` when AI or other engine systems need the same map data.
• The small per-frame scene list and per-object push constants are a prototype path. Replace them with buffered geometry before large scenes arrive.
• The M5 fixture is original text glTF/PPM data; validate Blender-exported GLBs when production assets arrive.
• Keep M6 pass ordering explicit and validate its synchronization2 barriers. Introduce a generalized render graph with M7's post-processing dependencies rather than abstracting a two-pass prototype early.
• The graphics end goal is high-quality scalable raster/hybrid rendering, with SSR, GI, outdoor cloud shadows and optional hardware ray tracing/path tracing developed in separate, fallback-capable milestones.
• Radiation balance note: the explicit 60 s mask filter at radiation 1.0 results in about 4× bare survival in the 0.3 test corridor, not the earlier ~5× estimate. Revisit after a playtest.
Changelog
Date	Change
23 Dec 2026	Draft 1 of the plan
23 Dec 2026	Added threads and GPU section, Vulkan chosen
23 Dec 2026	Starter VS Code workspace made (window and simple job system; Windows build not yet confirmed)
23 Dec 2026	Drafted AGENTS.md for the repo; added current thoughts and this changelog
23 Dec 2026	Starter renderer added (Vulkan 1.3 clear/present, two frames in flight); camera and graphics decisions aligned with the design doc; added architecture and milestone docs
23 Dec 2026	First triangle: real graphics pipeline in engine/render (render pass, GL triangle shaders, cmdDraw), two frames in flight; shaders copied next to the exe at build time
23 Dec 2026	Milestones 3 and 4 started: dynamic-rendering cube pipeline, third-person fixed-step movement, JSON two-room map and wall collision; nlohmann/json approved
23 Dec 2026	Added F10 settings menu with a bitmap-font Vulkan overlay, persisted live settings, frame-time/validation telemetry; moved shared math to engine/core and added partial-edge door offsets
23 Dec 2026	Started M5: approved cgltf/stb_image, added glTF mesh and base-color texture loading, and wired an original textured crate into the starter room
23 Dec 2026	Completed M5 with the original textured glTF crate, matching collision, and user-confirmed runtime rendering with zero validation errors
24 Dec 2026	Completed M4 radiation mapping and fixed-step dose/filter prototype; started M6 player spotlight lighting and sampled shadow mapping
24 Dec 2026	Completed M6 spotlight, 2048² PCF shadow map and dynamic-rendering passes; user confirmed runtime output and zero validation errors
24 Dec 2026	Started M7 UI foundation: always-on radiation/filter HUD and F9 non-pausing FPS/debug overlay
24 Dec 2026	Restructured M7/M8 around atmosphere feedback and a playable survival loop; added F torch toggle and rebalanced the prototype spotlight
24 Dec 2026	Added shader-side room fog/darkness and dose-driven desaturation, vignette and grain using plain camera effect data
24 Dec 2026	Started M8 with fixed-step torch battery use, automatic shutoff, spare replacement and HUD; moved SSR behind the survival slice and specified its offscreen/depth/history prerequisites
24 Dec 2026	Added map-authored battery, filter-station and suit interactions with facing/range checks and pickup-state tests
24 Dec 2026	Added title/pause/death/retry flow, a 75-degree horizontal camera FOV, and an exterior taiga blockout with pine/bush placeholders; reordered M9-M14 to put environment and AO ahead of SSR/GI
24 Dec 2026	Expanded the taiga blockout into an 80-meter route and added hidden non-lethal cold exposure, fireplace recovery, shader grading and movement slowdown; deferred character snow to authored high-resolution models