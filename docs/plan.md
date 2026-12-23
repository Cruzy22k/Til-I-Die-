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
Maths	GLM
Models and textures	glTF from Blender, loaded with cgltf and stb_image
Debug UI	Dear ImGui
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
The JSON map format can stay. Each wall rectangle gets a height and becomes a 3D box, and border walls and door gaps are generated as they are now. At 100 pixels to 1 metre, a room is 19.2 by 10.8 m. Radiation and movement rules port to C++ almost line for line.
Milestones
#	Build	Done when
1	Window and loop	It opens, reads keys and closes cleanly
2	First triangle	Vulkan draws with no validation errors
3	Camera and cubes	You can move around in 3D
4	Map loader	Your two rooms appear, with collision and doors
5	Models and textures	A Blender crate shows up correctly
6	Light and shadow	The torch casts shadows
7	Fog and radiation effect	The irradiated room feels different
8	Gameplay	Mask, batteries and a basic Stalker work
Left out for now
Level editor, skeletal animation, ray tracing, open-world streaming and other platforms. Add each only when the game needs it.
Open decisions
• Camera: third person, first person or isometric?
• Vulkan or OpenGL? Vulkan gives more control and a higher ceiling. OpenGL is much quicker to learn.
Raising the bar: threads and GPU
The engine is now meant to make full use of the CPU and GPU, which goes beyond the minimal goal above. Vulkan is the choice.
System	What it does	When
Job system	A pool of worker threads with per-thread queues and work stealing	From the start, simple version first
Task graph	Jobs declare what they depend on, so the scheduler orders them	After milestone 4
Parallel command recording	One Vulkan command pool per thread per frame	After milestone 5
Frames in flight	CPU prepares the next frame while the GPU draws, using timeline semaphores	Milestone 2 onwards
Render graph	Passes declare what they read and write, and barriers are worked out for you	Before milestone 6
GPU-driven drawing	Compute shader culling and indirect draws	After milestone 7
Async compute	Effects such as fog run alongside graphics work	After milestone 7
Profiling	Tracy for CPU, RenderDoc and Radeon GPU Profiler for GPU	From the start
Current thoughts
Claude’s view as of 23 December 2026:
• The biggest risk is building engine systems before anything is on screen. Get a triangle, then your two rooms, before improving the scheduler.
• The “nothing more” goal at the top is now narrower than your ambition. The threads and GPU section is the direction, added one system at a time.
• Keep the job system simple until profiling shows it is the limit.
• Camera choice is still open. It affects the art and animation work most.
Changelog
Date	Change
23 Dec 2026	Draft 1 of the plan
23 Dec 2026	Added threads and GPU section, Vulkan chosen
23 Dec 2026	Starter VS Code workspace made (window and simple job system; Windows build not yet confirmed)
23 Dec 2026	Drafted AGENTS.md for the repo; added current thoughts and this changelog