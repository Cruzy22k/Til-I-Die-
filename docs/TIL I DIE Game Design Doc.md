# TIL I DIE: Game Design Doc

Draft 1 · 23 December 2026 · Built from the existing README; open items are waiting on answers.

## The hook

A survival-horror exploration game about what’s left after the lights go out. Post-apocalyptic, set as if the Cold War had gone nuclear. You wake up years after the event, alone, with no memory of how you got here. Then one night a radio crackles to life with a transmission from someone, or something. You don’t know who’s sending it or why, but it’s the only thread leading anywhere.

## Look and feel

Desaturated, cold grey-blue palettes in the style of The Last of Us, overcast light, and quiet that feels earned rather than empty. Most of the map is relatively safe to walk, but abandoned. Irradiated zones are harder to survive, and darker.

The camera is third-person with a 75-degree horizontal FOV. Menus use an original dark industrial layout with restrained cyan and hazard-red accents, not copied game art. The near-term environment target is a navigable taiga blockout; realistic foliage, ambient occlusion, global illumination, reflections and cloud shadows are later renderer/art milestones.

## How it plays

Real-time exploration through a maze of fairly large rooms and corridors, piecing together the source of the signal. Investigation, reading the environment, managing resources, and deciding when to push forward or turn back.

- **Darkness:** rooms away from you go black, and stalkers can spawn in dark rooms. Irradiation widens the dark until your room may be the only lit one.
- **Radiation:** needs a mask or suit. Exposure builds, affects the screen, then kills; a short warning appears before the retry screen.
- **Cold:** long outdoor exposure causes a non-lethal cold effect and movement slowdown; shelters and fireplaces clear it at different rates.
- **Limited resources:** torch batteries, mask and radiation exposure all compete for attention.

## Radiation simulation spec

The room map owns radiation density; the player owns dose, gear and mask-filter state; the renderer will receive only generic exposure/darkness values when M7 adds post-processing.

- Rooms may define `"radiation": 0.0` through `1.0`; omitted means `0.0`. The test map uses safe room `0.0` and corridor `0.3`.
- Fixed-step dose rate is `radiation² × 16.7 × protection`; protection is the fraction of dose remaining: bare `1.0`, mask `0.10`, suit `0.02`.
- Dose clamps to `0–100`; screen effects begin around 30 and intensify around 70. At 100, later gameplay adds a short death warning/grace before death.
- Current owned gear starts as `{bare, mask}` and X cycles only owned items; collecting the suit adds it to the cycle.
- The filter meter is `0–100`, drains as `radiation × drainRate × dt`, and does not recharge in safe rooms. It can be refilled at a map-authored filter station.
- Concrete lifetime: full filter lasts 60 seconds at radiation `1.0`, so `drainRate = 100/60`. At corridor radiation `0.3`, it lasts 200 seconds. Bare corridor dose reaches about 30 in 20 seconds and 100 in about 67 seconds.
- Safe rooms recover dose at one-third of the unprotected corridor accrual rate (about `0.501` dose/second); dose persists while moving between rooms.
- M4 implements the map field and query; the fixed-step dose/filter loop is in `game/`. The player HUD shows dose/filter, while F9 shows debug details. M7 owns screen effects; M8 adds pickups, filter stations, suit inventory, death/retry and menus. Checkpoint persistence remains future work.

### Balance note

The earlier target that the mask buys “roughly 5×” bare survival is not exactly compatible with a 60-second filter at radiation `1.0`. With the stated dose/protection rates and corridor value, the current calculation is about 4×. The concrete filter lifetime is implemented; tune the lifetime or target ratio after playtesting rather than changing both expectations implicitly.

## Threats

- **The Stalker:** lives deep in the radiation and hunts by darkness and proximity.
- **Wildlife:** rodents, deer and wild pigs, mutated with extra eyes or limbs.
- **Ways to die:** stalked too long, holes or spikes, radiation, enraged animals.

## Controls

WASD to move, mouse movement to look, left mouse to interact, X to cycle owned protective gear (starts with bare/mask; suit joins after pickup), Z for radio, F for torch, R to replace a spare torch battery, Esc to pause, F10 for settings, F9 for debug HUD. Menus use up/down and Enter.

## World scale and cold

The story is a linear, authored survival-horror game with connected outdoor regions that can feel open without becoming an infinite sandbox. The current taiga blockout is an 80-meter-long route; grow it with paths, landmarks and shelter rather than empty acreage.

Cold cannot kill and has no visible meter. Hidden outdoor exposure begins affecting the screen after a long stretch outside and gradually slows movement, capped at 20%. Entering any house or shelter clears exposure slowly; standing near a fireplace clears it four times faster. The first-pass implementation starts the effect after 180 seconds outside and reaches full effect at 300 seconds. Snow accumulation on the back/shoulders belongs on the future high-resolution character assets, not the current placeholder character.

## Still to decide

| Area | Open |
| --- | --- |
| Story | Who is transmitting, who you are, how it ends |
| World | Specific location, key locations, and the final length of each connected region |
| Style | Camera, level of realism, audio and music |
| Play | Combat, inventory, saving, length |

## Game plan

| Stage | Focus | Done when |
| --- | --- | --- |
| 1 | Answer the design questions | Story, world and style are written here |
| 2 | Engine basics | Your two rooms are walkable in 3D |
| 3 | Vertical slice | One area with torch, radiation, radio and Stalker |
| 4 | Playtest | Other people find it tense and understandable |
| 5 | Expand | More areas and story, one at a time |

## Decisions so far

- **Camera:** third person, like The Last of Us.
- **Combat:** a real part of the game.
- **Setting:** somewhere in Russia.

* **The radio:** something not human that you think is human. It says it needs help, and it is a trap.
* **Your past:** kept a mystery for now.
* **Ending:** one fixed ending.

- **The thing:** a mimic that copies human voices.
- **The Stalker:** unrelated to the mimic, just a predator.
- **Journey:** frozen wilderness, an abandoned Soviet city, and underground bunkers and labs.

* **Survivors:** both hostile and friendly.
* **Supplies:** balanced, like The Last of Us.
* **Length:** 1 to 3 hours.

- **Saving:** automatic checkpoints, like The Last of Us.
- **Stalker reveal:** seen clearly once it attacks.
- **Sound:** mostly silence and ambience.
