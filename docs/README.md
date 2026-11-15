# TyraX documentation

![TyraX editor overview](img/editor-overview.png)

User-facing guides for what TyraX — the engine and its editor — can do, written
for people building games with it. Internals live in code comments, the git log
(commit messages carry what changed and how it was verified) and the
`.claude/skills/` developer guides. What's queued is in [Backlog](backlog.md).

A menu path in these guides, like *Tools > Remote Pad*, starts at the TyraX
logo in the top bar's left corner: it opens the editor's menus (File, Edit,
View, Layout, Scene, Project, Build, Session, Tools, Help), and so do F10 and
a lone tap of Alt. The search field in the middle of the bar (Ctrl+K, Cmd+K on
a Mac) finds any command, object or window by name.

- [TyraX 2.0](tyrax-2.0.md): the combined interface, renderer and mainline integration, source heads, project compatibility and release scope.

**World & objects**

- [Animated models (.glb / .fbx)](animated-models.md) — authoring in Blender, import,
  clip playback, flow nodes and the script API, the PS2 memory budget.
- [Importing animation from another file](animation-import.md) — borrow clips
  from a second rigged file (a Mixamo download, another export) onto a model you
  already have: name-based bone matching, the translation policy that keeps your
  character's proportions instead of the source's, root-motion retargeting.
- [Importing models](model-import.md) — one importer for `.obj`, `.glb` and
  `.fbx`: preview, split a pack into separate models, pivot, real-world size,
  clean-up and reduction; always an `.obj`/`.mtl`/PNG set; the Model and
  Animated model entities and their picker.
- [Static models: the .tmdl pipeline and mesh LOD](model-pipeline.md) — why the
  game reads a binary model instead of your `.obj`, distance LOD with authored
  or auto-decimated tiers, and the triangle strips the build ships beside the
  triangle list so a shared corner costs one VU1 package instead of three.
- [Seeing how static objects batch](static-batching.md) — which objects merged
  into one submission and which did not, with the reason named for every object
  that stayed solo; what a batch costs in VU1 packages against its members
  drawn separately, why the merged box is the number to look at, and the
  per-object opt-out for when one outlying member keeps a whole group drawn.
- [World scale: units, meters and imports](world-scale.md) — what a unit is
  worth, why imports land several times too small, and the tools that tell you.
- [The terrain, and building without one](terrain.md) — the per-scene ground
  plane is optional; what "no terrain" means in the editor and in the game.
- [Terrain painting](terrain-painting.md) — blending grass/rock/path layers
  with a brush, two-pass GS splatting, stochastic tiling.
- [Ground cover](ground-cover.md) — grass cards that grow by themselves on a
  painted terrain material: seeded per 2 m tile, densest at the camera and
  thinned with distance on VU1, 8 m blocks replayed as baked VIF streams, and
  a ragged fade at the edge instead of a line. Settings, how it works, PS2
  costs and limits.
- [Terrain distance detail (LOD)](terrain-lod.md) — far tiles built from fewer
  heightmap samples, stitched so no crack shows; what makes a big map drawable.
- [Roads](roads.md) — spline streets glued to the terrain: a handful of authored
  points and one texture become a tessellated, terrain-projected ribbon, built
  at scene load by a twin of the editor's own tessellator, shipped as triangle
  strips, and reduced laterally against a published surface and UV budget.
- [Areas (invisible volumes)](areas.md) — the box that replaces hand-typed
  distances: streaming zones, catch lists for mirrors/portals/feeds, the In
  Area trigger, reverb rooms.
- [Comments (editor notes)](comments.md) — a note pinned to a place in the
  scene, drawn as an always-visible message icon; editor-only, any length.
- [Selecting objects](object-selection.md) — visible mesh priority, AABB fallback, full-model selection outlines, and reaching an object inside or behind another (click cycling, the right-click stack menu, the status line).
- [Placing objects: surface snapping and deferred paste](object-placement.md) —
  objects that rest on what's below them, `End` to drop, paste that follows the
  cursor.
- [Orthographic and axis views](orthographic-views.md) — the six locked views,
  the axis gizmo, and why a parallel view draws what's behind the camera.
- [PS2 output in the viewport](ps2-viewport.md) — see the scene the way the
  console rasterizes it, field rendering included.
- [TV safe areas](safe-areas.md) — viewport guides for what a real television
  will not crop, plus the one case where PAL shows more than NTSC.
- [Rigid-body physics](physics.md) — physics bodies as real rigid bodies: a baked
  convex hull per mesh, contact points, impulses with friction and restitution,
  and what it costs on the EE.
- [Particle library](particles.md) — particle effects defined once in the Particle
  Editor and linked from emitters and vehicle tyre smoke, additive fire and
  sparks, and procedural smoke / flame / glow textures.
- [Collision boxes](collision-boxes.md) — what actually stops the player, why
  it's nowhere near the object's centre, how to see it, a model's own smaller
  box (a lamp's post) and what mesh collision costs.
- [Prefabs](prefabs.md) — reusable object groups (flow graphs included),
  stamped, scattered or spawned.
- [Asset Browser](asset-browser.md) — a real file manager over `res/` that
  knows who references every asset and moves files with their references.

**Materials & look**

- [Materials: model preview, duplication and texture painting](material-painting.md) —
  the Material Editor's live preview, duplicating with textures, painting
  straight onto the mesh through its UVs.
- [Material map baking (matbake)](material-baking.md) — the UV-space raytraced
  baker (AO, bent normals, thickness, curvature...) and the high-poly cage.
- [Texture atlasing](texture-atlasing.md) — packing small textures into shared
  256x256 pages and what that reclaims in GS VRAM.
- [Texture filtering](texture-filtering.md) — Smooth, Pixel (point sampled) and
  Pixel close-up per project and per texture, what stays smooth, and why atlas
  pages can mix filters at no cost.
- [Emissive materials (glow)](emissive-materials.md) — self-lit materials, the
  white-hot core, bloom threshold and spread, and baked emissive light.
- [Pre-lit models (light baked into the texture)](prelit-models.md) — per-pixel
  static light on a TEXTURED model, the way the PS2 era did it, why the lightmap
  cannot do it, and how a scene's pre-lit objects are tracked, batch-baked and
  reverted.
- [The flashlight](flashlight.md) — the player's torch: the per-vertex cone, the
  projected ground pool, and the gobo texture that decides its shape.
- [Shadows](shadows.md) — the three shadows an object can cast (a blob, a real
  projected silhouette, or one **baked into a projected decal** — the static
  one that reaches textured walls and imported models, and costs one draw call
  per atlas page however many you have), and the shadow volumes a scene's spot
  lights can carve — with the reason only one spot casts per frame, and how the
  four silhouette slots change hands without blinking.
- [Reflective materials (sphere-mapped "chrome")](reflective-materials.md) —
  the PS2-era fake for car paint, static or re-rendered from the live sky, with
  a reuse budget stated in pixels of the probe's own target.
- [Raytraced reflections (VU0, experimental PoC)](raytraced-reflections.md) — a
  Mirror whose reflection is actually ray-traced per pixel, and what it costs.
- [Live texture feeds (CCTV + mirror streams)](texture-feeds.md) — any surface
  showing a live camera render or a mirror's image.
- [Portals](portals.md) — the linkable surface that shows a live through-view
  and teleports whatever walks in, velocity included.
- [Baked ambient occlusion (contact shadows)](ambient-occlusion.md) — soft
  shadows where geometry meets, and the knobs; plus **Model AO**, each `.obj`
  model's own self-occlusion baked automatically into the texture it already
  ships, for no extra VRAM.
- [Interleaved passes](interleaved-passes.md) - the static batch and road
  draws fed into the object loop so EE and VU1 work overlap; Auto / Always /
  Off, the whole-loop auto tuner, the blend gate and the PS2 numbers.
- [Conservative occlusion culling](occlusion-culling.md) — build-time inner
  proxy boxes, the runtime CPU visibility buffer, safety refusals and per-object
  opt-outs.
- [Baked global illumination + light probes](global-illumination.md) — a
  multi-bounce lightmap plus a probe grid, traced on your desktop so the
  console pays nothing.
- [Day / night cycle](day-night-cycle.md) — the time-of-day slider the whole
  bake follows, sun and moon arcs, the runtime clock.
- [Painted sky](sky-texture.md) — a 360-degree panorama on the sky dome, tinted
  by the day/night cycle and reflected in car paint.
- [Color grading](color-grading.md) — full-screen looks the GS applies with a
  few sprites; the window's before/after preview, quick looks and what the GS
  can and cannot do.
- [Motion blur](motion-blur.md) — the previous frame smeared over this one, for
  one full-screen blend and no VRAM; what the amount means, why it belongs under
  the HUD, and the Set Motion Blur node.
- [Custom screen effects](custom-screen-effects.md) — your own full-screen post
  effects in `.screenfx` text files, no editor rebuild.
- [The upscaler (BLSS)](upscaler.md) — draw part of the frame into a reduced GS
  target and blow it back up with one bilinear pass, for fill-bound scenes
  (smoke, haze, fire): *Particles only* (emitters at the reduced raster over a
  full-resolution scene, combines with everything) or *Whole 3D scene*; the
  adaptive switch, the Set Upscaler (BLSS) node / `ctx.upscaler`, VRAM cost and
  why the old neural mode was removed.

**Gameplay & logic**

- [Object scripts (Unity-style components)](object-scripts.md) — C++ scripts on
  objects: lifecycle, ScriptContext reference, globals, performance.
- [Script API (`tyrax::`)](script-api.md) — the C++ library every script can
  call: what the flow nodes do (objects, raycasts against the real collision
  boxes, sounds, events shared with graphs, save data, HUD, scenes) plus
  vectors, easing, random numbers and timers, with the project's names as
  typed constants (`tyrax::Sounds::Door`); `[[tyra::prop]]` public fields
  set per object in Properties.
- [Script cookbook](script-cookbook.md) - a working snippet for every
  script API helper, every kind of public field and every callback, section
  by section, each one a station of the playable script-cookbook example.
- [Script extensions](script-extensions.md) — folders of reusable scripts and
  flow nodes under `src/extensions/` that move between projects as a copy:
  manifest, portable `TYRAX_NAMESPACE_BEGIN` code, `include =` for a node's
  C++, the Extensions page and CLI, and the shipped *Essentials* library.
- [The Flow Graph window](flow-graph.md) — giving an object behaviour: the
  graph that follows the selection, the add-node search, compact nodes with an
  inspector, problems, Frame all / Tidy, and the live-debugging view.
- [Custom flow-graph nodes](custom-flow-nodes.md) — your own action nodes in
  `.flownode` text files: inline C++ or a real function with typed pins.
- [Streaming layers](streaming-layers.md) — GTA3-style interior streaming:
  layers the game loads and unloads at runtime.
- [World Facts](world-facts.md) — named, typed, documented game state in one
  catalog: fact types, four persistence tiers, queries, rules, live watch.
- [Endless scroller](endless-scroller.md) — the conveyor belt that tiles
  authored segments forever; the train-window level generator.
- [Two-player games](multiplayer.md) — shared or split screen, pad-2 hot-join,
  and what the second player costs.
- [Vehicles](vehicles.md) — model import, the Vehicle Editor, driving, sounds,
  damage, effects and verification.
- [Bring a vehicle from Blender into TyraX](blender-vehicle-modeling.md) — a
  short visual checklist for adapting an existing model, exporting it, and
  checking the import; the editable Ravager scene is an example.
- [NavMesh + NPC AI](navigation-ai.md) — the host-side navigation bake, A* on
  the EE, and the guard-wiring flow nodes.
- [Configurable buttons & keys](input-bindings.md) — named actions, binding
  presets, the in-game rebind menu, the On Action / On Key nodes.
- [Where the player starts](player-start.md) — position, starting height, and
  heading + pitch from the Player object's rotation; how to freeze the camera
  for a repeatable screenshot.
- [Player speeds: walk, run and sprint](player-speeds.md) — the three movement
  tiers of a Player object, how the stick's deflection ramps walk into run while
  the sprint button pins the top flat, and what an unset tier inherits.
- [Font Manager](font-manager.md) — the project's typefaces: a specimen over
  a scene, on black or drawn from the baked glyph atlas, the atlas itself with
  its VRAM cost, and the Display Text look (colour, shadow, palette depth).
- [Text icons (button glyphs in text)](text-icons.md) — `{{cross}}` /
  `{{action:jump}}` placeholders that draw pad glyphs inside any text.
- [Keyboard & mouse](keyboard-mouse.md) — USB keyboard and mouse on the
  console, editor-side preferences and the flow nodes.
- [Sound: voices, priority and who gets cut off](sound.md) — the SPU2's fixed
  voice budget and what happens when it runs out.
- [Reverb (rooms for the sound effects)](reverb.md) — the console's hardware
  reverb wired to an Area: presets, transitions, dry pockets.

**Generators & cinematics**

- [Procedural generation (scatter graphs)](procedural-generation.md) — the node
  graph that fills a region with instances and bakes them to ordinary chunk
  meshes; the PS2 never sees a graph.
- [Runtime procedural generation](procedural-runtime.md) — the same graph
  evaluated on the EE at load, plus Blocks Fill for block worlds.
- [Distant model impostors](impostors.md) - offline tree captures and distance-based model replacement.
- [Rendering directions](rendering-directions.md) - assessed priorities for a PS2 visual showcase.
- [Tree Generator](tree-generator.md) — procedural low-poly trees baked to
  ordinary `.obj` + textures.
- [Drone Generator (ambient music)](drone-generator.md) — the built-in ambient
  generator: signal chain, gliding chords, timeline automation, seamless loops.
- [Cutscenes](cutscenes.md) — the Cutscene Director (a full-height timeline with
  shots as clips and object tracks that open into channels and axes, per-channel
  keys, the shot over the key / sequence inspector) and its options: hiding
  the HUD (and the USE prompt with it), widescreen bars and fades, and skipping
  — instantly or through an authored confirmation screen.
- [Camera takes (phone-recorded 6DoF moves)](camera-takes.md) — importing a
  real ARKit camera move into a Cutscene Director track.
- [Phone camera (live viewfinder)](phone-camera.md) — the companion iOS app:
  live viewport stream on the phone, its pose driving the editor camera,
  recorded straight into keyframes.

**The game around the game**

- [Animated HUD](hud-animation.md) — live health/stamina/progress bars,
  per-element looped motion, show/hide transitions and one-shot effects.
- [Loading screens](loading-screens.md) — named screens with real progress
  bars, per-scene or project-default, and the start scene.
- [Credits rolls](credits.md) — scrolled or card-mode credits from a text file,
  and the VRAM budget that decides how long a roll can be.
- [Menu stylesheets](menu-styles.md) — a menu's look as a CSS-shaped
  `.menustyle` file, baked to sprites on the host.
- [Save Editor](save-editor.md) — memory card saves in one window: browser
  title, real 3D icon, slot sizes, save values, RAM checkpoints.

**Iterating on a running game**

- [Full-asset PS2 performance recheck](performance-hardware-recheck.md) — corrected
  hardware tests after detecting missing textures and models in agent fixtures.
- [Static submission batching](static-submission-batching.md) — the
  retained-stream ownership contract, safe resident-texture boundaries and the
  physical-PS2 measurements, image checks and eviction/pipeline stress behind
  bounded StaPip DMA submission.
- [Retained static geometry command data](retained-static-commands.md) — a
  wholly visible static bag's VU1 command block and the clipping constants are
  captured once and replayed with a memcpy, so only the MVP, the picked light
  and the visibility classification stay per-frame; why copying finished DMA
  tags is safe, and what invalidates a block.

- [The devkit, and its zero-cost promise](devkit.md) — the live channels, crash
  reporting, the VU1 inspector, and the release audit that PROVES a shipped ELF
  carries none of it.
- [Live Link (edit the running game)](live-link.md) — moves, recolors, adds and
  deletes streamed into the running game, no rebuild.
- [Live Logic (edit a flow graph with no rebuild)](live-logic.md) — the
  flow-graph interpreter debug builds carry, and what still needs a build.
- [Live Debugger (step through the running game's logic)](live-debugger.md) —
  breakpoints on flow nodes, pause/step, watches, the execution timeline.
- [Script debugger (GDB / VS Code in PCSX2)](script-debugger.md) — stop the
  running game on a line of a C++ script, step, read and change locals and
  fields, from VS Code's F5 or any GDB; a BREAK handler in the game, the
  editor's GDB server over PCSX2's PINE socket, no modified emulator.
- [The time machine (put the running game back)](time-machine.md) — periodic
  captures of everything the game mutates, pushed back on demand.
- [Remote Pad (hold the running game's controller)](remote-pad.md) — a
  clickable DualShock in the editor and a scriptable `--pad` CLI, no window
  focus needed anywhere.
- [devlink (the devkit's channel through the IOP)](devlink.md) — on a console,
  the IOP receives the editor's datagrams and leaves them in EE RAM, so a
  channel costs the game no network round trips; the plan for moving every
  devkit channel off `host:` files, and the Remote Pad as its first one.
- [Input recorder (record a session, perform it again)](input-replay.md) —
  every frame's input written to a small committable file, replayed over the top
  of a real controller; `--replay` exits 0 when the run reproduced exactly.
- [UI scripting (drive the editor without a human)](ui-scripting.md) —
  `--ui-script` clicks widgets by name, with assertions; where every unattended
  editor test starts.
- [The log panels (errors, warnings, verbose)](log-panels.md) — Output and
  Debug classify every line by severity, count them, and let you hide a level.
- [Running and debugging on a real PS2](ps2link-setup.md) — the one-time
  console setup for F6: our patched ps2link, flashing, ports, and a table of
  every failure message.
- [Disc layout](disc-layout.md) — what goes on the PS2 disc in which order,
  grouped by load stage, drag-to-reorder, the disc map, whether it fits a CD-R
  or DVD-5, and Export ISO.

**Team, AI & housekeeping**

- [Live collaboration sessions](collaboration.md) — multi-user editing over the
  LAN: join codes, what syncs, how conflicts resolve, the trust model.
- [The AI Assistant window](ai-chat.md) — the in-editor chat that answers from
  these very pages and edits the project with tools.
- [AI flow-graph generation](ai-flow-graph.md) — describe game logic in plain
  language, let a backend build the graph.
- [AI-agent CLI tools](ai-tools.md) — the headless commands that let an AI
  assistant inspect and modify a project without the GUI.
- [AI support in projects](ai-support.md) — the assistant guidance files
  installed into generated projects, and their ownership rule.
- [The VS Code extension](vscode-extension.md) — highlighting, snippets and
  validation for `.flownode` / `.screenfx`.
- [The start page, New Project and opening a project](start-page.md) — what
  the editor shows with nothing open: recent projects, the bundled examples
  opened as a copy, the setup checks, the New Project dialog and the loading
  card.
- [Editor Preferences](editor-preferences.md) — the machine-wide settings
  (theme, projects folder, PCSX2, ps2link IP, build backend, session name, AI
  backend, updates): seven pages, search, applied as you change them.
- [The editor's look: themes and the interface font](editor-theme.md) — the
  four themes (three of them PS2 nods), and why the choice is machine-global.
- [Project format versioning & migrations](format-versioning.md) — what happens
  when you open an older or newer project, `--migrate`, and the bump rules.
- [Installing TyraX and keeping it up to date](updates.md) — the Windows
  installer, the Linux tarball/`.deb`/`.rpm` and which of them can update
  itself, the layout they all lay down, the startup update check and how to
  switch it off, and how every push to `main` becomes a release.

Developer design docs (internals, not user guides):

- [Physical PS2 hardware timeline](hardware-profiler.md) — bounded RAM captures, hierarchical elapsed-time accounting, actual render jobs and compile-out/runtime observer controls; legacy editor view, HTML/Perfetto export and same-ELF startup ring control.
- [Hardware profiler findings](hardware-profiler-results.md) — seven full-asset physical PS2 controls separating host I/O, framebuffer depth, raster area and additional-pass costs.
- [VU1 arithmetic and DMA cache-flush cost](vu1-and-dma-cache-cost.md) — what a
  VU1 cycle per triangle is worth in frame time on real hardware, why ps2sdk's
  two cache primitives are both wrong for a DMA packet, and why neither answer
  is a reason to fork the SDK.
- [What one StaPip bag costs the EE on a PS2](stapip-bag-cost.md) — per-route
  and per-stage EE cost of one bag on a physical PS2, measured with COP0 laps
  and the EE PMU: 25 µs for a stamp, ~147 µs for a bag crossing the frustum,
  almost all of it cache misses. Covers the kept classification cut for the
  partial replay and the measured dead ends.
- [Data-oriented draw submission](dod-submission.md) — the plan and running
  record of the rebuild that makes StaPip read compact, contiguous per-draw
  records instead of scattered bag data (frame recording, stage-major flush,
  hot records, scratchpad streaming), phase by phase with PS2 measurements;
  since 2.12.0 the stamp record and stamp pass, their input epochs and the
  revision contract every new writer must keep; since 2.13.0 the crossing
  pass (crossing bags classified in one pre-pass and sent from a per-bag
  record).
- [Record renderer](record-renderer.md) - the rewrite of StaPip submission
  into a retained, record-based renderer: persistent draw records per
  drawable, changes reported by the game instead of every draw submitted,
  stage-major passes over contiguous records, multi-view reuse; phase by
  phase with its contract, verify builds and PS2 measurements.
- [Frame preparation audit](frame-prep-audit.md) — a stage-by-stage audit
  (2026-11-07) of where the EE still prepares a frame the PC way: who runs
  each stage, its data layout and measured cost, five ranked candidates with
  their skip-it probes, the PS2 tricks frame preparation does not use, and
  the stale "the EE clips" notes it corrected (clipping is VU1-only on the
  default `vu1` mode; physics does not use VU0).
- [How TyraX uses the PS2's hardware](ps2-hardware-utilisation.md) — what
  each unit (EE, VU0, VU1, GS, DMA channels, scratchpad, IOP) does in a
  gameplay frame, three rebuild directions priced on a physical PS2 (the frame
  recorder, VU1 clipping instead of EE classification, VU1 skinning) and the
  remaining projects ranked by the size of their prize.
- [The EE pays 147 cycles per triangle](ee-submission-rearchitecture.md) — the
  plan for the next round: why an immediate-mode static pipeline cannot reach
  60 Hz whatever its constants are, the baked VIF stream that would replace it,
  and what is already measured NOT to be the lever. The two bounding probes
  have now been RUN on hardware and both capped what they were aimed at:
  per-package frustum rejection buys more than it costs so the redesign must
  keep it, coarsening the classification is a net loss, and dropping
  `FlushCache` corrupted the picture even with the packet allocated uncached.
- [A baked VIF stream per mesh](baked-vif-stream.md) — the spike behind that
  plan's central change: the exact quadword layout of a package's pure-VIFcode
  block, why one DMA `REF` may replay it, the three facts that turn out to be
  bake-time (the GIFtag, the Z scale and the `MSCAL`), and the memory it costs
  — about as much again as the vertex arrays it duplicates.
- [The content version](bag-content-version.md) — the contract that unparked
  that spike, and the reason it is a TYPE rather than a rule. The baked
  stream's cache key could not see a caller re-shading per-vertex colours in
  place, because `bboxVersion` is a statement about the bounding box; the
  adversarial arm caught it 1 438 times, only while the camera moved. The
  generated game's arrays are now a `BagArray<T>` whose `data()` is const and
  whose every mutation stamps, so a write that forgets to invalidate does not
  compile — with a negative test that was falsified before it was believed, the
  one engine exception named rather than implied away, and the second caller
  the arm then found (the vehicle paint pass, `const_cast`-ing past the array).
- [The acceptance gate for a restructured static pipeline](baked-stream-acceptance-gate.md)
  — the gate every earlier renderer round used pins `packetFlushes`, and a run
  of packages under one `REF` tag cannot cross a flush boundary, so that gate
  pins the prize. This designs the replacement: a canonical, NOP-normalised hash
  of the word stream VIF1 actually receives, with texture mutations interleaved,
  plus byte-identical pixels over a pose sweep — why the VU1 packet tap is the
  right seam but the wrong shape, and the one hole (DMA lifetime on a frozen
  fixture, which PCSX2 cannot see at all) that no gate on this fixture closes.
- [Does the renderer work generalise?](engine-performance-on-a-second-map.md) —
  the control for six rounds of performance work driven by one scene: a second
  map with no content in common gains 8.9% of its work from the same engine.
- [Attributing render submission](render-submission-attribution.md) — the
  opt-in counters that close the gap between the static pipeline's three
  telemetry brackets and the whole `beginFrame`..`endFrame` block, what the
  unmeasured remainder turned out to be, and what the hooks themselves cost.
  Round two splits `bounds` and the package-creation box the same way: it
  exonerates the bbox cacher, prices a caller's per-frame `bboxVersion` bump at
  0.618 ms, and finds 22% of `bounds` in a per-bag fan-out to thirty-two
  qbuffers that reads as three stores.
- [Not re-baking wheels that did not move](wheel-rebake-skip.md) — the vehicle
  wheel batch keeps the vertices of a rig whose inputs did not change and stops
  bumping `bboxVersion` when its buffer is byte-identical, plus the fixture
  hazard that makes a parked benchmark flatter any skip-when-unchanged change.
  Since 2026-10-13 each batch owns its bag (stamps), and a MOVING car's wheels
  ride a matrix over an immutable local array (-0.8 ms on the PS2 night drive).
- [Profiling the generated game](profiling.md) — the built-in frame profiler,
  the COP0 deep-dive technique, and the frame-timing rig.
- [Emulator captures](emulator-captures.md) — unattended PCSX2 savestates and
  GS dumps from a private emulator instance (no focus, no global input), the
  analysers that read them (GS buffer formats, dithering, fill per target, DMA
  chains left in EE RAM), and a 60 Hz commercial title's measured frame shape
  as a yardstick.
- [The VU framework](vu-framework.md) — describe a microprogram in C++,
  generate both sides, run it in the host simulator with no PS2.
- [VU0 macro mode: the engine's SIMD math](vu0-macro-mode.md) — why GCC never
  vectorizes for the EE, the operand rules that keep a hand-written COP2 block
  from being miscompiled once it is inlined, the VU0 register conventions, what
  inlining `Vec4`/`M4x4` measured, the MMI 128-bit helpers, and a VU0 frustum
  kernel that was measured and not built.
- [Authoring VU programs](vu-authoring.md) — composing VU1 programs and VU0
  kernels out of stages, no assembly.
- [The native PS2 toolchain](native-toolchain.md) — the default Docker-free
  build, first-run setup, caches, vendored sources, licences and Docker fallback,
  plus the game's C++ standard, extra compiler/linker flags and `user.mk`.
- [The toolchain image](toolchain-image.md) — where the optional Docker image is
  compiled in comes from, and the long measured account of replacing Sony's
  unlicensed `vcl` with `openvcl` so the image can be published at all:
  seventeen miscompiles, what each one broke, and the VU1 latencies measured on
  a real console rather than assumed.
- [What to send upstream to openvcl](upstream-openvcl.md) — the openvcl defects
  that work found, each with the mechanism and a reproducer that fires on the
  stock commit, plus the density flags, ready to hand over.
- [VU1 clipping and the guard band](vu1-clipping.md) — how the static pipeline
  routes geometry between the cull and clip programs, why edge-of-screen
  geometry needs no clipping at all (the GS scissor crops it), and the measured
  cost of getting that decision wrong.
- [GS VRAM residency](gs-vram.md) — where the 4 MB goes, 16-bit frame buffers
  and dithering, the hybrid mode (draw 32-bit, show a dithered 16-bit copy,
  optionally queued through two display buffers), what a texture really costs, the texture heap and its eviction
  policy, the residency census that names what is resident, the Motor District
  garage inventory, measured before/after numbers.
- [Frame extrapolation](frame-extrapolation.md) — synthesising an extra frame
  by re-drawing the last one under a newer camera: 25 Hz world, 50 Hz picture.
- [Frame pacing](frame-pacing.md) — the vsync cliff and the triple-buffered
  present that removes it.
- [A binary format for static models (.tmdl) + static mesh LODs](static-model-format-plan.md) —
  the design behind the format; the user guide is [model-pipeline.md](model-pipeline.md).

## Object groups

[Object groups](object-groups.md) keep assemblies together for selection, rigid transforms, independent copying, deletion and ungrouping.

## Editor viewport performance

[Editor viewport performance](editor-performance.md) explains conservative offscreen model rejection and how to compare navigation costs without changing visual quality.

## TyraX2 frame pipeline

[Frame pipeline flow nodes](frame-pipeline-flow-nodes.md) expose a deferred setter and a getter for the engine request. Requests apply before the next frame, repeated values skip the engine setter, and compatibility fallback can keep overlap inactive. Both nodes require a game rebuild.

[TyraX2](tyrax2.md) documents the ordered frame recorder: one native VIF1
chain per frame, two owned banks so the EE prepares frame N while VU1/GS draw
frame N-1, the compatibility and overflow fences that fall back to synchronous
submission, and how projects opt in or out (enabled for new projects since
1.171.0).

## TyraX2 performance investigation (closed)

From late September to October 2026 a long series of experiments tried to get
Vehicle Playground and Motor District to a stable 60 fps on a real PS2. The
investigation is closed. Its main finding is that the frame is EE-bound: the
cost is per-bag, per-frame preparation on the EE and runtime lighting of
static content, while VU1 is idle for about half of each frame. The changes
that paid off are now in the engine and the generated game; the rest were
measured and rejected. The [backlog](backlog.md#tyrax2-performance-investigation-closed-2026-10-22)
summarises the outcome and the pitfalls. The raw evidence (fixtures, logs,
captures, measurement files and the lab scripts) was removed from the
repository when the investigation closed and is only in git history. The
write-ups below are kept for reference:

- [Architecture audit (2026-10-20)](tyrax2-architecture-audit-2026-10-20.md) - the best single summary: where the frame worked "the PC way", and what was shipped or rejected for each item.
- [Architecture audit, EE submission items](tyrax2-arch-audit-ee-submission-2026-10-20.md) - the four audit items about how the EE submits packets.
- [Investigation register](tyrax2-performance-investigation.md) - the running decision log of questions asked and answered.
- [Closeout](tyrax2-closeout.md) - final checks of the dynamic-light receiver option, night dressing and motion/portal cadence.
- [Critical path and VU offload](tyrax2-critical-path.md) - why the daytime drive still misses refreshes, and why no single EE, VU or GS bottleneck explains it.
- [Offline world compilation](tyrax2-offline-world.md) - exporting terrain geometry and materials before gameplay; too small a gain to adopt.
- [Offline final VIF geometry](tyrax2-offline-vif.md) - building final terrain packets before gameplay; about 0.05 ms saved for 2.8 MB of tables.
- [Night EE investigation](tyrax2-night-ee-2026-10-12.md) - where the EE spends the night frame, and the generic per-bag work that was trimmed.
- [Scene work audit](tyrax2-scene-work-audit.md) - what Vehicle Playground asks the renderer to do per owner, view and pass.
- [Scene preparation isolation](tyrax2-scene-isolation.md) - a frozen scene's full render path versus its EE packet preparation alone.
- [EE preparation and VU0](tyrax2-ee-vu0.md) - snapshot, conversion and wait attribution, and what VU0 already does.
- [EE performance audit (2026-10-05)](tyrax2-ee-performance-audit-2026-10-05.md) - a source audit of EE preparation hot spots.
- [PCSX2 debugger execution map](tyrax2-pcsx2-debugger.md) - using the emulator's debugger to pick suspects before measuring on a PS2.
- [Selected physical scopes](tyrax2-minimal-scopes.md) - timing terrain, wheels and Core preparation on a PS2.
- [Batch, texture and program scopes](tyrax2-batch-texture-scopes-2026-10-04.md) - the cost of per-bag texture and program setup.
- [Core prefix partition](tyrax2-core-prefix-partition.md) - splitting the static renderer's preparation prefix into parts.
- [Core preparation experiments](tyrax2-core-preparation-experiments.md) - matrix-key and clip-plane shortcuts; none kept.
- [Producer attribution](tyrax2-producer-attribution.md) - which scene producer creates the most renderer work (terrain).
- [Terrain strip subranges](tyrax2-strip-subranges.md) - sending only the visible part of a terrain strip; shipped in 1.173.2.
- [Coarse native-strip submission](tyrax2-coarse-strip-2026-10-11.md) - coarse routing of partial strips; measured, kept private.
- [Prepared world stream](tyrax2-world-stream-2026-10-11.md) - precompiled world geometry with live uniforms; correct but not promoted.
- [Fixed-view static batch plans](tyrax2-static-plan.md) - reusing static batch decisions for a fixed view; hundredths of a millisecond.
- [Full-throttle vehicle trial](tyrax2-full-throttle.md) - the driving workload behind partial baked replay and the expansion cache (shipped 1.173.1).
- [Vehicle-free camera rotation census](tyrax2-motion-census.md) - whether camera rotation alone increases EE work.
- [Parked vehicle reflection turn](tyrax2-reflection-turn.md) - reflection cost while the camera turns around a parked car, and a VU paint prepass.
- [Road-free reflection isolation](tyrax2-road-free-reflections.md) - reflection capture cost with roads removed.
- [Road-free hitch](tyrax2-road-free-hitch.md) - the ground-shadow texture loads inside the frame that caused a 40 ms hitch.
- [Interrupted-PC sampling](tyrax2-pc-sampling-2026-10-11.md) - sampling the EE program counter on a PS2 to see where time goes.
- [Hybrid double/triple buffering](tyrax2-hybrid-triple-2026-10-11.md) - triple buffering improves cadence but not EE work.
- [Ready-presentation](tyrax2-ready-present-2026-10-11.md) - publishing a finished frame early; slower, rejected.
- [Paint offload under triple buffering](tyrax2-paint-triple-2026-10-11.md) - VU paint combined with triple buffering.
- [Automatic interleave attribution](tyrax2-interleave.md) - how the draw-order selector must sample under the frame pipeline.
- [Joint night ablation](tyrax2-night-ablation.md) - removing night effect families to see what the night frame costs.
- [Night producers](tyrax2-night-producers.md) - which night preparation scopes are actually active while driving.
- [Night-shift follow-ups](tyrax2-night-shift.md) - cycle reuse, object-data attribution and light-result reuse; all too small.
- [Fixed-hour day/night clock](tyrax2-paused-clock.md) - pausing the clock at a fixed hour instead of overwriting it every frame.
- [Sky retint](tyrax2-sky-retint.md) - keeping sky geometry when only its colours change (about 0.8 ms at night).
- [Player-only light receivers](tyrax2-player-light-receivers.md) - the experiment behind the public receiver option.
- [Far-light gate](tyrax2-far-light-gate.md) - rejecting distant lights early; slower, rejected.
- [Main-only night batching](tyrax2-main11-batch.md) - batching the eleven night-only boxes; the batches never activated.
- [Pool2 colour table](tyrax2-pool2-colors.md) and [Pool2 EE producer](tyrax2-pool2-ee-producer.md) - light-pool colour representations; small gains, kept private.
- [Pool lattice](tyrax2-pool-lattice.md) - shared-grid light pools; slower.
- [GS SPRITE coronas](tyrax2-gs-sprite-coronas.md) - drawing coronas as GS sprites; within drift.
- [Unconventional experiments](tyrax2-wild-experiments.md) - a fifteen-idea review, including frustum planes on VU0.
- [Claude proposal trials](tyrax2-claude-trials.md) - validation bypass and owned TEX1 preparation; not promoted.
- [Scratchpad staging](tyrax2-spr-staging.md) and [SPR/CALL runtime trials](tyrax2-spr-call-runtime-2026-10-04.md) - scratchpad staging and CALL/RET replay; both slower on hardware.
- [Lab cleanup (2026-10-12)](tyrax2-lab-cleanup-2026-10-12.md) - what was removed from the separate lab checkout.
