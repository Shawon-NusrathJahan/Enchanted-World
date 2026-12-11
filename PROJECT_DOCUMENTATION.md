# Enchanted World: Complete Project Documentation

**Course:** CSE-4742 Computer Graphics Lab, IIUC
**Language and libraries:** C++17, OpenGL 2.1 (fixed function, immediate mode), GLFW 3, GLEW. No other libraries: no GLU, no GLM, no image loader, no font loader.
**Executable:** `EnchantedWorld` (`EnchantedWorld.exe` on Windows)
**Size:** about 23,000 lines: 55 source files in `src/` (about 22,000 lines), 6 headless test programs (about 1,100 lines), 1 Python tool

This document describes the finished project as it is in the repository. It is meant as a complete reference: to come back to the project later, to hand it to a team member, to write the report, or to give an AI assistant the context for further work.

---

## Contents

1. [What the project is](#1-what-the-project-is)
2. [Building and running](#2-building-and-running)
3. [Repository layout (every file)](#3-repository-layout-every-file)
4. [Architecture](#4-architecture)
5. [Coordinate systems and the world layout](#5-coordinate-systems-and-the-world-layout)
6. [Time of day](#6-time-of-day)
7. [The session: score, starting bank, settings, prizes](#7-the-session-score-starting-bank-settings-prizes)
8. [Title screen and opening film](#8-title-screen-and-opening-film)
9. [The village hub](#9-the-village-hub)
10. [The Garden](#10-the-garden)
11. [The Playground](#11-the-playground)
12. [The Train Station](#12-the-train-station)
13. [The Hospital](#13-the-hospital)
14. [The Village Fair (3D)](#14-the-village-fair-3d)
15. [The Mosque](#15-the-mosque)
16. [The 3D Lab](#16-the-3d-lab)
17. [User interface, buttons and pop-ups](#17-user-interface-buttons-and-pop-ups)
18. [Complete controls reference](#18-complete-controls-reference)
19. [Scoring reference](#19-scoring-reference)
20. [Configuration: where to change what](#20-configuration-where-to-change-what)
21. [Rendering foundation](#21-rendering-foundation)
22. [Computer-graphics algorithms catalogue](#22-computer-graphics-algorithms-catalogue)
23. [Simulation and game-logic algorithms](#23-simulation-and-game-logic-algorithms)
24. [Tests](#24-tests)
25. [Screenshot / test mode (command line)](#25-screenshot--test-mode-command-line)
26. [How to extend the project](#26-how-to-extend-the-project)
27. [Known limitations and housekeeping notes](#27-known-limitations-and-housekeeping-notes)
28. [Glossary](#28-glossary)

---

## 1. What the project is

Enchanted World is an interactive 2D + 3D animation and mini-game set in a Bangladeshi village.

1. It opens on an animated **title screen** ("Enchanted World"). One click starts a cinematic **opening film**: the camera flies past several mountain peaks, the two great mountain ranges part to the left and right, and a lively **village on a plateau** appears, seen from above at an angle.
2. The film **stops at the village**. The village itself is the navigation hub (there is no separate map screen): you hover a place to see its name and click it to go there.
3. Visitable places:

| Place | Type | What you do |
|---|---|---|
| The Garden | 2D simulation | A gardener waters flowers; you carry him, scare butterflies, ripple the water, spin the windmill. |
| Playground | 2D physics simulation | Push swings, rock the see-saw, wax the slide, throw the ball, place the safety mat. |
| Railway Station | 2D dispatching simulation | Dispatch trains, hold them, drag trains and passengers, set signals, points, bridge and crossing. |
| Hospital | 2D triage simulation | Outside: send sick pedestrians in. Inside: drag patients to Emergency or Consultation. |
| Village Fair | **3D** first-person world | Walk around, buy tickets, ride the Ferris wheel, carousel, helter-skelter and chair swing, see the circus and hall of mirrors, play games, win prizes, eat. |
| Mosque | 2D animated scene | A men's hall and a women's hall side by side. People pray in congregation at fixed times, pray sunnah and nafl, and read the Quran. |

4. The other buildings (marketplace, police station, detective agency, fire station, school, library, post office, clock tower) are drawn in full detail but show an "under construction" note when clicked.
5. **One score is shared by every place.** Good decisions earn points and mistakes cost points. Fair tickets are bought with points. Every new game starts with **100 points** and **50 fair tickets**.
6. Everything follows the **computer's real clock**: six times of day (early morning, midday, noon, evening, night, deep night), crowds that grow and shrink by the hour, lit windows at night, fireworks in the evening, and a congregation at the mosque at each prayer time. While a congregation is going on, the whole village is at the mosque and every other place is locked.
7. The player's character (used in the fair and the mosque) is a **woman by default**, wearing a long pink gown and a matching hijab. A **Settings** button switches between woman and man at any time.
8. The project is built to show computer-graphics algorithms. It implements every matrix, projection, curve, fractal, clipping routine, rasteriser, lighting step, texture, shadow, reflection and font glyph itself. Section 22 maps each algorithm to its code.

---

## 2. Building and running

### 2.1 Requirements (Windows, MSYS2 UCRT64)

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,glfw,glew}
```

On Linux the same packages are needed: a C++17 compiler, CMake ≥ 3.20, GLFW 3, GLEW and OpenGL development headers.

### 2.2 Build and run

From the project folder:

```bash
cmake -S . -B build
cmake --build build
./build/EnchantedWorld.exe          # Linux: ./build/EnchantedWorld
```

| Situation | What to run |
|---|---|
| Changed code in existing files | `cmake --build build` only |
| Added or removed a source file (edited `CMakeLists.txt`) | `cmake -S . -B build`, then `cmake --build build` |
| "The cache belongs to another folder" or a broken build | delete the `build` folder, then both commands |

Always build into `build/`. Running `cmake .` inside the project folder creates `CMakeCache.txt`, `CMakeFiles/`, `build.ninja` and `cmake_install.cmake` next to the sources (see section 27).

**"cc1plus.exe: out of memory":** this is not a code error. Ninja compiles several files at the same time, and the PC ran out of RAM (it happens after `cmake -S . -B build`, when all 25 files are rebuilt). Close other programs and build with fewer jobs: `cmake --build build -j 2` (or `-j 1`).

### 2.3 Tests

```bash
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build
cd build
./garden_sim_test ; ./playground_sim_test ; ./station_sim_test ; ./hospital_sim_test ; ./math3d_test ; ./fair_test
```

Every test prints `ok:` / `FAIL:` lines and ends with `ALL TESTS PASSED (0 failures)`. No window is opened. See section 24.

### 2.4 Showing a particular time of day (demonstrations)

Real-clock synchronisation is the default. Three ways to show another time:

| Method | How | Rebuild? | Back to the real clock |
|---|---|---|---|
| Command line (best for demos) | `./build/EnchantedWorld.exe --hour 21.5` | No | run without `--hour` |
| T key while running | each press, in clock order: deep night (2) → **Fajr** → early morning (7) → midday (11) → **Dhuhr** → noon (14) → **Asr** → evening (17.5) → **Maghrib** → **Isha** → night (21.5) → real clock. A prayer stop lands 12 s before that congregation, so it starts almost at once. | No | keep pressing T |
| Hard-coded | `src/theme.h`: `constexpr float DEMO_HOUR = -1.0f;` set to an hour | Yes (`cmake --build build`) | set it back to `-1` |

Suggested hours: `7` early morning, `11` midday, `14` noon, `17.5` evening, `21.5` night, `2` deep night. While a fixed time is used, the clock label at the bottom left shows **(TEST)**. The game clock keeps moving forward from the fixed time, so the prayer times still arrive.

To show a mosque congregation at once, press **T** until a prayer stop (for example Dhuhr), or press **J** anywhere, or start with `--hour 13.48` and wait about one minute for Dhuhr.

---

## 3. Repository layout (every file)

```
CMakeLists.txt         build script; BUILD_TESTS option builds the 6 tests
README.md              user-facing overview
CG_ALGORITHMS.md       algorithm-to-code map for the report (older, see section 27)
.gitignore             ignores build/, build-*/, cmake-build-*/, *.exe, *.ppm, .vscode/, .idea/
assets/fonts/          OFL-Cinzel.txt, OFL-Fredoka.txt (font licences; outlines are compiled into src/fontdata.h)
tools/gen_fontdata.py  offline tool: TrueType outlines -> src/fontdata.h
tests/                 six headless test programs
src/                   all source code
```

### 3.1 `src/` file by file

| File | Lines | Role |
|---|---|---|
| `main.cpp` | 477 | Window (1280×720, 16:9 letterbox), GLFW callbacks, key handling, main loop, frame-time smoothing, village→garden cross-fade capture, screenshot/test mode. |
| `animation.h/.cpp` | 67 / 176 | The film clock: phases, timeline constants, `AnimState`, pause/seek/jump, the village wait, smootherstep. |
| `scenes.h/.cpp` | 34 / 338 | Which scene is on screen; village-hub clicks; congregation lock; Settings panel; mosque side pop-up; compass; toasts; corner buttons; clock label. |
| `world.h` | 74 | The one shared world layout: plateau coordinates of water, places and the visitable flag; aerial depth scale; stream and river curves. |
| `theme.h/.cpp` | 62 / 209 | Time of day from the device clock: six modes, colour parameters, blending, test override (T-key cycle with prayer stops), `DEMO_HOUR`, stars, moon and Milky Way. |
| `gfx.h` | 451 | Header-only 2D drawing helpers: colours, time-of-day tint, shapes, gradients, glows, ridges, trees, clouds, birds, view culling statistics. |
| `cgmath.h` | 293 | 2D graphics maths: `Mat3`, Bézier, Hermite, Kochanek–Bartels, arc length, midpoint displacement, value noise and fBm, Cohen–Sutherland, Sutherland–Hodgman, point-in-polygon, collisions, hash. |
| `cgmath3d.h` | 417 | 3D graphics maths: `V3`, `Mat4`, perspective, orthographic, lookAt, planar shadow, frustum, rays, diamond-square, bilinear, Catmull–Rom 3D, plane reflection, conical pendulum. |
| `gfx3d.h/.cpp` | 141 / 557 | The 3D renderer: begin/end of a 3D frame, own matrices, z-buffer, culling, Phong lights, spotlights, emission, fog, meshes, lathe, torus, terrain, procedural textures, billboards, planar stencil shadows. |
| `font.h/.cpp`, `fontdata.h` | 36 / 552 / 1307 | Own font rasteriser and the logo effects; glyph outline data. |
| `ui.h/.cpp` | 39 / 142 | Mouse state, text helpers, round corner buttons (Restart, Map, Prizes, Settings). |
| `game.h/.cpp`, `game_hud.cpp` | 80 / 143 / 203 | The game session: Total and per-scene scores, event feed, flying "+N" tokens, injured-child queue between playground and hospital, starting bank, player gender. |
| `mountain.h/.cpp` | 10 / 947 | The opening film: title, fractal mountains, camera spline, parting ranges, waterfalls, plateau, sun/moon arc, picking on the plateau. |
| `village.h/.cpp` | 32 / 1523 | The 2D village: buildings, roads, people, fair rides, the mosque building, fireworks, worshippers, hover labels, place vignettes. |
| `garden.h/.cpp` | 13 / 1031 | Garden drawing (lake, bridge, cottage, flowers, gardener, butterflies, windmill, stencil reflections). |
| `gardensim.h/.cpp` | 145 / 995 | Garden simulation (flowers, gardener FSM, EDF scheduler, A*, butterflies, ripples, wind). |
| `playground.h/.cpp` | 16 / 711 | Playground drawing and HUD. |
| `playgroundsim.h/.cpp`, `playground_config.h` | 193 / 1202 / 88 | Playground physics and scheduling; tunable numbers. |
| `station.h/.cpp` | 16 / 826 | Station drawing, departure board, dispatcher panel. |
| `stationsim.h/.cpp`, `station_config.h` | 199 / 1209 / 51 | Station simulation; tunable numbers. |
| `hospital.h/.cpp` | 16 / 921 | Hospital drawing (outside street and inside rooms). |
| `hospitalsim.h/.cpp`, `hospital_config.h` | 155 / 874 / 46 | Hospital simulation; tunable numbers. |
| `pathfind.h` | 96 | Reusable A* on a waypoint graph. |
| `fairlogic.h/.cpp` | 77 / 125 | Fair rules without OpenGL: tickets, prices, prizes, crowd-by-hour functions, game rules, projectile physics (unit-tested). |
| `fair_models.h/.cpp` | 101 / 1559 | Every 3D model of the fair (rides, stalls, circus, mirror hall, fountain, terrain, villagers and their outfits, prizes, shelf). |
| `fair3d.h/.cpp` | 44 / 1422 | The 3D fair: walking, cameras, picking, rides, shows, games, crowd, fireworks, mirrors, ticket booth, overlays, prize shelf viewport. |
| `lab3d.h/.cpp` | 24 / 374 | The 3D Lab test stage (key 9). |
| `mosque.h/.cpp` | 45 / 1131 | The mosque scene: halls, prayer timeline, congregation, individual prayers, Quran reading, the 3rd-row view (back-view figures), the prayer clock, the village lock API. |

### 3.2 `tests/`

| File | What it tests |
|---|---|
| `garden_sim_test.cpp` | Gardener state machine, watering cycles, carrying and dropping (house, door stone, lake, bridge), bridge route, gate, windmill click. |
| `playground_sim_test.cpp` | Pendulum period and energy, see-saw lever law, inclined plane, bounce restitution, falls, safety mat, injured child to hospital and back, scoring (including the safe-push and safe-ride points). |
| `station_sim_test.cpp` | Interval-partitioning platform plan, interlocking, stopping distance, Dijkstra re-routing, boarding, HOLD / DEPART NOW, dragging against red signals. |
| `hospital_sim_test.cpp` | Triage priority with ageing, room rules, cooldown, auto-triage, ambulances, admission threshold, shared Total vs scene scores. |
| `math3d_test.cpp` | Inverse matrices, lookAt, near/far mapping, frustum culling, picking rays, planar shadow, diamond-square. |
| `fair_test.cpp` | Tickets never push the Total below zero, prices, prizes, launch velocity, swept hits, conical pendulum, Catmull–Rom arc length, mirror reflection. |

---

## 4. Architecture

### 4.1 The frame (main loop in `main.cpp`)

Every frame:

1. **Frame time:** the raw delta is clamped to 0.1 s and smoothed with an exponential moving average (factor 0.2), so window drags or alt-tab do not make simulations jump.
2. `theme::update(dt)` re-reads the clock (once a second) and blends the colour parameters toward the current time of day.
3. `updateAnimation(now)` advances the film clock (`AnimState`).
4. `updateMouse(window)` converts the cursor into world coordinates (`ui::mouse`).
5. `game::update(dt)` animates the score roll-up and the flying tokens.
6. Title screen: the first click calls `startFilm` and is consumed.
7. **Modal blocking:** while the prize shelf, Settings or the mosque pop-up is open, the scene below receives no clicks (the real mouse is restored for drawing the buttons).
8. Village hub: a click on a place (found through the inverse plateau transform) calls `scenes::hubClick`.
9. `gardensim::update` and `scenes::updateLocation(dt)` run the active simulation. `updateLocation` also ticks the **prayer clock** (`mosque::tickClock`) in every scene.
10. `renderFrame` draws the scene, then `scenes::drawUI` draws the overlays and buttons (never tinted).
11. The window title shows the scene, film stage, time-of-day mode, film time, FPS and view-culling statistics.

### 4.2 Scenes (`scenes.h`)

```cpp
enum class SceneId { Intro, Garden, Playground, Station, HospitalOutside, HospitalInside, Lab3D, Fair, Mosque };
```

- **Intro** covers the title, the film and the village hub. **Garden** is the garden after the film. Both are drawn by the mountain/garden pipeline in `main.cpp`. All other scenes are drawn by `scenes::drawLocation`.
- `atVillageHub(s)` is true when the scene is Intro and the film is waiting at the village (`s.villageWait`).
- `goToVillage` (Map button or Esc) returns to the hub and skips the film. `restartFromBeginning` (Restart button or R) replays the whole film. The session (scores and every simulation's state) is kept in both cases; it resets only when the program closes.
- Leaving the fair calls `fair3d::leave()` (food and balloons stay in the fair).

### 4.3 Separation of simulation and drawing

Every interactive place has a simulation module with **no OpenGL** (`gardensim`, `playgroundsim`, `stationsim`, `hospitalsim`, `fairlogic`) and a drawing module. The simulations take a small `Input` struct (mouse position, down/pressed/released) and expose read-only state for drawing, the HUD and the tests. This is why they can be tested headlessly.

### 4.4 The 2D/3D split

- 2D scenes draw in world units with immediate mode. Every colour goes through `gfx::paint()`, which multiplies it by the time-of-day tint.
- 3D scenes (fair, prize shelf, 3D Lab) draw between `g3d::begin(camera)` and `g3d::end()`. `begin` loads the project's own projection and view matrices, enables the depth buffer, culling and lighting. `end` restores the 2D state so the HUD draws on top.

### 4.5 Data flow between places

- **Playground → Hospital:** a seriously injured child is queued with `game::sendToHospital`. An ambulance brings the child to the hospital (`takeInjured`). When healed (`kidHealed`), the child returns to the playground (`takeHealed`), worth +5 points.
- **Score → Fair:** `fair::buy` spends 10 points of the Total per ticket and never lets the Total go below zero.
- **Settings → Fair and Mosque:** `game::playerWoman()` picks the player's outfit in the fair and the mosque side.
- **Mosque → Village, Fair and Hub:** `mosque::jamaahNow()` empties the village streets and the fair crowd, locks the hub, and shows the countdown banner.

---

## 5. Coordinate systems and the world layout

### 5.1 2D screen space

The 2D world is `x ∈ [−WORLD_W, +WORLD_W]` with `WORLD_W = 16/9 ≈ 1.778`, and `y ∈ [−1, +1]` with y up. The window keeps a 16:9 picture (letterboxed when the window has another shape).

### 5.2 The plateau (village) coordinates: `world.h`

The village is drawn on the plateau layer of the film (layer depth f = 0.55). In plateau units, x grows to the right and y grows **away** from the viewer (up the screen). The visible part when the village is revealed is `x −0.95..0.95`, `y −0.84..0.05`, with the horizon at y = 0.

**Compass:** north is up the screen, south toward you, east right, west left. The sun rises on the right and sets on the left. The qibla from Bangladesh is about 277° (west, slightly north), so prayer faces **left**.

**Aerial perspective:** `depthScale(y) = 0.62 − 0.80·y`. Objects nearer the viewer (lower y) are drawn larger.

**Water:** stream from the hills (cubic Bézier `streamAt`) → rock-ledge waterfall → the big pond (centre −0.60, −0.33, radii 0.23 × 0.085) → river to the bottom edge (`riverAt`, widening `riverW`).

### 5.3 Places (`world::PLACES`)

| Place | Position (x, y) | Visitable | Notes |
|---|---|---|---|
| The Garden (cottage) | (−0.345, −0.255) | yes | North-east of the pond; a click opens the garden straight away. |
| Playground | (0.035, −0.66) | yes | Front of the village. |
| Railway Station | (0.56, −0.085) | yes | On the railway line (y −0.105). |
| Hospital | (0.76, −0.48) | yes | Right side. |
| Clock Tower | (0.68, −0.19) | no | Shows the real time; bell swings on the hour. |
| Village Fair | (0.0, −0.33), radii 0.29 × 0.135 | yes | Centre (3D scene). |
| Marketplace | (0.44, −0.56) | no | Bakery, grocer, florist, tavern, stalls. |
| Police Station | (0.88, −0.28) | no | Blue lamp, police car. |
| Detective Agency | (0.38, −0.20) | no | Left of the clock tower; detective at the door. |
| Fire Station | (0.90, −0.11) | no | Hose tower, bell, fire truck. |
| School | (−0.52, −0.69) | no | Bell cupola, clock, flag; children play in the yard 07:00–18:30. |
| Library | (−0.40, −0.59) | no | Columned building, next to the school. |
| Mosque | (0.47, −0.37) | yes | Men's and women's halls side by side. |
| Post Office | (0.25, −0.135) | no | Civic building near the Ferris wheel. |

`visitable = false` places show "*Name* is under construction – coming soon!" for 3 seconds. Hovering any place shows a label with "click to visit" or "under construction". During a congregation the label reads "closed: congregation time".

---

## 6. Time of day

### 6.1 The six modes (`theme.h`)

| Mode | Hours | Look |
|---|---|---|
| Early morning | 05:00 – 10:00 | Pink-gold dawn horizon, soft light, the last stars fading, low sun in the east (right). |
| Midday | 10:00 – 12:00 | Bright and clear (the original day palette). |
| Noon | 12:00 – 16:30 | Sun near the top, strong slightly warm light, hazy horizon. |
| Evening | 16:30 – 19:00 | Sunset in the west (left), orange horizon, purple sky, lights coming on. |
| Night | 19:00 – 24:00 | Deep blue, the moon, some stars, lit windows. |
| Deep night | 00:00 – 05:00 | Almost black sky, about 300 stars, a faint Milky Way band, the moon. |

Each mode is a `theme::Params` set: `tint`, `skyTop`, `skyHorizon`, `skyBlend`, `starAlpha`, `moonAlpha`, `sunAlpha`, `sunWarm`, `windowsLit`, `starDensity`. When the mode changes, the current parameters blend smoothly to the new ones. `theme::snap()` jumps straight to the target (used by screenshots).

**Where it shows:**
- Every 2D colour is multiplied by the tint.
- Sky gradients use `theme::skyColor`.
- Windows and lamps glow when `windowsLit > 0.5`.
- The sun and moon follow `mountain.cpp sunPos()`: east (right) at 06:00, top at noon, west (left) at 18:00; the moon is on the same arc offset by 12 h.
- In 3D, `g3d::sunFromClock()` gives the sun direction and colour (warm near the horizon, blue moonlight at night) and the fog/sky colours.
- In the garden, flowers dry faster at noon and slower at night.

### 6.2 Crowds by hour (`fairlogic.cpp`)

- **Village streets** (`villageCrowd`): 0 from 22:00 to 05:00 (everyone at home), rising 05:00–08:00, full by day, fading 18:00–22:00.
- **Fair** (`fairCrowd`): 0 from 02:00 to 05:00, a few in the early morning, busier through the day, full from late afternoon to midnight, then fading 00:30–02:00.
- **During a mosque congregation** both are forced to 0, and the band, the detective and the postman are hidden too (section 15.7).

### 6.3 Override and demo time

- `theme::setOverrideHour(h)` is used by `--hour`. The T key calls `cycleOverride`, which steps in clock order through 2, Fajr − 12 s, 7, 11, Dhuhr − 12 s, 14, Asr − 12 s, 17.5, Maghrib − 12 s, Isha − 12 s, 21.5 and back to the real clock (the prayer stops use the `JAMAAH_*` constants from `mosque.h`).
- `theme::DEMO_HOUR` (compile-time) fixes the time when ≥ 0.
- `theme::isOverridden()` tells whether a test hour is active. The clock label shows "(TEST)".
- **Prayer clock** (`mosque::prayerClock()`): with the real clock it equals the real time. With a fixed hour it starts at that hour and moves on with game time, so prayer times arrive during a demo. The clock label at the bottom left shows this clock.

---

## 7. The session: score, starting bank, settings, prizes

### 7.1 Scores (`game.h`)

```cpp
enum class Where { Garden, Playground, Station, Hospital, Fair, COUNT };
```

- **Total score** (`game::score()`): the sum of everything earned or lost anywhere. The same in every scene.
- **Scene score** (`game::scoreAt(w)`): only what happened in that place.
- `game::add(where, delta, fmt, ...)` records an event. `game::addAt(...)` also launches a flying "+N" token from a screen point to the scene score along a quadratic Bézier curve.
- **HUD** (`game_hud.cpp`): a compact panel at the top centre with the gold Total, the coloured scene score with the scene icon, the scene title and one line of key statistics. The event feed shows the latest events (bottom, or top-left in the garden). The score number pulses when a token lands.
- The score can go below zero through penalties, but never by buying fair tickets.

### 7.2 Starting bank

- `main.cpp` calls `game::giveStartingBank()` (Total = `game::START_POINTS` = **100**) and `fair::startWith(fair::START_TICKETS)` (**50** tickets; the old 3-ticket welcome gift is then not given).
- `game::init()` itself starts at 0, which the tests rely on.
- **Test key:** `=` (or keypad `+`) adds 100 points.

### 7.3 Player character (Settings)

- `game::playerWoman()` / `game::setPlayerWoman(bool)`. The default is **woman**.
- Changed with the **Settings** (gear) button, top right, at any time.
- Also changed by the mosque pop-up: choosing a hall switches the character to match.
- **Woman:** a long rose-pink gown with a matching pink hijab (section 14.10).
- **Man:** a Bangladeshi panjabi with a lungi and a white cap.

### 7.4 Prizes and the prize shelf

- Won at the fair games and kept for the session: Teddy Bear, Plush Bunny, Star Wand, Rubber Duck, Goldfish, Pinwheel.
- The **Prizes** button (gift box, top right, with a count badge) opens a wooden cabinet. It is a second 3D scene drawn in its own viewport, with the prizes spinning on the shelves.
- Close it with X or Esc.

---

## 8. Title screen and opening film

### 8.1 Phases (`animation.h`)

| Phase | Starts at (film s) | What happens |
|---|---|---|
| `PHASE_TITLE` | – | Title screen. The "Enchanted World" logo appears letter by letter (3.6 s), then everything is still until the first click. |
| `PHASE_OPENING` | 0.0 | Logo fades out (by 1.8 s); the camera flies to several mountain peaks. |
| `PHASE_REVEAL` | 14.6 | The two great mountain ranges part left and right; the village on its plateau appears. |
| `PHASE_JOURNEY` | 20.4 | The village is fully revealed. **The film waits here** (village hub) until a place is clicked. Clicking the Garden jumps straight to the living garden, like every other place. |
| `PHASE_GARDEN_REVEAL` | 27.4 | The camera zooms into the garden cottage; the village frame dissolves into the garden. Only shown with key **4** (a click on the Garden skips it). |
| `PHASE_LIVING_GARDEN` | 30.4 | The garden runs forever. |

**Two clocks:**
- The **film clock** stops at the village.
- The **ambient clock** (`AnimState::ambient`) always runs, so water, smoke, people and the train keep moving while the film waits.

Keys `0`–`5` jump to the phases, `←` `→` skip ±2 s, and Space pauses.

### 8.2 The title logo (`font.cpp`)

The logo text is rasterised by the program's own font engine. Each letter pops in with easeOutBack. The outline comes from morphological dilation, the glow from a 3× separable box blur (≈ Gaussian), and the bevel highlight from an offset difference mask. An additive light sweep runs across the logo.

### 8.3 The mountains (`mountain.cpp`)

- **Fractal ridgelines:** peak envelopes, 1D midpoint displacement (Fournier–Fussell–Carpenter), and value-noise fBm.
- **Painterly lighting:** lit west faces and shadowed east faces on every summit (light/shadow "spines"), noisy snow lines, rock streaks, and warm rim light toward the sun.
- **Aerial perspective:** colours blend toward the sky haze with distance.
- **Layered parallax camera:** `screen = Z^f · (p − f·C)` per layer depth f. Zoom-to-point keeps a chosen world point at a moving screen position.
- **Camera path:** a Kochanek–Bartels (TCB) Hermite spline through the key shots in log-zoom space. The zoom only ever increases.
- **Display lists** cache every static range.
- **Water:** a mountain cascade, stream and ledge waterfall drawn as Bézier ribbons with arc-length-parameterised flowing streaks. Spray and foam are a stateless analytic particle system, so the film can be scrubbed.
- **Sun light shafts** are clipped with Sutherland–Hodgman to the view.
- **Plateau picking:** the mouse is mapped back through the inverse layer transform, so hovering and clicking buildings works while the village is zoomed.
- **Garden zoom target:** `TARGET = COTTAGE − (1.456/8, −0.191/8)`, so the zoom lands on the cottage wherever it is placed in `world.h`.

### 8.4 The dissolve into the garden (key 4 only)

`main.cpp` copies the finished village frame into a texture (`captureFrame`). It then draws the garden and lays the village texture over it with fading alpha.

---

## 9. The village hub

### 9.1 What is drawn (`village.cpp`)

**Static ground** (`drawVillageGround`, a display list):
- roads (Catmull–Rom splines that widen toward the viewer)
- the fairground sand, the playground sand and the school yard
- the clock-tower square and the mosque forecourt
- the railway and the windmill's golden field
- **tulip fields** at the bottom right: the colourful horizontal stripes are rows of flowers with hedgerows between them

**Live layer** (`drawVillageLive`): sorted far → near every frame (painter's algorithm by y).

- **Houses:** 20 cottages in 4 styles. They have smoke from the chimneys and windows lit at night.
- **Landmarks:**
  - Clock tower, which shows the real time; its bell swings on the hour.
  - Hospital and station building.
  - Windmill on the golden field behind the pond.
  - Old watch tower by the railway tunnel.
  - Marketplace with three shops (bakery, grocer, florist), a tavern and vendors.
  - Police station, with a flashing blue lamp and a police car.
  - Detective agency, with a swinging magnifying-glass sign and a detective in a deerstalker looking around.
  - Fire station, with a hose tower, a bell, and a fire truck with a flashing light.
  - School, with a bell cupola, a clock and a waving flag.
  - Library, with columns and a pediment with a book.
- **Post office:**
  - two red-brick wings and a white columned portico with a working clock
  - a red "POST" sign with envelopes
  - a red pillar box
  - a red mail van with a yellow stripe and a postman walking with his satchel
  - (no flag)
- **Mosque:** section 9.3.
- **The fair (2D):**
  - Ferris wheel (gondolas stay upright), carousel and chair swing (riders on ellipses, drawn in two passes, back half then front half)
  - circus big top, helter-skelter, band on a stage, the fair arch, stalls and bunting
  - bulbs glow at night
- **People:**
  - villagers walking along the roads (up to 44, by `villageCrowd`), a horse cart on the main street, people at the station
  - fair visitors (by `fairCrowd`)
  - children on the playground swings, slide and merry-go-round, and school children in the yard (07:00–18:30 while the streets are busy)
- **The train:** comes in from the right, stops at the station, and goes on into the tunnel.
- **Trees and pines** sway gently.
- **Fireworks** (evening and night, while the fair has people):
  - Four rockets, all launched from **inside the fairground ellipse**.
  - High rockets climb above the horizon and burst as **round shells** (vertical bloom, sparks sag under gravity).
  - Low rockets burst just above the fair as a **flat ring** (ratio 0.32, horizontal bloom lying on the ground plane).
  - Stateless: every spark is a closed-form function of time.
- **Compass rose** at the bottom right (N up, E right, S down, W left).
- **During a congregation** (`peopleAway`): nobody is drawn outside (walkers, cart, station people, children, fair visitors, the band and its music notes, the detective, the postman), the Ferris wheel, carousel and chair swing stand still and empty (their animation time is 0), and no fireworks go off. Only the outdoor rows of worshippers are drawn (section 9.3).

### 9.2 Interaction

- **Hover:** a highlight ellipse under the place and a label with its name and status (`villageHover` + `spots()`).
- **Click:** `scenes::hubClick(name)`:
  - **During a congregation**, anything except the mosque shows "*It is Dhuhr congregation time – only the mosque is open (m:ss left)*". The hover label says "closed: congregation time".
  - Places not built yet show the "under construction" toast.
  - **The Garden** opens straight away (`jumpToPhase(PHASE_LIVING_GARDEN)`), with no zoom, like the other places.
  - **Playground, Railway Station, Hospital** switch scene (the hospital opens outside).
  - **Village Fair** enters the 3D fair.
  - **Mosque** opens the "Visit the Mosque" pop-up (section 15.1).

### 9.3 The mosque building in the village

Seen from the south (north is up), the building is about 3.4 units wide in its own drawing scale. It shows that the two halls are **separate and side by side**:

- **Men's hall (west, left):**
  - white walls with a green band and gold crenellation, and three arched windows
  - the **men's door on the west side**, with a man pictogram above it
  - a large **onion dome** on a drum
  - the **mihrab apse** with a small dome on the west wall (direction of prayer)
- **Dividing wall:**
  - runs from the forecourt into the building and splits the courtyard in two
  - green-grey paving for the men, rose paving for the women
  - the **minaret** rises from it, with two balconies and a small onion dome
- **Women's hall (east, right):**
  - plum band, jali (lattice) windows
  - its **own door on the east side**, with a woman pictogram, behind a **privacy screen**
  - its own smaller onion dome
- **Onion domes** (`onionDome`): the profile is `r(u) = R·(1 + 0.25·sin(1.1πu))·cos(π/2·u^1.5)`. They bulge slightly above the base and narrow to a point. Each has a lit half and a shaded half, a highlight strip, a base band, and a gold finial with a crescent.
- **Night:** windows and doors glow.
- **Roads:** the fair → mosque road reaches the men's (west) side and the mosque → market road leaves from the women's (east) side.
- **During a congregation:** two extra rows of men pray outside on the men's forecourt (`drawWorshipper`, 14 figures). They stand, bow, prostrate and sit in time with the imam (`mosque::jamaahPose()`).

---

## 10. The Garden

**Files:** `garden.cpp` (drawing), `gardensim.cpp` (simulation). The garden loops every 60 s for its periodic motions (`GARDEN_LOOP_SECONDS`).

### 10.1 The scene

- **Lake:** a free-form shore polygon on the left running off the screen edges. It is filled as a star-shaped triangle fan, with sand and mud banks. Shore stones are placed by arc length with a minimum spacing.
- **Stencil reflections:** the cliff, waterfall and bridge are mirrored with `Mat3::reflectY` and a skew reflection under the slanted bridge, drawn only inside the water.
- **Wooden bridge** to the far bank, where more flowers grow.
- **Cottage** on the right (the same drawing as the village house), with a door, a stepping stone, walls, a fence and a **garden gate** that swings open (projected rotation `w·cos θ`) when the gardener passes.
- **Stepping-stone path** (Catmull–Rom), **windmill** (hierarchical sails), meadow, **four butterflies**, the **can-filling cove**.

### 10.2 Flowers

Each flower has water, growth and health, with its own thirst rate, growth rate and frailty.
- Water below 0.45 means it needs water. Below 0.18 it starts to suffer.
- A dead flower is replanted after 25 s.
- The sun dries the soil faster: early morning 1.0×, midday 1.3×, **noon 1.6×**, evening 1.0×, night 0.6×, deep night 0.5×.

### 10.3 The gardener

- **State machine:** InHouse, Leaving, ToPond, Filling, ToRow, ToFlower, Watering, Returning, Entering, Dragged, UserWalk.
- **When he leaves the house:** when 3 flowers are thirsty, or a flower will become critical within 15 s. He rests at least 2 s inside.
- **Scheduling:** Earliest-Deadline-First with a binary min-heap. The row whose flowers become critical first is served first.
- **Route:** a boustrophedon (serpentine) walk along the rows from the nearest end; A* on a waypoint graph (door → path → pond bank → row ends → bridge → far bank).
- **The can:** serves 12 flowers. Filling takes 1.8 s; one pour takes 1 s.

### 10.4 Interactions

- **Carry the gardener:** press and drag him, then let go.
  - On the first stepping stone in front of the gate: he goes **into the house**.
  - On the house itself: he stays **outside**.
  - While he is inside, press the house **wall** (not the roof): he comes out into your hand.
  - Dropped in the lake: he wades to the nearest shore point (projection onto the shore polyline).
  - Dropped on the bridge: he stands on the deck.
- **Butterflies** flee the cursor with smooth Reynolds steering. They have four sensitivity personalities (16 test headings, limited turn rate and acceleration). A scared butterfly sparkles for 5 s.
- **Click the water:** ripples. **Click the windmill:** a gust of wind spins it faster, then it slows down.
- **H:** toggles the garden's statistics HUD.

### 10.5 Score

+2 per flower that reaches full bloom; −5 per flower that withers. Events are batched.

---

## 11. The Playground

**Files:** `playground.cpp`, `playgroundsim.cpp`, `playground_config.h` (name "Sunny Playground", 9 children of 20–45 kg).

### 11.1 Equipment and physics

| Item | Model |
|---|---|
| 2 swings | Damped, driven pendulum `θ'' = −(G/L)·sin θ − c·θ' + pump`, semi-implicit Euler, 4 sub-steps. Amplitude from the energy. Length 0.52, G = 3.6 (period ≈ 2.4 s). The child pumps up to about 40°. At 57° the child is scared (red warning); at 65° the child **falls off**. |
| See-saw | Rigid beam about the pivot, torque `G·cos φ·(m_L·d_L − m_R·d_R)`. Lever-law balancing seats the heavier child at `d = d_light·m_light/m_heavy` (click the pivot to toggle). Ground contact with restitution; slamming faster than 2.3 rad/s bumps the child. |
| Slide | Inclined plane `a = G·(sin α − μ cos α)`, μ = 0.25, then ground friction. **Waxed** (click it) for 14 s: μ = 0.03. Faster than 1.45 at the bottom means the child flies off the end. |
| Ball | Projectile with gravity, restitution 0.62 per bounce, rolling friction, wall reflections, goals. Circle–capsule collision with children: faster than 1.5 makes the child cry; faster than 2.3 injures. |
| Safety mat | Draggable. An AABB test decides whether a fall lands softly on the mat. |

### 11.2 Children

- **States:** Wander, ToQueue, Queued, ToRide, Riding, Playing, Dragged, Falling, Hurt, ToGate, Away (in hospital), Returning.
- **Scheduling:** one FIFO queue per ride (multi-server for the 2 swings, pairs for the see-saw). Round-robin ride time of 12 s. A child joins the shortest expected wait (load balancing), ignores queues longer than 40 s, and avoids repeating the last ride.
- A child injured seriously cries for 3 s, walks to the gate and goes to the **hospital**. It comes back when healed.

### 11.3 Interactions

- **Swings:** click a swing to push it; three quick pushes make the child fall (−15).
  - **Safe pushes:** every push starts a 3 s check (`SAFE_PUSH_WINDOW`). If the child has not fallen by then, the push earns **+1** (`SCORE_SAFE_PUSH`).
  - **Safe ride:** if a ride you pushed ends without a fall, it earns **+3** (`SCORE_SAFE_SWING`, popup "SAFE RIDE!").
  - A fall cancels the pending pushes of that ride: pushes that caused a fall earn nothing.
- **Slide:** click a child at the top of the slide and they slip off. Click the slide to wax it.
- **See-saw:** swipe the mouse **up** on a child sitting on it and they are flung off; a plain click pushes that end down.
- **Carrying children:** drag a child onto a ride. A carried child let go high in the air (above y −0.10, not on a ride) falls.
- **Ball:** drag the ball and release to throw it. The dotted line shows the predicted path.
- **Safety mat:** drag it under the swing or the slide end to catch falls.

---

## 12. The Train Station

**Files:** `station.cpp`, `stationsim.cpp`, `station_config.h` (name "Enchanted Central").

### 12.1 Layout

- Two platforms: platform 1 on track 0, platform 2 on track 1.
- Approach line, crossover points, home signal, starter signals at the platform ends.
- Footbridge with stairs, level crossing over track 0, station entrance, departure board, dispatcher panel.
- Trains of 3 cars (6 doors), capacity 60.

### 12.2 Simulation

- **Timetable:** planned arrivals about every 15 s (±4 s), dwell about 11 s (±3 s).
- **Platform planning:** greedy interval partitioning, re-run twice a second. A platform is confirmed 25 s before arrival; after that a conflict only delays the train. Trains are kept 3 s apart.
- **Signals:** finite state machines with block interlocking. The home signal is red while the points or the destination platform are occupied or held. A starter signal is green only when the train is ready and the block ahead is clear. Points are locked under a train.
- **Train motion:** accelerate at 0.35 to 0.9, brake to stop exactly at the target using `v² = 2ad`.
- **Passengers:**
  - Arrivals are a Poisson process (mean 2.4 s, at most 38 on the station).
  - Routes come from **Dijkstra** on the walkway graph (concourse, platforms, stairs ×1.8 cost, footbridge ×1.1, level crossing). Closing the bridge or the crossing gives an edge infinite cost and everyone re-routes.
  - Boarding uses per-door FIFO queues, doors chosen by least load, 0.45 s per passenger. A train waits at most 6 s extra for late boarders; passengers who miss it are re-booked.

### 12.3 Interactions

- Click a train to open **DEPART NOW** / **HOLD +10 s**. Both work at any time, including during boarding.
- **Drag a train** along its track (at most 1.4 u/s). The train ahead and red signals still stop it.
- **Drag a passenger** onto the right train (+2) or the wrong one (−2).
- Click the home signal, the starter signals, the points lever, the footbridge, the entrance and the level crossing to toggle them.
- The departure board shows ON TIME / LATE / EARLY / HELD / PLAT CHANGE. A yellow banner announces every timetable change.

---

## 13. The Hospital

**Files:** `hospital.cpp`, `hospitalsim.cpp`, `hospital_config.h` (name "Enchanted Heals").

### 13.1 Outside

- A street with 5 pedestrians.
- Each pedestrian has a **hidden** symptom score from 0 to 1:
  - At 0.50 or more the person needs care.
  - At 0.82 or more they are an emergency.
  - Half of the sick walk in by themselves.
- **Ambulances** come about every 22 s (±6, seeded randomness). They follow a state machine (Approach, Unload, Hold, Leave) with one bay in FIFO order, and they bring injured playground children.
- Drag a person who looks unwell onto the building to admit them: +3 if really sick, −2 if healthy. The building test uses the building's real stepped silhouette (point in polygon).
- Click the door to go inside.

### 13.2 Inside

- **Rooms:** Reception | Waiting (12 seats) | Emergency (2 beds + 3 queue places) | Consultation (2 places). The EXIT button is at the top left.
- **Triage:** a max-priority queue with ageing: `priority = kind weight + severity·50 + seconds waited`.
- **Placement rules:**
  - Emergency: bleeding, broken arm, broken leg, surgery.
  - Consultation: fever, cough, check-up.
- **Your job:** drag patients to the right room.
  - Right room +5, wrong room −3.
  - A patient pulled out of the ER is locked out of it for 12 s.
- **Automatic events:**
  - If you leave someone waiting 30 s, the nurse assigns them automatically.
  - An emergency patient left waiting 35 s gets worse (−1).
- **Results:** a patient healed and released +2; a playground child healed +5 (the child goes back to the playground). Above 14 patients the hospital is **FULL**.

---

## 14. The Village Fair (3D)

**Files:** `fair3d.cpp` (play), `fair_models.cpp` (models), `fairlogic.cpp` (rules).

### 14.1 Entering and leaving

- Click the Village Fair in the hub (locked during a congregation).
- A toast says "Welcome to the fair! You have N tickets. (? = how to play)".
- **Leaving:** Esc or MAP returns to the village. Esc first closes the how-to card or the booth panel. Held food and balloons stay in the fair.

### 14.2 Layout (world units, metres; the fence half-size `EDGE = 45`)

| Thing | Position |
|---|---|
| Gate / spawn | (0, 0, 45) / (0, 0, 42.5) |
| Ticket booth | (7.5, 0, 37), window faces −x |
| Fountain | (0, 0, 0) |
| Food stalls | cotton candy (−10, 30), ice cream (−10, 22), popcorn (−10, 14), balloons (−6.5, 35), tea (−10, 6), juice (−10, −2), food court (−19, 30) |
| Game stalls | darts (13, 28), coconut shy (13, 18), ring toss (13, 8), duck pond (22, −4) |
| Rides | Ferris wheel (−24, −16), r 9 h 11; carousel (0, −21), r 6; helter-skelter (23, −22), h 12; chair swing (−26, 12) |
| Shows | circus big top (0, −35), r 9; hall of mirrors (32, 12), 12 × 9, door on −x |

Around it: fractal hills (diamond-square terrain flattened under the fairground), trees (LOD by distance), a fence, lamps, bunting, string lights, planters and benches.

### 14.3 Controls and views

- **Walking:** W / S or ↑ / ↓ walk; ← / → turn; A / D step sideways; Shift runs.
- **Looking and using:** drag on an empty spot (touchpad or mouse) to look around (yaw/pitch). A short **tap** uses what the cursor points at (ray picking).
- **Cursor:** hidden while you walk with the keys, back as soon as the mouse moves.
- **V** or the **VIEW** button cycles the views:

| View | What you see |
|---|---|
| First person | The default: the eye in your head. |
| Behind me | Third person: you see yourself. |
| Angled | A high oblique view. |
| Top | A vertical view whose "up" is your walking direction. |

- **? button** (bottom right) opens "How to enjoy the fair" (controls and tickets). It does **not** open by itself and has no gender choice; gender is in Settings.
- Bottom right also shows a **Tickets: N** badge. Floating labels show each attraction's name and price; pointing at one shows "click to ride / play / buy".
- Collision: you and the villagers are pushed out of rides, stalls and walls (circle–circle and circle–AABB).

### 14.4 Tickets and the booth

- 10 points of the Total = 1 ticket. A new game starts with 50 tickets. You can only buy what the Total covers (`affordable()`), so the Total never goes below zero.
- **The booth pop-up ("Ticket Booth – How Tickets Work"):**
  - your tickets, your Total and how many tickets it buys
  - how tickets work, step by step: you buy them here, points come from the other places, 10 points = 1 ticket, what they are spent on, prices read from the price table, prizes not points
  - the starting bank
  - Buy 1 / Buy 5 / Buy 10 (enabled only when affordable)
  - when you cannot afford one ticket, how many more points you need
  - Got it
- **No tickets:** a yellow arrow at the screen edge points to the booth when it is off screen, with "No tickets? Follow the yellow arrow to the TICKET BOOTH". Within about 7 m of the booth, or when any part of it is visible, the arrow disappears and the line says "You are at the TICKET BOOTH. Click its window to see how tickets work."

### 14.5 Prices

| Attraction | Kind | Price | Notes |
|---|---|---|---|
| Ferris Wheel | Ride | 4 | One full turn (2π / 0.17 s ≈ 37 s). |
| Carousel | Ride | 2 | 26 s on a painted horse. |
| Helter-Skelter | Ride | 2 | Climb, then a 12 s spiral slide, accelerating (u = (t/T)^1.35). |
| Chair Swing | Ride | 3 | 24 s; chairs fly out by the conical pendulum. |
| Circus Show | Show | 3 | 34 s inside the dark big top with spotlights. |
| Hall of Mirrors | Show | 2 | The turnstile opens for 90 s; walk in. |
| Balloon Darts | Game | 2 | 3 darts; pop 2 balloons → Teddy Bear. |
| Coconut Shy | Game | 2 | 3 balls; knock 1 coconut → Plush Bunny. |
| Ring Toss | Game | 2 | 3 rings; ring 1 bottle → Star Wand. |
| Duck Pond | Game | 1 | Pick a duck; every duck wins (Rubber Duck / Goldfish / Pinwheel). |
| Cotton Candy, Ice Cream, Popcorn, Tea, Mango Juice | Food | 1 | Held in front of you; click anywhere to take a bite (3 bites). |
| Balloons | Food | 1 | A balloon on a string floats along with you. |

- **Rides:** you really sit on the ride. The camera is computed with the same transforms that draw the seat. During a ride, drag or use the arrow keys to look around; "Get off" ends early.
- **Games:** aim with the cursor and click to throw. The aim point is a ray–plane intersection. Each throw flies a real parabola (`launchVelocity`), and swept segment–sphere tests prevent tunnelling.

### 14.6 Shows

- **Circus:** a juggler, a trapeze artist (pendulum) and a clown on a unicycle, each followed by a spotlight.
- **Hall of mirrors:** stencil-buffer planar reflections. There is a plain mirror, a tall one and a wide one (non-uniform scale along the mirror axes), and you see yourself in them.

### 14.7 The crowd

- **Numbers:** 40 villagers (`initNpcs`) walk between 17 points of interest with seek and separation steering. How many are shown follows `fairCrowd(hour)`; there are none during a mosque congregation.
- **Mix of visitors** (`lookFor`, shares out of 100):

| Group | Share | Outfits |
|---|---|---|
| Bangladeshi men | 20 | Light panjabi, a **checked lungi** (rings and stripes in a contrasting colour), most with a **red-and-white checked gamchha** over the left shoulder, a white tupi cap. |
| Bangladeshi women | 18 | **Sari** in a strong colour with a **wide contrasting border**, front pleats, the pallu over the shoulder with its border, the anchal over the head with the border framing the face, a blouse in a contrasting colour. |
| Pakistani men | 10 | Matching **shalwar kameez** with a dark **waistcoat** with gold buttons, and a **Sindhi cap** (colourful, mirror work, front cut-out) or a grey **karakul (Jinnah) cap**. |
| Pakistani women | 10 | Knee-length **kameez** in a deep colour with **gold embroidery** at the hem, neckline and cuffs; a contrasting **dupatta** in a V across the front and down the back. |
| Arab men | 7 | White **thobe** with a ghutra and black agal. |
| Arab women | 7 | Black **abaya** (some with niqab). |
| Palestinian men | 7 | Either a **keffiyeh on the head** (white with a black diamond-lattice pattern, black agal) with a long robe and a dark jacket, or everyday clothes with the **keffiyeh round the neck** (checked ends and fringe). |
| Palestinian women | 7 | Black or indigo **thobe** with **red tatreez** cross-stitch: square chest panel with gold diamonds, side and back panels, hem band, red cuffs; white or black scarf. |
| Omani men | 3 | **Dishdasha** with tassel and embroidered **kumma** cap. |
| Western Muslims | 2 + 2 | Jacket and trousers; jacket, hijab and jeans. |
| Children | 4 + 3 | Boys in caps, girls in frocks (some in hijab). About half wave a **small Bangladesh flag**. |

- **Bangladesh flags:** about 1 in 5 Bangladeshi men and 1 in 6 Bangladeshi women also carry a small flag on a stick.
- **How characters are built:**
  - Bodies are surfaces of revolution (lathe meshes: torso, ankle robe, knee robe, skirt, drape, limbs).
  - Heads are ellipsoids; headwear uses ellipsoids, tori and cylinders.
  - Characters are hierarchical: body → legs and arms swinging in opposite phase → head → face and headwear.
- **Test line-up:** the `lineup` spec token shows one villager of every outfit in a row (section 25).

### 14.8 Lighting, effects and the scene by time of day

- **Sun:** a directional light from the clock. Daytime planar shadows use the stencil so overlaps do not darken twice.
- **Night lights:**
  - Point lights at night: the 6 lamps nearest you (attenuation), plus billboard halos.
  - Emissive bulbs on the rides and lamps.
  - The circus has spotlights.
- **Atmosphere:** fog in the sky's horizon colour, and an additive sun glow at the projected sun position.
- **Fountain:** a particle system (about 900 drops/s, centre jet and 8 arcing jets) with animated water normals.
- **Fireworks** (19:00 – 01:00 at night), every 2.8 s:
  - 60% are high spherical shells (28–36 m).
  - 40% are low **horizontal rings** (13–16 m) blooming parallel to the ground.
  - Burst points are always at least 16 m inside the fence, so no spark leaves the fair.
- **Balloon pops** in the darts game make spark bursts.

### 14.9 Picking and labels

- Mouse rays are unprojected with `(P·V)⁻¹`. Ray–sphere tests pick attractions and ducks; the nearest hit within reach wins.
- Labels are 3D points projected to the screen.

### 14.10 The player's character

- **Woman** (default): `Outfit::Gown`.
  - **Gown:** a floor-length A-line gown in rose pink with blush lace bands near the hem, long sleeves with lace cuffs, and a slight waist and hip shape.
  - **The back:** a deeper-rose satin sash tied in a bow with two long ribbon tails, pearl buttons down the bodice, and soft pleats down the skirt.
  - **Hijab:** pink, falling over the shoulders and upper back; a fold frames the face, with a pearl pin.
  - **Walking without floating:** the hem rests on the ground. The legs and feet move inside the gown with shorter steps, the knees push the fabric forward, the skirt sways with each step, and the arms swing softly.
- **Man:** a Bangladeshi panjabi and lungi with a white cap.
- Visible in the Behind and Angled views and in the mirrors.

---

## 15. The Mosque

**Files:** `mosque.cpp`, `mosque.h`. The scene is 2D, in the same style as the other 2D scenes.

### 15.1 Choosing a hall

- Clicking the mosque opens **"Visit the Mosque"**. It always appears, whatever the Settings gender.
- **Men's side** / **Women's side**: the current gender is highlighted. Choosing a side **switches the character to match** and opens that hall. **Cancel** closes the pop-up.

### 15.2 The halls

Both halls are seen from the side, with the qibla wall on the **left** (west), so everyone faces left.

| | Men's hall | Women's hall |
|---|---|---|
| Colours | Green accents, red prayer carpet | Plum accents, teal carpet |
| Left (qibla) wall | **Mihrab** niche (gold-framed, tiled, with a lamp), drawn on the side wall by a bilinear mapping; **minbar** with steps and a domed canopy | A **solid** wall with a tiled arch panel. The men's hall is on its other side; the halls cannot see each other. A **speaker** carries the imam's voice. |
| Entrance | Arched door at the right of the back wall with a man pictogram: "The men's entrance (west side of the mosque)" | Its own door with a woman pictogram: "The women's own entrance (east side of the mosque)" |

**Shared features:**
- four arched windows showing the sky of the current time of day (stars at night)
- a gold calligraphy-style band (a flowing pattern, not real text)
- a ceiling of small arches and hanging lamps that glow more at night
- a bookshelf of Qurans
- a carpet with row (saff) lines and small arch motifs pointing toward the qibla
- **Lighting:** indoors only part of the time-of-day tint is used (the lamps keep the hall warm and bright).

**Hover labels:** point at anyone to see what they are doing, or at the door or the wall to read about the separation.

### 15.3 The people

Each hall has its own people (the imam is only in the men's hall; the women follow him through the speaker).

| # | Role | Free-time activity | Place in the rows |
|---|---|---|---|
| 0 | Imam (men only) | Dhikr near the mihrab | In front, alone |
| 1 | Reader | Reading the Quran on a rehal (folding stand), pages turning, gently rocking | Row 1 |
| 2 | Worshipper | Sunnah before; sunnah after (or nafl) | Row 1 |
| 3 | Teacher | Helps a child read the Quran (points at the line) | Row 1 |
| 4 | Worshipper (**leaves** after the prayer) | Sunnah before; nafl | Row 2 |
| 5 | Child | Learning to read the Quran (smaller, rocking) | Row 3 |
| 6 | Worshipper | Dhikr with prayer beads (tasbih, a bead moves every second); sunnah after | Row 2 |
| 7 | Worshipper (**leaves** after the prayer) | Sunnah before; nafl | Row 2 |

- **Figures:** each figure is a **2D forward-kinematics skeleton** (hip → thigh → shin → foot; hip → torso → shoulder → upper arm → forearm; torso → head) drawn with capsules.
  - Men: kurta or thobe, trousers, bare feet, white tupi cap, some with beards.
  - Women: long dress covering the legs, a prayer hijab (khimar) over the shoulders and back.
  - Faces turn toward you or away for the two salams; the index finger rises in the tashahhud.
- **Walking** uses a stride parameter (the legs swing apart).

### 15.4 Prayer positions and rak'ah structure

**Positions:**
- **Standing:** hands at the sides, or hands folded on the chest (qiyam)
- **Bowing (ruku):** back level, hands on the knees
- **Prostration (sujood):** forehead, hands, knees and toes on the floor
- **Sitting on the heels:** jalsa, or tashahhud with the finger raised
- **Salam** to the right and to the left (face turned)
- **Cross-legged sitting** for reading

`buildSalah(n, full)` builds the key list for **n rak'ahs**:

```
for each rak'ah r = 1..n:
    Qiyam (takbir "Allahu Akbar"; Al-Fatiha + a surah in rak'ah 1-2, Al-Fatiha only in 3-4)
    Ruku            "Allahu Akbar"
    Standing        "Sami' Allahu liman hamidah"
    Sujood          "Allahu Akbar"
    Jalsa           "Allahu Akbar"
    Sujood          "Allahu Akbar"
    if r == 2 and n > 2:  first Tashahhud, then stand up for rak'ah 3
    if r == n:            final Tashahhud, Salam right, Salam left ("As-salamu alaikum wa rahmatullah")
```

- **The congregation is never random:** the order of the steps is fixed by `buildSalah`, and only the hold times are stretched by `fitSalah` (section 15.5).
- **Moving between positions:** each move takes 0.9 s with smoothstep-blended joint angles.
- **Following the imam:** followers move 0.25–0.55 s after the imam (`lag`).
- **Imam's words:** shown in a speech bubble for about 1.4 s after each move, above the imam in the men's hall and from the speaker in the women's hall.
- **Subtitle:** shows "rak'ah k of n" and whether the imam recites **aloud** (Fajr, Maghrib, Isha, rak'ahs 1–2) or **silently**.

### 15.5 Prayers, times and durations

| Prayer | Window (game hours) | Congregation starts (`JAMAAH_*`) | Fard rak'ahs | Congregation length | Sunnah before / after |
|---|---|---|---|---|---|
| Fajr | 04:30 – 09:00 | 05:30 | 2 | **5 min** | 2 / – |
| Dhuhr | 09:00 – 15:30 | 13:30 | 4 | **10 min** | 4 / 2 |
| Asr | 15:30 – 17:30 | 16:30 | 4 | **10 min** | – / – |
| Maghrib | 17:30 – 19:00 | 17:45 | 3 | **7.5 min** | – / 2 |
| Isha | 19:00 – 24:00 | 20:00 | 4 | **10 min** | – / 2 |
| Tahajjud | 00:00 – 04:30 | none | – | – | voluntary prayer alone |

- **Length:** `congregationLength(rakahs) = rakahs × 150 s` (2.5 min per rak'ah), so the longest congregation is 10 minutes.
- **Fitting the length:** `fitSalah` stretches the key list to the exact length without changing the order of the steps. 70% of the extra time goes to the standing recitation (weighted 1.5× in rak'ahs 1–2), 20% to the tashahhud (the final tashahhud weighted 2×, so it is twice as long as the first), and 10% spread over the other positions.
- **Individual prayers** (sunnah, nafl, Tahajjud) use the same order with shorter holds. Nafl is randomly **2 or 4 rak'ahs** per person and per cycle.

### 15.6 The timeline of each prayer (a small state machine)

`tIn` = seconds since the congregation start (negative before it).

| Phase | When | What happens |
|---|---|---|
| Free | far from the congregation | Quran reading, the teacher and child, tasbih, nafl prayers in loops. The two "leavers" are not in the mosque. Subtitle: "Dhuhr time: the congregation is at 13:30 – Quran reading, nafl and dhikr until then". |
| Before | from `before` seconds before the iqamah (≥ 16 s, enough for the sunnah before) | The two leavers **walk in through the door**; the sunnah before (if any) is prayed individually; others read or do dhikr. |
| Iqamah | 4 s before the start | Bubble "Qad qamatis-salah". **Everyone stops what they are doing** and walks into straight rows behind the imam. Nobody reads or prays sunnah. |
| Congregation | `0 .. length` | Everyone, including the readers and the child, prays the fard behind the imam. Nobody prays sunnah or reads the Quran. If you are in the hall, your view moves into the 3rd row (section 15.9). |
| Dhikr | 6 s | Everyone sits in the rows: SubhanAllah, Alhamdulillah, Allahu Akbar. |
| Disperse | 4 s | The two leavers **walk out of the door** and disappear; the rest walk back to their places ("Staying for the sunnah and the Quran"). |
| After | ≥ 60 s | Sunnah after (if any), nafl, Quran reading, the teacher and child, tasbih. |
| Night | Tahajjud window | No congregation. The imam, teacher and child are absent; a few people pray Tahajjud alone, someone reads, someone does dhikr. |

### 15.7 The village lock during a congregation

`mosque::jamaahNow()` returns `{active, name, rakahs, elapsed, length, secondsLeft}`. It is active during the Iqamah and Congregation phases.

**While it is active:**
- **Hub:** every place except the mosque refuses to open and shows the congregation message. Hover labels say "closed: congregation time".
- **Countdown banner** at the top in every scene except the mosque: "*Dhuhr congregation (4 rak'ahs): the whole village is at the mosque – places reopen in 3:47*".
- **Empty village:** no street walkers, horse cart, station people, school or playground children, fair visitors, band, detective, postman or fireworks; the fair rides stand still and empty. In the 3D fair the crowd is empty too.
- **Outdoor rows:** two rows of men pray outside on the men's forecourt in time with the imam (`mosque::jamaahPose()` gives standing / bowing / prostrating / sitting).

**After it:** the moment the congregation ends, all places unlock.

**T key:** the prayer stops of the T-key cycle (section 6.3) set the clock 12 s before a congregation, so the lock starts almost at once.

**J key:** `mosque::startJamaahNow()` starts the congregation of the current prayer at once (Dhuhr if it is the Tahajjud window). The forced congregation runs through its full timeline; the normal schedule resumes afterwards.

### 15.8 The prayer clock

- `mosque::tickClock(dt)` is called every frame from `scenes::updateLocation`, which accumulates game seconds.
- `mosque::prayerClock()` gives the hour: the real time, or the fixed demo/test hour plus the game seconds since it was set.
- The congregation times above are compared with this clock.

### 15.9 Joining the congregation: the 3rd-row view

If you are in a hall during the congregation, you become part of it.

1. **Side view first:** for `ROW_VIEW_AFTER` = 8 s (counted from when you entered, or from the start of the prayer) you see the whole hall from the side, as usual.
2. **Into the row:** the view then cross-fades (`rowBlend_`, about 0.5 s, drawn with `gfx::alphaMul`) into a view **from your place in the 3rd row**, facing the qibla wall (`drawRowView`):
   - **Ahead:** the qibla wall with the mihrab and minbar (men's hall), or the tiled arch panel and the speaker (women's hall); side walls; the carpet with its row lines.
   - **Imam** (men's hall only) in front, then **row 1** (7 people) and **row 2** (6 people), and **4 neighbours in your own row** at the sides, large and close; the edge of your prayer mat at the bottom.
   - Everyone is seen **from behind** (`drawFromBehind`): legs, or the soles of the feet when sitting or prostrating; an upright torso when standing; a rounded, shaded back with a spine line when bowing or prostrating; the back of the head with a cap or khimar; the face edge turns on each salam.
   - Each figure takes its pose from the same `seqPose` key list as the side view, with its own small lag, so the rows move together exactly like the hall.
   - The imam's words still appear in a bubble (above the imam, or from the speaker).
   - Subtitle: "You are praying in the 3rd row – …"; hover labels are switched off.
3. **When the congregation ends** (dhikr), the view fades back to the side view of the hall.

---

## 16. The 3D Lab

Key **9** opens a test stage of the 3D foundation (not part of the story).

- **Scene:**
  - a plaza (lathe), a cottage with a prism roof, a helix slide
  - a small Ferris wheel with upright gondolas
  - diamond-square terrain with height colours, trees (frustum-culled; the counts are shown)
  - the real-time sun/moon and street lamps
- **Controls:** drag to orbit the camera; point at objects to pick them (ray picking shows their names).
- **Toggle keys:**

| Key | Toggles |
|---|---|
| F | Gouraud ↔ flat shading |
| G | Fog |
| P | Perspective ↔ orthographic projection |
| C | Back-face culling |
| T | Time of day |

---

## 17. User interface, buttons and pop-ups

### 17.1 Corner buttons (`ui.cpp`, drawn in `scenes::drawUI`)

| Button | Place | Action |
|---|---|---|
| Restart (circular arrow) | top left | Back to the title screen; the score is kept. |
| Map | top right | Back to the village hub. Always shown; in the hub a click does nothing. |
| Prizes (gift box, with a count) | left of Map | Opens or closes the prize shelf. |
| Settings (gear) | left of the gift box | Opens Settings: **Woman / Man** (the selected one is green), Close. |

All buttons show their name on hover. No buttons appear on the title screen; any click there starts the film.

### 17.2 Modal pop-ups

- **Modal windows:** Settings, the mosque side pop-up and the prize shelf. While one is open, the scene below gets no clicks.
- **Esc order:** closes the prize shelf, then a pop-up, then the fair's how-to card or booth panel. Then, in a scene: back to the village. In the hub or on the title: **quit**.
- **Toasts:** a dark pop-up with a yellow-and-black stripe at the bottom of the hub ("under construction", congregation messages). It pops in, stays and fades out over 3 s.
- **Congregation banner:** section 15.7.
- **Clock label** at the bottom left: "MODE hh:mm", plus "(TEST)" when a test hour is active.

### 17.3 Text

All text (UI, HUD, labels, logo) is drawn by the project's own font engine (`font.cpp`) with the Fredoka font (UI) and Cinzel Decorative (logo), both SIL OFL. `ui::drawText(x, y, px, colour, text, centred)` maps to `font::draw` with a cap height of 7·px.

---

## 18. Complete controls reference

### Global keys

| Key | Action |
|---|---|
| Esc | Close the shelf or a pop-up / back to the village / quit (in the hub or on the title) |
| Space | Pause / resume the film |
| R | Restart (title screen; score kept) |
| 0 – 5 | Jump to a film phase (0 = title, 1 opening, 2 reveal, 3 journey, 4 garden reveal, 5 living garden) |
| ← / → | Skip the film −2 s / +2 s (in the fair: turn) |
| 9 | 3D Lab |
| T | Cycle the time of day and the prayer times in clock order (test), then back to the real clock |
| J | Start the current prayer's congregation now (demo) |
| = / keypad + | +100 points (test) |
| O | View culling on/off (statistics in the window title) |
| H | Garden statistics HUD on/off |

### Mouse

| Where | Action |
|---|---|
| Title | Click anywhere: start |
| Village hub | Hover: name and status. Click: visit (or a message) |
| Garden | Drag the gardener; click water, windmill; hover butterflies |
| Playground | Click swings, slide, see-saw, pivot; swipe up on see-saw children; drag children, mat, ball |
| Station | Click trains, signals, points, bridge, crossing, entrance; drag trains and passengers |
| Hospital | Outside: drag people onto the building, click the door. Inside: drag patients into rooms, EXIT |
| Fair | Drag to look, tap to use; the VIEW and ? buttons |
| Mosque | Hover people, doors and walls for explanations (during the congregation you join the 3rd row) |
| 3D Lab | Drag to orbit; hover to pick |

### Fair keys

W A S D / arrow keys to walk and turn, Shift to run, V to change the view, Esc to close a card or panel / leave.

---

## 19. Scoring reference

| Event | Points |
|---|---|
| Garden: a flower reaches full bloom / a flower withers | +2 / −5 |
| Hospital: right room / wrong room | +5 / −3 |
| Hospital: sick person admitted / healthy person dragged in | +3 / −2 |
| Hospital: patient released / playground child healed / emergency worsened | +2 / +5 / −1 |
| Playground: your goal / children's goal / a child enjoyed a ride / healed child returns | +10 / +3 / +2 / +5 |
| Playground: a swing push the child survives for 3 s / a swing ride you pushed ends safely | +1 / +3 |
| Playground: mat catches a fall / super slide lands on the mat | +4 / +6 |
| Playground: swing fall (its pending pushes earn nothing) / slide crash or hard ball hit / ball bonk / see-saw bump | −15 / −12 / −6 / −4 |
| Station: departure on time with everyone aboard / late with everyone aboard | +3 / +1 |
| Station: per passenger left behind (max 4) / per passenger who could not get off (max 3) | −1 / −1 |
| Station: you put a passenger on the right train / wrong train | +2 / −2 |
| Station: train brought in early / arrival more than 10 s late | +1 / −1 |
| Fair: buying tickets | −10 per ticket (the fair never gives points; prizes are not points) |
| Start of every game | 100 points, 50 tickets |

---

## 20. Configuration: where to change what

| What | Where |
|---|---|
| Starting points | `game.h`: `START_POINTS = 100` |
| Starting tickets, welcome gift, points per ticket | `fairlogic.h`: `START_TICKETS = 50`, `WELCOME_TICKETS = 3`, `POINTS_PER_TICKET = 10` |
| Fair prices, names, descriptions | `fairlogic.cpp`: `INFO[]` |
| Fair visitor shares, outfit colours | `fair_models.cpp`: `lookFor` (`OUT[]`, `SHARE[]`), `lookForOutfit` |
| Player character colours | `fair_models.cpp`: `lookPlayer` |
| Times of day (hours) | `theme.h`: `EARLY_MORNING_START`, `MIDDAY_START`, `NOON_START`, `EVENING_START`, `NIGHT_START`, `DEEP_NIGHT_START` |
| Time-of-day colours | `theme.cpp`: `paramsFor` |
| Fixed demo time | `theme.h`: `DEMO_HOUR` |
| T-key hours and prayer stops | `theme.cpp`: `cycleOverride` (`STOPS[]`) |
| Congregation start times | `mosque.h`: `JAMAAH_FAJR`, `JAMAAH_DHUHR`, `JAMAAH_ASR`, `JAMAAH_MAGHRIB`, `JAMAAH_ISHA` |
| Congregation lengths | `mosque.cpp`: `congregationLength` (150 s per rak'ah: 5 / 7.5 / 10 min) |
| When the 3rd-row view starts | `mosque.cpp`: `ROW_VIEW_AFTER` (8 s) |
| Safe-push and safe-ride points | `playground_config.h`: `SCORE_SAFE_PUSH`, `SCORE_SAFE_SWING`, `SAFE_PUSH_WINDOW` |
| Prayer windows, rak'ahs, sunnah counts | `mosque.cpp`: `prayerOf` |
| Iqamah, dhikr, dispersal durations | `mosque.cpp`: `IQAMAH`, `DHIKR`, `DISPERSE` |
| Mosque people and their roles | `mosque.cpp`: `MEN[]` (positions, row slots, activities) |
| Place positions, visitability | `world.h`: constants and `PLACES[]` |
| Houses, trees, roads in the village | `village.cpp`: `HOUSES`, `TREES`, `PINES`, `initVillage` |
| Film timing | `animation.h`: `timeline::` constants |
| Crowds by hour | `fairlogic.cpp`: `villageCrowd`, `fairCrowd` |
| Hospital name and rules | `hospital_config.h` |
| Playground name and physics | `playground_config.h` |
| Station name, timetable, kinematics, scores | `station_config.h` |
| Garden rules | `gardensim.cpp` (tunables at the top) |

Names (hospital, station, playground) are drawn with the built-in font: letters, digits and `. , : - + / % ! ? ( ) = < > ' #`.

---

## 21. Rendering foundation

### 21.1 2D (`gfx.h`)

- **Shapes:** `rect`, `rectV` (vertical gradient), `tri`, `quad`, `ellipse`, `circle`, `ring`, `thickLine`, `glow` (additive radial), and `vGradient` (multi-stop sky).
- **Ready-made scenery:** ridges (`makeRidge`, `makePeakRidge`, `drawRidge`, snow, rock streaks, ridge lights), trees (`drawPine`, `drawRoundTree`, `drawBush`), `drawFence`, `drawCloud`, `drawBird`.
- **Tint:** `paint()` multiplies every colour by `tintColor` (set per frame by the theme). The sky and UI turn it off with `useTint = false`. `alphaMul` fades whole objects.
- **Camera:** `pushCamera` / `popCamera` / `toScreenX/Y` set up the layer transform. `visible()` does view culling, counting drawn and skipped objects (the O key toggles it).

### 21.2 3D (`gfx3d.h/.cpp`)

- **Frame:** `begin(camera)` loads the project's own perspective or orthographic matrix and lookAt view, turns on the z-buffer, back-face culling, lighting and normalisation, and builds the frustum. `end()` restores 2D.
- **Picking and labels:** `mouseRay` (unprojection), `project` (3D → 2D).
- **Light:** `sunFromClock` / `applySun` (GL_LIGHT0, directional), `pointLight` (1..7, attenuation), `spotLight`, `material` (specular and shininess), `emissive`, `skyHorizon` / `skyTop`.
- **Fog:** `fogLinear`, `fogExp2`, `fogOff`.
- **Meshes:** `Mesh` (positions, normals, optional colours and UVs, CCW indexed triangles, `computeNormals`, display-list `compile`). Builders: `meshBox`, `meshLathe(profile)`, `meshSphere`, `meshTorus`, `meshTerrain(heights, colour function)`.
- **Cached unit shapes:** `box`, `cylinder`, `cone`, `sphere`, `torus`, `beam` (cylinder between two points via Rodrigues rotation).
- **Textures:** `makeTexture(w, h, texel function)` with mipmaps and trilinear filtering; `texturedGround` (tessellated, so Gouraud lighting shows); `billboard` (camera-facing, from the view matrix rows).
- **Shadows:** `shadowsBegin` / `shadowsEnd` / `inShadowPass` for planar stencil shadows.

### 21.3 Fonts (`font.cpp`)

1. **Offline:** `tools/gen_fontdata.py` stores the glyph outlines (move / line / quadratic Bézier) in `fontdata.h`.
2. **Flattening:** Bézier contours are flattened by adaptive de Casteljau subdivision.
3. **Filling:** a scan-line fill with an edge table and active edge table, using the non-zero winding rule (so holes in "o", "e" and "a" work).
4. **Anti-aliasing:** 4 sub-scanlines plus exact horizontal span coverage.
5. **Texture:** glyphs are shelf-packed into one atlas, and software mipmaps are made with a 2×2 box filter.
6. **Logo:** dilation, separable box blur and a bevel mask, then easeOutBack per letter and an additive sweep.

---

## 22. Computer-graphics algorithms catalogue

This is the complete list, grouped as a computer-graphics course would group it. "Where" names the function or file.

### 22.1 2D transformations and viewing

| Algorithm | Where |
|---|---|
| 2D homogeneous matrices (`Mat3`: translate, scale, rotate, compose, inverse) | `cgmath.h` |
| Reflection about a line `T·S(1,−1)·T⁻¹`; skew reflection `y' = 2(ax+b) − y` | `garden.cpp` (pond and bridge reflections) |
| Layered parallax camera `Z^f·(p − f·C)`; zoom-to-point `C = (T − S/Z^f)/f` | `mountain.cpp` |
| Mountains parting (eased translation) | `mountain.cpp` |
| Elevated aerial pseudo-perspective `s(y) = 0.62 − 0.80y` | `world.h`, `village.cpp` |
| Projected rotation (gate `w·cos θ`, page turn `cos` width) | `garden.cpp`, `mosque.cpp` (`drawRehal`) |
| Hierarchical transforms (matrix stack) | windmill, butterflies, gardener, swings, see-saw, Ferris gondolas |
| Bilinear wall mapping (u, v) → side wall in perspective | `mosque.cpp` (`wallMap`) |
| Perspective depth scale + painter's order for the halls | `mosque.cpp` |
| Sun and moon arc from the clock | `mountain.cpp` (`sunPos`) |
| Inverse layer transform for picking | `mountain.cpp`, `scenes.cpp` |

### 22.2 Curves, animation, kinematics

| Algorithm | Where |
|---|---|
| Kochanek–Bartels (TCB) Hermite spline in log-zoom space | `mountain.cpp`, `cgmath.h` |
| Quadratic / cubic Bézier | logo flourishes, score tokens, water ribbons, stream |
| Catmull–Rom splines | village roads, garden path, `cg::catmullRom3` |
| Arc-length re-parameterisation | waterfalls, shore stones, `Path3` |
| Smoothstep / smootherstep / easeOutBack easing | `animation.cpp`, `font.cpp`, salah blending |
| **2D forward kinematics skeletons** (joint angles → joint positions) | `mosque.cpp` (`drawPerson`) |
| **Keyframe animation with angle blending and per-follower lag** | `mosque.cpp` (`seqPose`) |
| **Second viewpoint of the same animation** (back view of each skeleton pose, rows scaled by depth) with an **alpha cross-fade** between the two views | `mosque.cpp` (`drawRowView`, `drawFromBehind`, `rowBlend_`) |
| **Procedurally built key lists** (rak'ah structure) **fitted to a duration** | `mosque.cpp` (`buildSalah`, `fitSalah`) |
| Walking stride animation (legs swing apart) | `mosque.cpp`, fair villagers |
| Two clocks (film + ambient) | `animation.cpp` |
| Frame-time smoothing (EMA) | `main.cpp` |

### 22.3 Procedural modelling

| Algorithm | Where |
|---|---|
| 1D midpoint displacement (fractal ridges) | `cg::midpointDisplacement`, `mountain.cpp` |
| Value noise + fBm | `cgmath.h`, `mountain.cpp` |
| Diamond-square fractal terrain (2D) | `cg::diamondSquare`; fair hills, Lab |
| Integer hash for deterministic placement | `cg::hashU` everywhere |
| **Onion-dome profile** `r(u) = R(1 + 0.25 sin(1.1πu))·cos(π/2·u^1.5)` | `village.cpp` (`onionDome`) |
| Pointed (Islamic) arch from two circular arcs | `mosque.cpp` (`archPath`) |
| Surfaces of revolution (lathe), torus, helix ribbon, prisms, boxes | `gfx3d.cpp`, `fair_models.cpp` |
| Characters from lathe meshes + scaled spheres, tori, cylinders | `fair_models.cpp` |
| Procedural textures (paving, grass, wood) | `fair_models.cpp`, `g3d::makeTexture` |

### 22.4 Rasterisation, text, clipping, visibility

| Algorithm | Where |
|---|---|
| Adaptive de Casteljau flattening; scan-line fill (ET/AET, non-zero winding); 4× sub-scanline AA; atlas packing; software mipmaps | `font.cpp` |
| Morphological dilation, separable box blur, bevel mask | `font.cpp` (logo) |
| Sutherland–Hodgman polygon clipping | `cg::clipPolygonSH`, sun shafts |
| Cohen–Sutherland line clipping | `cg::clipLineCS`, station route lines |
| Point in polygon (ray casting) | hospital silhouette, garden lake |
| Nearest point on a polyline | gardener out of the lake |
| Star-shaped polygon fill (triangle fan) | garden lake |
| Stencil masking (2D reflections only inside the water) | `garden.cpp` |
| Painter's algorithm | village, hospital, playground, station, mosque |
| View culling (circle vs view) | `gfx.h` (`visible`) |
| Display lists | mountains, plateau, garden scenery, 3D meshes |

### 22.5 3D pipeline

| Algorithm | Where |
|---|---|
| 4×4 homogeneous matrices, Rodrigues rotation, general inverse | `cgmath3d.h` |
| lookAt viewing transform; perspective and orthographic projection; perspective divide; viewport (prize shelf) | `cgmath3d.h`, `gfx3d.cpp`, `fair3d.cpp` |
| Four camera models (first person, behind, angled, top) + ride cameras attached through the ride transforms | `fair3d.cpp` |
| Z-buffer, back-face culling, frustum culling (Gribb–Hartmann), LOD, clip plane, transparency without depth writes | `gfx3d.cpp`, `fair_models.cpp`, `fair3d.cpp` |
| Phong model, Gouraud vs flat, directional sun from the clock, point lights with attenuation (nearest 6), spotlights, emission | `gfx3d.cpp` |
| Animated normals (fountain), height-field normals (central differences) | `fair_models.cpp`, `gfx3d.cpp` |
| Fog (linear, exp²) as depth cueing | `gfx3d.cpp` |
| Planar projected shadows `S = (P·L)I − LPᵀ` with stencil | `cg::planarShadow`, `g3d::shadowsBegin` |
| Planar mirror reflections with stencil, reflection matrix `I − 2nnᵀ`, non-uniform mirror scaling, winding flip | `fair3d.cpp` (`drawMirrors`) |
| Texture mapping with UVs, repeat, modulate, mipmaps, trilinear filtering | `gfx3d.cpp` |
| Billboards | lamp halos |
| Ray picking (unprojection), ray–sphere, ray–plane, ray–box | `cgmath3d.h`, fair, Lab |

### 22.6 Particles, physics and effects

| Algorithm | Where |
|---|---|
| Stateless analytic particles (spray, splash, **2D fireworks with vertical and horizontal blooms**) | `mountain.cpp`, `garden.cpp`, `village.cpp` |
| 3D fountain particle system (Euler, gravity, lifetime, surface collision, motion-blur streaks) | `fair_models.cpp` |
| 3D fireworks: **spherical high shells and flat horizontal rings**, gravity, drag, additive points, bounded to the fairground | `fair3d.cpp` (`updateSparks`) |
| Additive blending glows, gradient fills, time-of-day colour grading, stars and Milky Way | `gfx.h`, `theme.cpp` |
| Projectile motion and launch velocity `v = (target − p₀)/T − ½gT`; swept segment–sphere | `fairlogic.cpp` |
| Conical pendulum `tan θ = ω²r/g` (fixed-point iteration) | `cg::conicalAngle` |
| Pendulum, lever law, inclined plane, bounces, circle–capsule collision | `playgroundsim.cpp` |
| Train kinematics `v² = 2ad`, interlocked dragging | `stationsim.cpp` |
| Reynolds steering (flee, seek, arrival) | butterflies, fair crowd (seek + separation) |

---

## 23. Simulation and game-logic algorithms

| Algorithm | Where |
|---|---|
| Finite state machines | gardener, children, trains, signals, ambulances, patients, **mosque prayer timeline**, fair modes |
| A* on a waypoint graph | `pathfind.h`, gardener |
| Dijkstra with a binary heap | station walkways |
| Earliest-Deadline-First scheduling (min-heap) | gardener rows |
| Max-priority queue with ageing | hospital triage |
| Greedy interval partitioning | station platforms |
| FIFO queues, round-robin quantum, shortest expected wait (load balancing) | playground rides, station doors |
| Poisson arrivals (exponential gaps) | station passengers |
| Roulette-wheel (fitness-proportionate) selection | butterfly waypoints |
| Seeded controlled randomness | ambulances, timetable, crowds |
| Weighted random outfit selection (cumulative shares) | `fair_models.cpp` (`lookFor`) |
| Crowd functions by hour | `fairlogic.cpp` |
| A schedule of fixed-time events on a moving clock, with a global lock | `mosque.cpp` (`currentTimeline`, `jamaahNow`), `scenes.cpp` |

---

## 24. Tests

Built with `-DBUILD_TESTS=ON`. They are headless and link only the simulation files (plus `theme`, `ui` and `font` for the garden). Each prints a section per topic and a final verdict.

| Test | Sections (main checks) |
|---|---|
| `garden_sim_test` | Full gardener cycle through every state; idle periods inside; refills at the pond; dropping on the door stone / house / lake / bridge; pressing the wall vs the roof; bridge route and far-bank watering; gate; windmill gust. Runs at a fixed midday (11:00). |
| `playground_sim_test` | Pendulum period ≈ 2π√(L/G), energy-based amplitude, falls above 65°, mat saves, slide `a = G(sin α − μ cos α)`, waxed slide crash, ball apex `v²/2g` and `e²` bounce decay, lever-law seat, see-saw slam, injured child → hospital queue → healed → returns, scoring. |
| `station_sim_test` | Interval partitioning, CONFIRM_AHEAD, block interlocking, exact stopping distance, Dijkstra paths and re-routing on closures, boarding and capacity, HOLD / DEPART NOW, dragging stopped by red signals and the train ahead, scoring. |
| `hospital_sim_test` | Priority with ageing, room rules and scores, ER cooldown, auto-triage after 30 s, worsening, ambulance FSM, admission threshold, Total = sum of scene scores. |
| `math3d_test` | `Mat4` inverse, lookAt, projection near/far mapping, frustum culling, picking rays, planar shadow, diamond-square. |
| `fair_test` | Welcome tickets once, buying with points (never below zero), prices, payments, prizes, launch velocity hits the target, swept segment–sphere, conical pendulum, Catmull–Rom arc length, plane reflection. |

---

## 25. Screenshot / test mode (command line)

`EnchantedWorld --shot <seconds> <file.ppm> [options]` renders **one frame** and exits (used to check the visuals without playing).

| Option | Meaning |
|---|---|
| `--shot S file.ppm` | Seek the film to S seconds and save a PPM. `S = -1` gives the title with the logo fully shown. |
| `--hour H` | Fixed time of day (also works in normal play). |
| `--scene NAME` | `garden`, `playground`, `station`, `hospital`, `inside`, `lab3d`, `fair`, `mosque`, `mosquew` (women's hall) |
| `--hub` | Open the village hub. |
| `--simulate S` | Run the simulations (and the prayer clock) for S seconds first. |
| `--click X Y` | Simulate one click at world (X, Y); `--repeat N` clicks N times 0.5 s apart; `--after S` runs S seconds after the click. |
| `--cursor X Y` | Place the cursor (hover tests). |
| `--key FGPC` | Press Lab keys. |
| `--fair "SPEC"` | Fair test setup, space-separated tokens (below). |

**`--fair` tokens:**

| Token | Effect |
|---|---|
| `walk:x,z,yaw` | Place the player |
| `pitch:deg` | Look up or down |
| `tickets:n` | Buy up to n tickets |
| `ride:ferris\|carousel\|helter\|chairs\|circus:t` | Be on a ride at time t |
| `game:darts\|coconut\|ring\|duck` | Stand at a game |
| `booth` | Open the booth panel |
| `help` | Open the how-to card |
| `nohelp` | Close the how-to card |
| `notickets` | Spend all tickets |
| `woman` / `man` | Set the gender |
| `view:n` | 0 first person, 1 behind, 2 angled, 3 top |
| `lineup` | One villager of every outfit in a row |
| `mirrors` | Inside the hall of mirrors |
| `prizes` | Get every prize |
| `inv` | Open the shelf |
| `eat` | Hold cotton candy and a balloon |
| `sim:s` | Simulate s seconds |

**Examples:**

```bash
./EnchantedWorld --shot 0 hub.ppm --hour 13.52 --hub --click 0 -0.05     # hub during Dhuhr, click on the fair
./EnchantedWorld --shot 0 m.ppm --hour 13.52 --scene mosque --simulate 230   # men's hall, dhikr after Dhuhr
./EnchantedWorld --shot 0 f.ppm --hour 11 --scene fair --fair "view:1 walk:0,30,0"
```

---

## 26. How to extend the project

### 26.1 Make an "under construction" place visitable

1. Write the scene: a `namespace x` with `update(dt, input)`, `draw(t)` and `drawOverlay()` (copy `mosque.h` as a template). Put rules in a separate sim file if you want tests.
2. Add the `.cpp` to `CMakeLists.txt` (then run `cmake -S . -B build` again).
3. Add a value to `SceneId` (`scenes.h`) and a name in `scenes::name`.
4. In `scenes.cpp`: route `hubClick` (place kind → scene), `updateLocation` and `drawLocation`, and the overlay in `drawUI`.
5. In `world.h`: set the place's `visitable` to `true`.
6. Optional: a `--scene` name in `main.cpp` for screenshots.

### 26.2 Other common changes

- **Add a building or house:** `village.cpp`. Add a draw function and an `add(y, …)` call in `drawVillageLive` (painter's order by y). Houses are `HOUSES[]` entries `{x, y, style}`.
- **Add a fair attraction:**
  1. Add a value to `fair::Attr` and an `INFO[]` row (`fairlogic`).
  2. Add a model in `fair_models.cpp`.
  3. Add a pick spot in `fair3d.cpp` (`spots`) and the behaviour in `use()`.
  4. Add obstacles in `fair_models.cpp` (`circles()` / `boxes()`).
- **Add an outfit:**
  1. Add a value to `Outfit` **before** `KidBoy` (the test line-up treats everything from `KidBoy` on as children).
  2. Add a case in `isMan`, colours in `lookForOutfit`, the body choice and details in `drawVillager`, and its share in `lookFor` (and raise the loop bound `k < N`, where N = number of entries − 1).
- **Change prayer times or lengths:** `mosque.h` (`JAMAAH_*`) and `mosque.cpp` (`congregationLength`, `prayerOf`).
- **Add a time-of-day mode:**
  1. In `theme.h`, add a `Mode` value and its start constant.
  2. In `theme.cpp`, update `modeForHour`, `paramsFor`, `modeName` and the `cycleOverride` hours.
  3. Update every `switch (theme::mode())` (the garden's `thirstMul`).
- **Add a score event:** call `game::add(game::Where::X, delta, "text")` (or `addAt` for a flying token). Put the value in the scene's config header.

### 26.3 Coding conventions

- Simulation code has no OpenGL; drawing code reads simulation state only.
- All tunable numbers sit in config headers or at the top of files, with comments.
- Colours go through `gfx::setColor` / `paint` (tinted). UI overlays set `gfx::useTint = false`.
- 3D code goes between `g3d::begin` and `g3d::end`.
- The repository keeps **CRLF** line endings on Windows.

---

## 27. Known limitations and housekeeping notes

1. **`CG_ALGORITHMS.md`** is the algorithm-to-code map for the report; section 22 of this document is the same catalogue in short form.
2. **Old comments:**
   - The header comment of `main.cpp` still says "Enchanted Garden" and "T: cycle day/afternoon/evening/night"; there are six modes.
   - The window title also says "Enchanted Garden".
3. **Stray CMake files in the project root:** `CMakeCache.txt`, `CMakeFiles/`, `build.ninja` and `cmake_install.cmake` come from once running CMake in the source folder. They are no longer in Git and `.gitignore` ignores them, but they can still sit on disk. Delete them from the project root (not from `build/`) and always build into `build/`.
4. **Prayer times are fixed** (`JAMAAH_*`), not astronomical. Prayer windows are simplified game windows (for example Dhuhr 09:00–15:30). Asr has no sunnah in this model; witr after Isha is not shown separately.
5. **The prayer clock and the theme clock** are the same with the real clock. With a fixed test hour, the theme stays fixed (the look does not change), while the prayer clock and the clock label move on.
6. **Women's prayer hall:** the women follow the imam through the speaker; there is no imam figure in their hall (by design).
7. **The fair** keeps its full state (crowd, rides) running only while you are in it; the village's 2D fair is a separate drawing.
8. **The fair's 3D crowd** disappears instantly when a congregation starts while you are in the fair (no walking-out animation).
9. **`villageMap()` and `drawPlaceVignette()`** in `village.cpp` are left over from an earlier world-map screen. Nothing calls them in the current navigation (the village itself is the map).
10. **The score and all progress** last for one session; nothing is saved to disk.
11. **The 3rd-row view** is a 2D projection drawn in code (back views of the same skeleton poses), not a second 3D scene.

---

## 28. Glossary

| Term | Meaning |
|---|---|
| Waqt | The time window of one of the five daily prayers. |
| Jama'ah | The congregation: praying together behind an imam. |
| Iqamah | The call that the congregational prayer is starting ("Qad qamatis-salah"). |
| Fard | The obligatory prayer of a waqt. |
| Sunnah | Voluntary prayers the Prophet regularly prayed, before or after the fard. |
| Nafl | Other voluntary prayers. |
| Tahajjud | The voluntary night prayer. |
| Rak'ah | One unit of prayer: standing, bowing, two prostrations. |
| Qiyam | Standing (with recitation). |
| Ruku | Bowing. |
| Sujood | Prostration. |
| Jalsa | Sitting between the two prostrations. |
| Tashahhud | Sitting with the testimony, index finger raised. |
| Salam | The closing greeting, to the right and then the left. |
| Qibla | The direction of prayer (toward Makkah; from Bangladesh, west). |
| Mihrab | The niche in the qibla wall. |
| Minbar | The pulpit with steps. |
| Saff | A row of worshippers. |
| Dhikr | Remembrance of Allah (SubhanAllah, Alhamdulillah, Allahu Akbar). |
| Tasbih | Prayer beads. |
| Rehal | A folding wooden Quran stand. |
| Panjabi | Bangladeshi men's long shirt. |
| Lungi | Bangladeshi men's wrapped sarong (often checked). |
| Gamchha | Red-and-white checked cotton towel. |
| Sari | Bangladeshi women's draped garment; the anchal (pallu) is its decorated end, often over the head. |
| Shalwar kameez | Trousers and tunic; dupatta = long scarf. |
| Sindhi cap / karakul | Pakistani men's caps. |
| Thobe | Arab men's long robe; ghutra = head cloth; agal = black cord. |
| Abaya | Long black cloak; niqab = face veil. |
| Dishdasha / kumma | Omani robe / embroidered cap. |
| Keffiyeh | Checked Palestinian headscarf. |
| Tatreez | Palestinian cross-stitch embroidery. |
