# Enchanted World — Computer-Graphics Algorithms

CSE-4742 Computer Graphics Lab · C++17 · OpenGL 2.1 (immediate mode) · GLFW + GLEW

This file maps every computer-graphics algorithm in the project to the code that uses it: **what** it is, **where** it is, and **why** it is there.
Use it as the source for the report.

- **Part A – 2D** (sections 1–8): the title and opening film, the 2D village hub, the garden, playground, station, hospital and mosque. Reusable 2D maths is in `src/cgmath.h`.
- **Part B – 3D** (sections 9–18): the 3D village fair, the prize shelf and the 3D Lab (key `9`). Reusable 3D maths is in `src/cgmath3d.h`; the 3D renderer is `src/gfx3d.*`. (The opening film is 2D.)
- Game-logic algorithms (A\*, Dijkstra, priority queues …) are listed separately in section 8; they support the scenes but are not graphics algorithms.

No graphics library beyond OpenGL itself is used: no GLU, no GLM, no image or font loader. Every matrix, projection, curve, mesh, texture and font glyph is computed by our own code.

---

## 1. Geometric transformations

| Algorithm | Where | What it does |
|---|---|---|
| 2D homogeneous matrices (`cg::Mat3`: translate, scale, rotate, compose, inverse) | `cgmath.h` | All 2D transforms as 3×3 matrices, p' = M·[x y 1]ᵀ. |
| Reflection matrix `Mat3::reflectY(y0)` = T(0,y0)·S(1,−1)·T(0,−y0) | `garden.cpp` (pond) | Mirrors the cliff, waterfall and bridge about the water line to make the pond reflection. Loaded with `glMultMatrixf`. |
| Layered parallax camera: screen = Z^f · (p − f·C) | `mountain.cpp` (`pushLayer`, `cameraAt`) | Each layer has a depth f in 0..1. Far layers move and zoom less than near ones, which gives depth while the camera zooms. |
| Zoom-to-point camera: C = (T − S / Z^f) / f | `mountain.cpp` | Keeps a chosen world point (a peak, then the village) fixed at a moving screen position while zooming. |
| Mountains part left/right | `mountain.cpp` (`drawMountainScene`) | Translates the two giant ranges outward with an eased offset to reveal the plateau. |
| Elevated aerial view (pseudo-perspective) | `world.h` (`depthScale`), `village.cpp` | Ground objects are scaled by s(y) = 0.62 − 0.80·y. Nearer objects (lower on screen) are bigger, so the village reads as seen from above at an angle. Roads widen toward the viewer, and so does the river. |
| Skew reflection y' = 2(ax + b) − y | `garden.cpp` (bridge reflection) | Water is horizontal, so each deck point is mirrored vertically about the water line under the bridge. That line is slanted, so the transform is the affine matrix [1 0 0; 2a −1 2b]. |
| Gate swing as a projected rotation | `garden.cpp` (fence gate) | A leaf turning by θ about its vertical hinge projects to width w·cos θ. The opening is eased by the simulation. |
| One shared world layout = navigation hub | `world.h`, `scenes.cpp` (`hubClick`) | The film's village is also the map: every place (`world::PLACES`) has one position, used to draw it AND to pick it with the mouse. Clicking an open place changes scene; others show an "under construction" pop-up (fade-in/out by its age). |
| Fair rides (village) | `village.cpp` (`drawFerrisWheel`, `drawCarousel`, `drawChairSwing`) | Ferris wheel: spokes rotate, but each gondola is placed with the rotation and stays upright (it does not inherit the rotation). Carousel and chair swing: riders move on an ellipse (x = r cos a, depth = r sin a). They are drawn in two passes, back half then front half, which is a painter's order for a rotating ring. |
| Sun path by time of day | `mountain.cpp` (`sunPos`) | The village view looks north, so the sun moves on an arc from the right (east, 06:00) over the top to the left (west, 18:00); the moon follows the same arc at night. The light shafts are re-aimed toward the valley. |
| Composite 2D building: parametric **onion domes** r(u) = R·(1 + 0.25·sin(1.1πu))·cos(π/2·u^1.5) (lit and shaded halves, highlight strip), crescents from two overlapping discs, arched and jali windows | `village.cpp` (`drawMosque`, `onionDome`) | The mosque: the men's hall (west) with the big dome and the mihrab apse on the west wall (qibla), a dividing wall carrying the minaret, and the women's hall (east) with its own door behind a privacy screen, its own dome and lattice windows. |
| Compass rose | `scenes.cpp` (`drawCompass`) | North up, east right, south down, west left in the village view. |
| Additive light bulbs + stateless fireworks | `village.cpp` (`bulb`, fireworks) | In the evening, ride bulbs get additive glows. Four rockets launch from inside the fairground ellipse: high ones burst as round shells (vertical bloom, sparks sag under gravity), low ones as flat rings lying on the ground plane (vertical ratio 0.32). Every spark is a closed-form function of time (launch, burst radius ∝ √t, gravity sag), so no particle state is stored. |
| Hierarchical transforms (push/pop matrix) | `garden.cpp` (windmill sails, butterflies, gardener), `playground.cpp` (swing pendulum, see-saw) | Child parts rotate about their parent's pivot. |

## 2. Curves and animation

| Algorithm | Where | What it does |
|---|---|---|
| Kochanek–Bartels (TCB) Hermite spline in log-zoom space | `mountain.cpp` (`buildKeys`, `splineAt`), `cg::hermite`, `cg::kbTangent` | Smooth camera path through 3–5 peak close-ups, the reveal and the village. Interpolating log(zoom) makes the zoom speed feel uniform. Tension slows the camera near each key. |
| Smootherstep easing (6t⁵ − 15t⁴ + 10t³) | `animation.cpp` | C²-continuous fades and transitions (title fade, cross-fades, garden blend). |
| Two clocks: film clock + ambient clock | `animation.cpp` | The camera follows the film clock, which stops at the village until the user clicks. Water, people, smoke and the train follow an always-running clock, so the paused village stays alive. |
| Monotone zoom path | `mountain.cpp` (`buildKeys`) | The camera's log-zoom only ever increases (no zoom-out before the reveal). The village frame keeps the last peak's zoom and tilts down onto the plateau. |
| 2D forward kinematics + keyframe animation of salah | `mosque.cpp` (`drawPerson`, `seqPose`) | Each worshipper is a joint hierarchy (hip → thigh → shin → foot, hip → torso → arm → forearm, torso → head). Every position of the prayer (standing, bowing, prostrating, sitting, salam) is a set of joint angles; the congregation moves between them in 0.9 s with smoothstep-blended angles, each follower a little behind the imam. |
| Procedurally built keyframe list fitted to a duration | `mosque.cpp` (`buildSalah`, `fitSalah`, `congregationLength`) | `buildSalah(n)` writes the exact steps of n rak'ahs (first tashahhud after rak'ah 2, final tashahhud and two salams at the end). `fitSalah` stretches only the hold times to the target length (2.5 min per rak'ah): 70% of the extra time to standing (rak'ahs 1–2 weighted 1.5×), 20% to the tashahhud (final one 2×), 10% to the rest. The order never changes, so the prayer is never random. |
| A second viewpoint of the same animation + alpha cross-fade | `mosque.cpp` (`drawRowView`, `drawFromBehind`, `rowBlend_`, `gfx::alphaMul`) | When you join a congregation, the side view of the hall fades into the view from the 3rd row. The same skeleton poses are drawn from behind (legs or soles, upright or rounded shaded back, back of the head), rows are scaled by depth (near rows large, the imam small), and the two views are blended with a global alpha factor. |
| Bilinear wall mapping | `mosque.cpp` (`wallMap`) | The qibla wall's details (the mihrab arch, its lamp and tiles in the men's hall; the tiled arch panel and the speaker in the women's hall) are drawn flat in (u, v) and mapped onto the side wall seen in perspective. |
| easeOutBack | `font.cpp` (`drawLogo`) | Per-letter "pop" entrance of the title logo. |
| Quadratic / cubic Bézier curves | `cgmath.h`; `font.cpp` (logo flourishes); `game.cpp` + `game_hud.cpp` (flying "+N" score tokens); `mountain.cpp`, `garden.cpp` (water ribbons) | Curved shapes and motion paths. |
| Arc-length re-parameterisation (`cg::ArcLength`) | `mountain.cpp` (mountain cascade, stream, ledge waterfall) | Converts a curve parameter to distance, so water streaks flow at constant speed along the Bézier ribbon. The water course is continuous: cascade → stream → waterfall → pond → river off the bottom edge. |
| Frame-time smoothing (clamp + exponential moving average) | `main.cpp` | Filters frame-time spikes so every simulation moves evenly. |

## 3. Procedural modelling

| Algorithm | Where | What it does |
|---|---|---|
| Midpoint displacement (Fournier–Fussell–Carpenter) | `cg::midpointDisplacement`, `mountain.cpp` (`makeRange`) | Fractal mountain ridgelines. The random range halves (by 2^−roughness) at each subdivision. |
| Value noise + fBm (fractal Brownian motion) | `cg::valueNoise`, `cg::fbm`; `mountain.cpp` | Ridge roughness, snow lines, rock streaks, cloud-bank edges. |
| Integer hash (`cg::hashU`) | everywhere | Deterministic "random" placement, so the same scene renders every frame without stored data. |
| Painterly light/shadow spines, snow caps, aerial perspective | `mountain.cpp` (`buildRangeGeometry`, `hazed`) | Each peak gets a lit side and a shadow side. Colour is mixed toward the sky with distance, which gives the bluish-but-not-all-blue depth layering. |

## 4. Rasterisation and text (no font library)

| Algorithm | Where | What it does |
|---|---|---|
| Outline extraction from TrueType fonts (offline) | `tools/gen_fontdata.py` → `src/fontdata.h` | Stores glyph outlines (move / line / quadratic Bézier) as data. Fonts: Cinzel Decorative, Fredoka (SIL OFL, see `assets/fonts`). |
| Adaptive de Casteljau subdivision | `font.cpp` (`flattenQuad`) | Flattens Bézier contours into line edges until they are flat to a tolerance. |
| Scan-line polygon fill with Edge Table / Active Edge Table, non-zero winding rule | `font.cpp` (`rasterize`) | Fills glyph outlines, including the holes in "o", "e" and "a". |
| Anti-aliasing: 4 sub-scanlines + exact horizontal span coverage | `font.cpp` (`rasterize`) | Smooth edges without a GPU multisample buffer. |
| Shelf packing of a texture atlas | `font.cpp` (`buildUiAtlas`) | All UI glyphs live in one texture. |
| Software mip-maps (2×2 box filter) | `font.cpp` | Clean small text. |
| Morphological dilation, separable box blur ×3 (≈ Gaussian), offset bevel mask | `font.cpp` (`buildLogo`: `dilate`, `boxBlur`) | Outline, glow and bevel highlight of the "Enchanted World" logo. |
| Additive light sweep | `font.cpp` (`drawLogo`) | The shine that runs across the logo. |

## 5. Clipping, masking and visibility

| Algorithm | Where | What it does |
|---|---|---|
| Sutherland–Hodgman polygon clipping | `cg::clipPolygonSH`; `mountain.cpp` (sun light shafts) | Each 2.6-unit light-shaft wedge is clipped to the view rectangle before drawing, and per-vertex alpha is recomputed from distance to the sun. Same image, less fill. |
| Cohen–Sutherland line clipping | `cg::clipLineCS`; `station.cpp` (passenger route line) | Route segments are clipped to the play area so the line never crosses the score bar. |
| Point in polygon (ray casting, even-odd) | `cg::pointInPolygon`; `hospitalsim.cpp` (`overHospital`); `gardensim.cpp` (`inLake`) | "Dropped on the hospital" is tested against the building's real stepped silhouette. The garden lake is a free-form shore polygon that runs off the screen edges; clicks, ripples and the gardener are tested against it. |
| Nearest point on a polyline (projection onto segments) | `gardensim.cpp` (`pushOutOfPond`) | A gardener dropped into the water moves to the closest shore point, plus a small step onto land. |
| Star-shaped polygon fill (triangle fan from a kernel point) | `garden.cpp` (lake) | The shore is star-shaped as seen from an off-screen corner, so one triangle fan fills it. The same fan, grown outward, draws the sand and mud banks. |
| Arc-length sampling with minimum spacing | `garden.cpp` (shore stones) | Stones are placed every 0.11 units of shore length, so they can never overlap. Gaps are left at the path, the bridge feet and the filling spot. |
| Inverse layer transform (picking) | `mountain.cpp` (`drawPlateau`) | The mouse position is mapped back into plateau coordinates (inverse scale and pan), so hovering a building in the zoomed village shows its name, and clicking it travels there (village hub). |
| Stencil buffer masking | `garden.cpp` (pond) | Pass 1 writes the pond shape into the stencil (value 1). Reflections and ripples are then drawn with `GL_EQUAL 1`, so they appear only inside the water. |
| Painter's algorithm (depth sort by y) | `hospital.cpp`, `playground.cpp`, `station.cpp`, `village.cpp` | People, buildings, trees and the train are sorted back-to-front each frame. |
| Catmull–Rom splines | `village.cpp` (roads), `garden.cpp` (stepping-stone path) | Smooth roads and paths through a few control points. |
| Display lists (geometry caching) | `mountain.cpp` (ranges per tint, plateau), `garden.cpp` (static scenery) | Static geometry is compiled once with `glNewList` and replayed with `glCallList`. |

## 6. Lighting and effects

| Algorithm | Where | What it does |
|---|---|---|
| Additive blending glows (`GL_SRC_ALPHA, GL_ONE`) | `gfx.h` (`glow`), sun, lamps, windows | Light sources and halos. |
| Time-of-day colour grading (global tint) | `theme.cpp` | Sky gradients and a scene tint follow the device clock (early morning / midday / noon / evening / night / deep night; deep night adds ~300 stars and a Milky Way band). |
| Stateless analytic particle systems | `mountain.cpp` (`spray`), `garden.cpp` (splash) | Each particle's position is a closed-form function of time and its index, so no particle state is stored and the film can be scrubbed to any time. |
| Gradient fills | `gfx.h` (`vGradient`, `rectV`) | Sky, water and walls. |

## 7. Collision detection and physics (animation)

| Algorithm | Where | What it does |
|---|---|---|
| Circle–capsule collision + impulse response | `cg::circleCapsule`; `playgroundsim.cpp` (`ballHitsKids`) | The ball against each child's body. The ball reflects about the contact normal with restitution. |
| Projectile motion | `playgroundsim.cpp` (ball, falling child), `startFall` | Children thrown off a swing or a waxed slide follow a parabola. A safety-mat test decides the outcome. |
| Pendulum (semi-implicit Euler, damping, pumping) | `playgroundsim.cpp` (`updateSwings`) | Swing physics. The test checks the period against 2π√(L/g). |
| Lever law / torque | `playgroundsim.cpp` (`updateSeesaw`) | See-saw balance. |
| Inclined plane with friction | `playgroundsim.cpp` (slide) | Slide speed. Wax lowers the friction. |
| Bounce with restitution | `playgroundsim.cpp` (`updateBall`) | Apex height falls by e² per bounce. |
| Train kinematics: exact stopping v² = 2ad | `stationsim.cpp` (`drive`) | Trains brake to stop exactly at a target. |
| Interlocked dragging along a rail | `stationsim.cpp` (`Train::manual`) | A train pulled by the mouse keeps a collision gap to the train ahead and cannot pass a red signal. |
| Reynolds steering (containment, escape planning, turn-rate and acceleration limits) | `gardensim.cpp` (`updateButterfly`) | Butterflies flee the cursor smoothly: 16 test headings, limited angular speed, wall collision response. |

## 8. Supporting algorithms (game logic)

Time-of-day crowds (`fair::villageCrowd`, `fair::fairCrowd`: streets empty 22:00–05:00, the fair empty 02:00–05:00) · A* on a waypoint graph (`pathfind.h`, gardener: door → gate → paths → bridge → far bank) · Dijkstra on the station walkway graph (passengers re-route when the bridge or crossing closes) · priority queue with ageing (hospital triage) · greedy interval partitioning (platform planning) · FIFO queues (rides, doors) · finite-state machines (ambulances, signals, children, trains, the mosque prayer timeline Free → Before → Iqamah → Congregation → Dhikr → Disperse → After) · fixed-time events on a moving clock with a global lock (congregation times lock every place but the mosque and empty the village) · delayed reward check (a swing push scores only if no fall follows within 3 s) · Poisson arrivals (station passengers).


---

# Part B – 3D

How to see each one: the **Village Fair** (click it in the village hub), the **prize shelf** (gift button, top right) and the **3D Lab** (key `9`: `F` flat/Gouraud, `G` fog, `P` perspective/orthographic, `C` back-face culling, `T` time of day).

## 9. 3D geometric transformations and hierarchical modelling

| Algorithm | Where | What it does and why |
|---|---|---|
| 3D homogeneous 4×4 matrices: translate, scale, rotate X/Y/Z, composition, general inverse (cofactors / determinant) | `cgmath3d.h` (`cg::Mat4`) | Every 3D transform is a 4×4 matrix, p' = M·[x y z 1]ᵀ, stored column-major so OpenGL can load it directly (`glLoadMatrixf`). The inverse is needed for picking (unprojection) and to find the camera position. |
| Rotation about an arbitrary axis (Rodrigues): R = cI + (1−c)kkᵀ + s[k]ₓ | `Mat4::rotate`; `g3d::beam`; camera roll on the chair swing and the helter-skelter | Turns the unit cylinder onto any direction (wheel spokes, legs, poles, chains). Rolls the camera about its viewing axis when you lean out on a ride. |
| Hierarchical modelling with the matrix stack | `fair_models.cpp` (`drawFerris`, `drawCarousel`, `drawChairSwing`, `drawVillager`, circus performers) | A child part's transform is relative to its parent. The Ferris wheel frame rotates and carries the gondolas, but each gondola keeps its own upright orientation. Villagers: body → legs and arms (swinging in opposite phase) → head → face and headwear. Unicycle wheel inside the clown, trapeze artist hanging from the bar. |
| The camera attached to a moving object | `fair3d.cpp` (`camera()` for rides) | On a ride the eye is computed with the SAME transforms that draw the seat (gondola, horse, chair, slide), so you really sit on it. |
| Reflection matrix about a plane: R = I − 2nnᵀ (with translation −2dn) | `cg::reflectPlane`; `fair3d.cpp` (`drawMirrors`) | The hall of mirrors draws the room again through this matrix to get the mirror image. |
| Non-uniform scaling about a point along the mirror's own axes | `fair3d.cpp` (`drawMirrors`: S = s_u·uuᵀ + s_v·vvᵀ + nnᵀ) | The "tall" and "wide" funny mirrors stretch the reflection like real fairground mirrors. |

## 10. 3D viewing pipeline

| Algorithm | Where | What it does and why |
|---|---|---|
| Viewing transformation (lookAt): camera basis u, v, n; V = R·T(−eye) | `cg::lookAt`, `g3d::begin` | World → camera coordinates for every 3D frame. |
| Perspective projection (symmetric frustum: f/aspect, f, (F+N)/(N−F), 2FN/(N−F), w = −z) | `cg::perspective`, `g3d::begin` | Camera → clip coordinates; far things look smaller. Used by the fair, the prize shelf and the Lab. |
| Orthographic (parallel) projection | `cg::orthographic`; 3D Lab key `P` | The comparison view: sizes do not change with distance. |
| Perspective divide and normalised device coordinates | `Mat4::point`, `g3d::project` | 3D → screen positions for the fair's floating sign labels, the sun glow and the edge arrow that points to the ticket booth when it is off screen. |
| Viewport transformation (and scissor box) | `fair3d.cpp` (`inventory::drawOverlay`) | The prize shelf is a second 3D scene drawn into its own viewport rectangle inside the 2D panel; prize names are placed by mapping NDC into that rectangle. |
| First-person camera from yaw / pitch (spherical angles) | `fair3d.cpp` (`forwardOf`) | Mouse-look and W A S D walking relative to where you look. |

## 11. Visible-surface detection and culling

| Algorithm | Where | What it does and why |
|---|---|---|
| Depth buffer (z-buffer) | `g3d::begin` (24-bit depth buffer requested in `main.cpp`) | Replaces the 2D painter's algorithm in 3D: every pixel keeps the nearest surface, so rides, people and stalls overlap correctly from any viewpoint. |
| Back-face culling (counter-clockwise front faces) | `g3d::begin`, `Mesh::tri` | Triangles facing away from the camera are skipped (about half the work). `Mesh::tri` turns every triangle so it faces outward; Lab key `C` shows the difference. |
| View-frustum culling (Gribb–Hartmann plane extraction; sphere and box tests) | `cg::Frustum`; fair trees and villagers, Lab trees | The six planes of the view volume are read from the rows of P·V. Objects completely outside are never sent to OpenGL. |
| Level of detail (LOD) by distance | `fair_models.cpp` (`drawSurroundings`) | Near trees: trunk + round crowns; far trees: one cone (hidden further by fog). |
| Clipping plane | `fair3d.cpp` (`drawMirrors`: `GL_CLIP_PLANE0`) | Removes the parts of the reflected room that would appear in front of the mirror glass. |
| Transparency: depth test without depth writes | `g3d::billboard`, fountain drops, goldfish bag, mirror glass | Blended objects do not hide what is behind them. |

## 12. Illumination and shading

| Algorithm | Where | What it does and why |
|---|---|---|
| Phong reflection model: ambient + diffuse (N·L) + specular (R·V)ⁿ | `g3d::applySun`, `g3d::material` | All 3D lighting. Water, balloons and glass use a high exponent (tight shiny highlight); the matte ball in the Lab has none. |
| Gouraud shading vs flat shading | `g3d::setShading`, `Mesh::computeNormals` (vertex normal = average of adjacent face normals) | Smooth curved surfaces. Lab key `F` switches to flat to show the difference. |
| Directional light that follows the real clock (sun path, warm low sun, moonlight) | `g3d::sunFromClock` | The sun rises in the east at 06:00, is highest at noon and sets at 18:00; its colour warms near the horizon; at night a dim blue moonlight takes over. Same clock as the 2D scenes (`theme.cpp`). |
| Point lights with attenuation 1 / (k_c + k_l·d + k_q·d²) | `g3d::pointLight`; fair lamps at night, hall of mirrors | Only 7 extra lights exist in OpenGL 2.1, so each frame the 6 lamps nearest to you are chosen (sorted by distance). The paving is a finely tessellated grid because Gouraud shading only lights vertices. |
| Spotlights (cone cut-off + (cos)ⁿ fall-off) | `g3d::spotLight`; circus show | Three spotlights follow the clown, the trapeze artist and the juggler inside the dark big top. |
| Emission (self-lit materials) | `g3d::emissive`; bulbs on the Ferris wheel, carousel, helter-skelter, lamps | Bulbs glow at night regardless of other lights. |
| Normals of animated surfaces (derivatives of the wave function) | `fair_models.cpp` (fountain water) | The water surface is displaced by ripples; its normal is computed from their derivative so the highlights move with the ripples. |
| Normals of a height field by central differences | `g3d::meshTerrain` | n = normalize(h(x−1) − h(x+1), 2·cell, h(z−1) − h(z+1)) for the hills round the fair and the Lab. |
| Depth cueing: linear and exp² fog in the sky colour | `g3d::fogLinear`, `g3d::fogExp2`; fair, Lab | Aerial perspective: distant hills fade into the horizon colour of the current time of day. |
| Planar projected shadows S = (P·L)I − LPᵀ, with the stencil buffer | `cg::planarShadow`, `g3d::shadowsBegin`; fair rides and villagers (daytime), Lab | Objects are squashed onto the ground from the sun's direction. The stencil buffer darkens every pixel only once, so overlapping shadows do not get darker. |
| Sun glow (additive blending at the projected sun position) | `fair3d.cpp` (`draw`) | The sun is projected onto the screen and drawn as a soft additive glow. |

## 13. Texture mapping

| Algorithm | Where | What it does and why |
|---|---|---|
| Procedural textures (generated in code, no image files) | `g3d::makeTexture`; `fair_models.cpp`: paving stones (running bond with grout), grass (noise), wood planks (grain) | Surface detail without extra geometry. |
| Texture coordinates (u, v), repeat wrapping, modulate with lighting | `g3d::texturedGround`, `Mesh::t` (boxes carry u, v) | The paving repeats across the whole fairground; the wood follows each box face. |
| Mipmapping + trilinear filtering (`GL_LINEAR_MIPMAP_LINEAR`, `GL_GENERATE_MIPMAP`) | `g3d::makeTexture` | Removes shimmering of the paving far away. |

## 14. 3D modelling (meshes and surfaces)

| Algorithm | Where | What it does and why |
|---|---|---|
| Polygon meshes with indexed triangles and per-vertex normals | `g3d::Mesh` | The common model format; compiled into display lists. |
| Characters from surfaces of revolution + ellipsoids (non-uniform scaling of a sphere) | `fair_models.cpp` (`drawVillager`, `buildCharacterMeshes`) | Robes, panjabi, kameez, lungi, sari skirt, torso and capsule limbs are lathe profiles; heads, faces, hijab, beard, ghutra and caps are scaled spheres, tori and cylinders. Thirteen outfits from Bangladeshi, Pakistani, Arab, Omani, Palestinian and Western Muslim dress (two of them for children), and the player's own long pink gown with a matching hijab. |
| Surfaces of revolution (lathe): a 2D profile (r, y) swept around the y axis | `g3d::meshLathe`; cylinders, cones, spheres, helter-skelter tower, fountain basins, Lab plaza | One routine builds every round object; normals come from the 2D profile normal rotated about the axis. |
| Torus (parametric surface) | `g3d::meshTorus`; Ferris wheel rims, rings in ring toss, unicycle wheel | |
| Helix ribbon (swept surface) | `fair_models.cpp` (helter-skelter slide), `lab3d.cpp` | x = r cos a, y falls linearly, z = r sin a; inner and outer edge make a strip. The rider's camera follows the same helix (with its tangent as the view direction). |
| Triangular prism, boxes with flat face normals | roofs (ticket booth, Lab cottage), stalls, benches, planters | |
| Diamond-square fractal terrain (2D extension of midpoint displacement) | `cg::diamondSquare`; hills round the fair, Lab | Fractal heightmap, flattened under the fairground and coloured by height. |
| Bilinear interpolation of the height field | `cg::bilinear` (tested in `math3d_test`) | Height of the terrain at any point between samples. |
| Billboards (quads always facing the camera, built from the view matrix's u and v rows) | `g3d::billboard`; lamp halos at night in the fair | A radial alpha gradient that always faces you, drawn additively. |
| Display lists (geometry caching) | `Mesh::compile`; unit shapes, terrain, slide, roofs | Built once, replayed every frame. |

## 15. Curves and camera animation (3D)

| Algorithm | Where | What it does and why |
|---|---|---|
| Catmull–Rom spline in 3D (passes through every control point, C¹) + arc-length table | `cg::catmullRom3`, `cg::Path3` (tested in `fair_test`) | Constant-speed camera paths (available for later camera flights). |
| Accelerating motion along the slide u = (t/T)^1.35 | `fair3d.cpp` (helter-skelter) | You speed up as you go down. |
| First-person, third-person ("behind me"), angled and top-view cameras | `fair3d.cpp` (`camera()`, key `V` / VIEW button) | The same scene through four viewing transformations: eye in your head; eye behind and above you looking past you (you see yourself); a high oblique view; a vertical top view whose up vector is your walking direction. |
| Look by dragging + arrow-key turning | `fair3d.cpp` (`update`) | A drag on the touchpad changes yaw / pitch (spherical angles of the view direction); a short tap is a click (picking). |

## 16. Particle systems

| Algorithm | Where | What it does and why |
|---|---|---|
| Fountain: emitter + explicit Euler integration with gravity + lifetime + collision with the water surfaces | `fair_models.cpp` (`updateFountain`, `drawFountain`) | About 900 drops per second from a centre jet and 8 arcing jets; drawn as short streaks along their velocity (motion blur). |
| Fireworks: burst emitter, gravity, air drag, additive point sprites | `fair3d.cpp` (`updateSparks`) | From 19:00 to 01:00 a rocket bursts every 2.8 s, always well inside the fence: high round shells (140 sparks, every direction) or low flat rings. |
| Balloon pop bursts | `fair3d.cpp` (`popSparks`) | The darts game. |

## 17. Picking, collision and physics in 3D

| Algorithm | Where | What it does and why |
|---|---|---|
| Ray picking: unproject the mouse with (P·V)⁻¹, ray–sphere test | `cg::rayFromScreen`, `cg::raySphere`; fair attractions, duck pond, Lab | You point at a stall, ride or duck with the cursor; the nearest hit within reach is used. |
| Ray–plane intersection | `cg::rayPlane`; darts board, coconut posts, ring-toss table | Turns the mouse position into the 3D aim point of a throw. |
| Ray–box (slab method) | `cg::rayBox` (tested), Lab | |
| Projectile motion and launch velocity v = (target − p₀)/T − ½gT | `fair::launchVelocity`, `fair::projectile`; darts, balls, rings | Each throw follows a real parabola that ends at the aim point. |
| Swept collision: segment vs sphere (closest point on a segment) | `fair::segmentHitsSphere` | A fast dart cannot pass through a balloon between two frames. |
| Circle–circle and circle–AABB collision with push-out | `fair3d.cpp` (`resolve`) | You and the villagers walk around rides, stalls and walls instead of through them. |
| Conical pendulum tan θ = ω²r/g (solved by fixed-point iteration, r = arm + chain·sin θ) | `cg::conicalAngle`, `fair3d.cpp` | The chair-swing chairs fly out further as the ride speeds up. |
| Pendulum motion θ(t) = A sin(ωt) | circus trapeze | |
| Crowd steering: seek + separation | `fair3d.cpp` (`updateNpcs`) | Villagers walk between the attractions without bumping into each other or you. |

## 18. Stencil-buffer techniques

| Algorithm | Where | What it does and why |
|---|---|---|
| Planar mirror reflections with the stencil buffer | `fair3d.cpp` (`drawMirrors`) | (1) The visible pixels of the mirror are marked in the stencil; (2) their depth is reset; (3) the room and **you** are drawn through the reflection matrix with the winding flipped (`glFrontFace(GL_CW)`), only where the stencil is set; (4) the glass is blended on top. You see yourself, plus stretched versions in the funny mirrors. |
| Shadow stencil | `g3d::shadowsBegin` | See section 12. |

---

## Tests

`cmake -DBUILD_TESTS=ON` builds 6 headless tests (no window).
`math3d_test` checks the 3D maths (inverse, lookAt, near/far mapping, frustum culling, picking rays, planar shadow, diamond-square).
`fair_test` checks the fair rules and physics (tickets never push the Total below zero, prices, prizes, launch velocity, swept hits, conical pendulum, arc length, mirror reflection).
The tests check the physics against closed-form results (pendulum period, v²/2g apex, e² bounce, inclined plane), the consequences (falls, mat saves, injured child → hospital → back), scoring, and the dispatcher rules (hold, depart now, red-signal interlock while dragging).
