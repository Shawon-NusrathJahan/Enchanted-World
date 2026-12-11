# Enchanted World

CSE-4742 Computer Graphics Lab project: an interactive 2D + 3D animation and mini-game set in an enchanted village.
It is written in C++17 with OpenGL 2.1 (immediate mode), GLFW and GLEW. Every matrix, projection, curve, fractal, rasteriser, light, texture, shadow, reflection and font glyph is computed by the project's own code. It uses no GLU, GLM, image loader or font loader.

> Full technical reference: **`PROJECT_DOCUMENTATION.md`**. Algorithm-to-code map for the report: **`CG_ALGORITHMS.md`**.

---

## What you see

1. **Title and opening film:** an animated "Enchanted World" logo waits for your click. The camera then flies past fractal mountain peaks. The two great ranges part, and a busy village on a plateau appears, seen from above.
2. **The village is the map:** the film stops there. The view looks **north** (east right, west left; a compass shows it). The sun rises on the right and sets on the left. Hover a place to see its name; click it to go there.
   - **Left:** the pond and waterfall, the river, the garden cottage, the school and library, the windmill.
   - **Centre:** the big village fair with its Ferris wheel, carousel, chair swing, helter-skelter, circus tent, band stage and stalls. Lights come on and fireworks go off at night.
   - **Right:** the mosque, the marketplace, the clock tower (real time, with a bell that swings on the hour), the post office, the station with its train, the hospital, the police station, the detective agency and the fire station.
   - **Bottom right:** tulip fields.
3. **Places you can visit:**

| Place | What you do |
|---|---|
| **The Garden** | A gardener waters the flowers by himself. You can carry him (into the house, out, onto the bridge, even into the lake), scare the butterflies, ripple the water and spin the windmill. |
| **Playground** | Push swings, rock the see-saw, wax the slide, throw the ball and drag the safety mat. Real physics: pendulum, lever law, inclined plane, bounces. Falls hurt children, and hurt children go to the hospital. |
| **Railway Station** | Dispatch trains (DEPART NOW / HOLD), drag trains and passengers, and set signals, points, the footbridge and the level crossing. |
| **Hospital** | Outside: spot sick people and send them in. Inside: drag patients to Emergency or Consultation. Ambulances bring emergencies and injured playground children. |
| **Village Fair (3D)** | Walk through the fair as a villager. Buy tickets, ride the Ferris wheel, carousel, helter-skelter and chair swing, see the circus and the hall of mirrors, play darts, coconut shy, ring toss and the duck pond, win prizes, eat and carry a balloon. |
| **Mosque** | A men's hall and a women's hall side by side, with separate entrances, that cannot see each other. Congregational prayer happens at fixed times with the correct rak'ahs. Before and after it, people pray sunnah and nafl, read the Quran and do dhikr. |

The other buildings are drawn in full but show "under construction" when clicked.

4. **One shared score:** every place adds or removes points from the same **Total**, and fair tickets are bought with it. A new game starts with **100 points and 50 tickets**.
5. **Real time:** six times of day follow the computer clock (early morning, midday, noon, evening, night and deep night with a sky full of stars). Crowds follow the hour too: the streets are empty from 22:00 to 05:00, and the fair is empty from 02:00 to 05:00.
6. **Prayer times lock the village:** at each prayer's congregation time (Fajr 05:30, Dhuhr 13:30, Asr 16:30, Maghrib 17:45, Isha 20:00) the whole village goes to the mosque. The length follows the rak'ahs (2.5 min each): **5 min** for Fajr, **7.5 min** for Maghrib and **10 min** for Dhuhr, Asr and Isha. Meanwhile:
   - only the mosque can be visited, and a banner counts down;
   - **nobody is outside**: no walkers, cart, school or playground children, fair visitors, band, detective or postman; the fair rides stand still and empty;
   - two extra rows pray outside the men's hall, in time with the imam.

   The moment the congregation ends, everything unlocks.
7. **Your character:** a **woman by default**, in a long pink gown and pink hijab. Change to a man any time with the **Settings** (gear) button. The fair's visitors are Muslims from many places, mostly Bangladeshi, plus Pakistani, Arab, Palestinian, Omani and Western. Each group is dressed recognisably, and many children wave little Bangladesh flags.

---

## Build (Windows, MSYS2 UCRT64)

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,glfw,glew}
cmake -S . -B build
cmake --build build
./build/EnchantedWorld.exe
```

- After changing code, only `cmake --build build` is needed.
- Run `cmake -S . -B build` again when a source file is added or removed.
- Delete `build/` only if CMake says the cache belongs to another folder or the build is broken.
- Always build into `build/`. Never run `cmake .` in the project folder.
- If the build stops with `cc1plus.exe: out of memory`, the PC ran out of RAM while compiling several files at once. Close other programs and build with fewer jobs: `cmake --build build -j 2` (or `-j 1`).

### Tests (headless, no window)

```bash
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build
cd build
./garden_sim_test ; ./playground_sim_test ; ./station_sim_test ; ./hospital_sim_test ; ./math3d_test ; ./fair_test
```

---

## Demonstrating a time of day

The real clock is the default. Three ways to show another time:

| Method | How | Rebuild? |
|---|---|---|
| Command line | `./build/EnchantedWorld.exe --hour 21.5` (back to the real clock: run without `--hour`) | No |
| **T** key | Steps in clock order: deep night → **Fajr** → early morning → midday → **Dhuhr** → noon → **Asr** → evening → **Maghrib** → **Isha** → night → real clock. Each prayer stop lands 12 s before that congregation, so it starts almost at once. | No |
| Hard-coded | `src/theme.h`: `DEMO_HOUR = -1.0f` → set an hour (back: `-1`) | `cmake --build build` |

Useful hours: `7`, `11`, `14`, `17.5`, `21.5`, `2`. With a fixed hour the clock label shows **(TEST)**, and the game clock keeps moving forward from that hour, so prayer times still come.

- **T** (prayer stops) or **J** (starts the current prayer's congregation immediately) are the quickest ways to demonstrate the prayer lock.
- To see Dhuhr start by itself from the command line, run `--hour 13.48` and wait about a minute.

---

## Controls

| Where | What you can do |
|---|---|
| Title | **Click** anywhere to start the film. |
| Village hub | Hover a place for its name and status. **Click** to visit; places not built yet show "under construction". During a congregation only the mosque opens. |
| Anywhere | **Restart** (top left): title screen, score kept. **Map** (top right, always shown; in the village it does nothing): back to the village. **Prizes** (gift box): your prize shelf. **Settings** (gear): woman / man. **Esc**: close a pop-up, otherwise back to the village (in the village or on the title it quits). |
| Garden | **Drag the gardener:** drop him on the first stepping stone at the gate and he goes into the house; drop him on the house and he stays outside; press the house wall while he is inside and he comes out into your hand; drop him in the lake and he wades ashore; drop him on the bridge and he stands on it. He crosses the bridge to water the far bank; the gate opens as he passes. Hover butterflies (they flee), click the water (ripples) or the windmill (gust). **H**: statistics. |
| Playground | **Click a swing** to push it: a push the child survives for 3 s earns +1, and a ride you pushed that ends safely earns +3; push too hard (3 quick pushes) and the child falls (−15). **Click a child at the top of the slide:** they slip off. **Swipe up** on a see-saw child: they are flung off (a click pushes that end down). Click the see-saw pivot to toggle balanced seating. Click the slide to wax it. Drag the **mat** under the swing or slide. Drag the **ball** to throw it (the dotted line shows the path). Drag children onto rides; let go of a child high in the air and they drop. |
| Train station | Click a train: **DEPART NOW / HOLD +10 s** (any time, also while boarding). Drag a train along its track (the train ahead and red signals still stop it). Drag a passenger onto the right train (+) or the wrong one (−). Click signals, points, bridge, crossing and entrance. The board shows ON TIME / LATE / EARLY / HELD / PLAT CHANGE; a banner announces every timetable change. |
| Hospital | Outside: drag a person who looks unwell onto the building; click the door to go in. Inside: drag patients to **Emergency** (bleeding, broken bones, surgery) or **Consultation** (fever, cough, check-up); **EXIT** goes back out. Healed children return to the playground. |
| Village Fair (3D) | **W/S** or **↑/↓** walk, **←/→** turn, **A/D** step sideways, **Shift** run. **Drag** on an empty spot to look around; **tap** a stall or ride to use it. **V** / **VIEW**: first person, behind me (you see yourself), angled, top view. **?** (bottom right): how to enjoy the fair. With no tickets a yellow arrow leads to the **ticket booth**; click its window for a full explanation of tickets and Buy 1 / 5 / 10. |
| Mosque | Choose the **men's** or **women's** hall (your character switches to match). Point at anyone to see what they are doing, or at the door and the wall to learn about the separate halls. Enter during a congregation and you join it: after 8 s of the whole hall, your view moves into the **3rd row**. |
| 3D Lab (key **9**) | Drag to orbit, point at objects (ray picking). **F** flat/Gouraud, **G** fog, **P** perspective/orthographic, **C** back-face culling. |

**Other keys:** **Space** pause, **R** restart, **0–5** film stages, **←/→** skip ±2 s (outside the fair), **T** time of day, **J** start the congregation, **=** +100 points (test), **O** view culling statistics.

---

## The fair

| Attraction | Tickets | |
|---|---|---|
| Ferris Wheel | 4 | One full turn; you sit in a gondola. |
| Chair Swing | 3 | You fly out wider as it speeds up. |
| Carousel | 2 | A painted horse. |
| Helter-Skelter | 2 | Climb, then slide down the spiral, faster and faster. |
| Circus Show | 3 | Juggler, trapeze and clown under spotlights. |
| Hall of Mirrors | 2 | A plain, a tall and a wide mirror; you see yourself. |
| Balloon Darts / Coconut Shy / Ring Toss | 2 | 3 throws; win a Teddy Bear / Plush Bunny / Star Wand. |
| Duck Pond | 1 | Every duck wins (Rubber Duck, Goldfish, Pinwheel). |
| Cotton candy, ice cream, popcorn, tea, mango juice, balloons | 1 | Held in front of you; click to take a bite. |

10 points of your Total = 1 ticket. You can only buy what your Total covers, so it never goes below zero. Fireworks go off from 19:00 to 01:00: round shells high in the sky and flat rings low over the fair, always inside the fairground.

---

## The mosque

| Prayer | Congregation | Rak'ahs (fard) | Length | Sunnah |
|---|---|---|---|---|
| Fajr | 05:30 | 2 | 5 min | 2 before |
| Dhuhr | 13:30 | 4 | 10 min | 4 before, 2 after |
| Asr | 16:30 | 4 | 10 min | – |
| Maghrib | 17:45 | 3 | 7.5 min | 2 after |
| Isha | 20:00 | 4 | 10 min | 2 after |
| Late night | – | – | – | Tahajjud alone |

**The order of events:**
1. Iqamah: everyone stops and walks into rows.
2. The full prayer, never random: every rak'ah with its standing, bowing, rising and two prostrations, the first tashahhud after rak'ah 2 in 3- and 4-rak'ah prayers, then the final tashahhud (twice as long as the first) and the salam to the right and left. Standing is the longest position (it holds the recitation). Nobody prays sunnah or reads the Quran during it.
3. Dhikr together.
4. Some people leave through the door; the others stay for the sunnah, nafl (2 or 4 rak'ahs, different for each person) and Quran reading.

**Joining the congregation:** if you enter during the prayer, you first see the whole hall from the side for 8 seconds. Then the view fades into your place in the **3rd row**: two rows of worshippers in front of you, seen from behind and praying in time with the imam, and the qibla wall ahead (the mihrab and minbar for men; the tiled panel and the speaker for women). When the prayer ends, the view fades back to the hall.

**Between prayers:** Quran reading, a teacher with a child, tasbih and nafl.

**The halls:** the men's hall has the mihrab and minbar. The women's hall is behind a solid wall with its own door; the imam is heard through a speaker. In the village the building clearly shows the two halls: the dividing wall with the minaret on it, separate forecourts, the men's door on the west and the women's door on the east behind a privacy screen, and onion domes.

---

## Scoring (values in the `*_config.h` files)

The HUD shows the gold **Total** (everything, everywhere) and the **scene score** (only this place). The flying "+N" tokens land on the scene score.

| Event | Points |
|---|---|
| Garden: flower in full bloom / flower withered | +2 / −5 |
| Hospital: right room / wrong room | +5 / −3 |
| Hospital: sick person admitted / healthy person dragged in | +3 / −2 |
| Hospital: patient healed / playground child healed / patient worsened | +2 / +5 / −1 |
| Playground: your goal / children's goal / happy ride / healed child returns | +10 / +3 / +2 / +5 |
| Playground: swing push the child survives (3 s) / swing ride you pushed ends safely | +1 / +3 |
| Playground: mat catches a fall / super slide lands on the mat | +4 / +6 |
| Playground: swing fall (pushes that caused it earn nothing) / slide crash or hard ball hit / ball bonk / see-saw bump | −15 / −12 / −6 / −4 |
| Station: departure on time, everyone aboard / late, everyone aboard | +3 / +1 |
| Station: per passenger left behind / per passenger who could not get off | −1 (max 4) / −1 (max 3) |
| Station: passenger put on right train / wrong train | +2 / −2 |
| Station: early arrival / arrival more than 10 s late | +1 / −1 |
| Fair: buying tickets | −10 per ticket (the fair never gives points) |

Score, progress and consequences stay through scene changes and restarts. They reset only when the program is closed.

---

## Project layout

```
src/main.cpp            window, input, main loop, screenshot mode
src/animation.*         film clock and phases            src/scenes.*        scenes, hub clicks, Settings, pop-ups, lock
src/world.h             the one shared world layout      src/theme.*         six times of day from the device clock
src/mountain.cpp        title + opening film             src/village.cpp     the 2D village (hub)
src/garden*.cpp         garden scene + simulation        src/playground*.cpp playground scene + physics
src/station*.cpp        station scene + simulation       src/hospital*.cpp   hospital scenes + simulation
src/fair3d.cpp          the 3D fair (play)               src/fair_models.cpp 3D models and villagers
src/fairlogic.*         fair rules (no OpenGL, tested)   src/mosque.*        mosque scene, prayer timeline, village lock
src/lab3d.*             3D Lab test stage (key 9)        src/game*.*         shared score, HUD, event feed
src/gfx.h / gfx3d.*     2D helpers / 3D renderer         src/cgmath.h / cgmath3d.h   2D / 3D graphics maths
src/font.* fontdata.h   own font rasteriser + logo       src/ui.*            mouse, text, corner buttons
src/*_config.h          names and tunable numbers        src/pathfind.h      A* on a waypoint graph
tests/                  6 headless tests                 tools/gen_fontdata.py   font outlines -> fontdata.h
assets/fonts/           font licences (SIL OFL)          CG_ALGORITHMS.md / PROJECT_DOCUMENTATION.md
```

## Screenshot mode (for the report)

```bash
./build/EnchantedWorld.exe --shot 40 out.ppm --hour 12 --scene station --simulate 10
```

- `--scene`: `garden`, `playground`, `station`, `hospital`, `inside`, `lab3d`, `fair`, `mosque` or `mosquew` (women's hall).
- `--hub` opens the village and `--click X Y` clicks a world position.
- `--shot -1` renders the title screen.
- Fair views: `--fair "walk:0,30,0"`, `--fair "ride:ferris:15"`, `--fair "game:darts"`, `--fair "mirrors"`, `--fair "prizes inv"`, `--fair "lineup"`, `--fair "view:1 man"`.

Full option list: `PROJECT_DOCUMENTATION.md`, section 25.

## Credits

Fonts: Cinzel Decorative and Fredoka, SIL Open Font License (`assets/fonts`). All other art is drawn in code.