# Implementation roadmap

The [current build and controls](../../README.md#run-the-development-build) and [IM-030–034 results](base-final.md) supersede earlier status notes below. The historical entries retain the dependencies and limitations known at each milestone.

The historical RE-001 through RE-009 investigations remain indexed in the [research status](../research-status.md). The proposed IM sequence follows the fixed-pose level-000 design in [RE-009](vortex-rendering.md). VORTEX-ARCH-001 governs engine changes. Ordinary API extensions within the authorized owner and scope proceed under the existing authorization. Structural decisions outside that authorization require owner review.

## Architecture review

Apply [ARCH-013 third-game acceptance](../../../VortexEngine/docs/architecture-contract.md#third-game-acceptance-arch-020) in the selected sibling checkout, or the same section of the installed contract. The [ARCH-020 implementation record](../../../VortexEngine/docs/arch-020.md) describes the previous integration. For VORTEX-ARCH-021 see [current WoE ownership](#current-ownership) and the [cross-project verification matrix](../../../VortexEngine/docs/arch-021.md).

Resolve the checkout selected by [the dependency declaration](../../cmake/Vortex.cmake) and the configured FetchContent override. Open its `docs/architecture-contract.md`. Read the selected VORTEX-ARCH-001 in full, through its final section. At entry, record its revision or fingerprint, local changes, the production caller and the owner of the whole mechanism and its coordination. At closure, trace each equivalent route to its executor and resource release. Cite the real calls, replaced or remaining code, focused tests and any scoped ARCH-014 exception. Report COMPLIANT, REQUIRES CORRECTION, INSUFFICIENT EVIDENCE, or REQUIRES STRUCTURAL DECISION. Report missing local instructions or broken references. This versioned entry also applies when private agent files are unavailable.

### ARCH-019A verification (historical)

Self-review of WoE `280629a` with the sibling Vortex source at the pin `6636430` and local instruction changes. Both findings require ordinary corrections in existing owners.

| Behaviour | Production evidence | Architectural verdict |
|---|---|---|
| Leading-edge collision | [Player movement and projectile terrain](../../src/player/collision.cpp) call `clear_terrain`. [Actor motion](../../src/world/actor_motion.cpp) calls the same edge probe (`src/world/passage_probe.h` at `280629a`) from `Level::step_actor`. WoE interprets A9 and supplies footprints. The game also splits the edge, sequences callbacks and stops after a veto. | **REQUIRES CORRECTION**. The spatial query belongs in Vortex. The Release checks `actor_motion_dos` and `projectiles_cpu_dos` passed. |
| Intermediate indexed GPU target | [LevelRenderer](../../src/render/level_renderer.cpp) constructs [GpuScene](../../src/integration/gpu_scene.cpp). Its constructor creates `indexTarget_`, `draw` submits to it and samples it during palette resolution, and the destructor releases it. The caller supplies a separate output target. | **REQUIRES CORRECTION**. The GPU backend owns intermediate resource lifetime and reusable pass coordination. WoE selects the DAC. The Release check `combat_lighting_metal` passed. |

### ARCH-019B integration (historical)

Self-review of working trees based on WoE `280629a`, Extremis `f1dd755` and Vortex `6636430`. Both games use the sibling engine checkout. The selected contract includes the ARCH-019A instructions (SHA-256 `efd4ad39c39ac7027225f046a1e57038dbf4ecf3f1be45741c8abef8bb96326f`). The built engine manifest fingerprint is `84c11e30c53ff5a745303353f7669abe7f15a17101ab22f6409234e490f028ec`. The two findings above describe the entry state. The remaining entry paths were the door group and connection-word updates, sampled sequence loops, A0 preparation and timed programs, and the two games’ projectile traversal loops.

| Mechanism and verdict | WoE production path | Extremis production path and ownership evidence |
|---|---|---|
| Doors — **COMPLIANT** | [LevelDoors](../../src/world/doors.cpp) decodes links, padlocks, proximity and A9 writes. Vortex `OpeningGroups` binds shared leaves, advances, holds, reverses and publishes transitions. | `closedDoors → pairOpeningFaces` rejects ambiguous pairs. `DoorControl::updateDoors → OpeningGeometry::update` advances the packed states and publishes barriers and retracted faces. The game specifies the phase thresholds. |
| Animation — **COMPLIANT** | [Level::sample_animations](../../src/world/level.cpp) selects the sampled bindings of native records. Vortex advances the batch. [HudPanelPlayback](../../src/render/hud_panel_playback.h) supplies the DOS phase tables to `SampledPhaseBank`. | `ItemSession::animate → FramePlayback` delivers completion. Decorative and material clocks, actor cycles, reverse movement and cinematic frame endpoints use Vortex. Sprite choices, ANM decoding, voice cues and the ordering of campaign stages belong to the games. |
| Lighting — **COMPLIANT** | `Level::prepare_lighting → prepareIndexedLightGrid` copies pitched A0 and applies ordered emitters. [CombatLighting](../../src/resources/combat_lighting.cpp) supplies the DOS delays, masks and DAC writes to `advanceFrameTracks`. | `lampTint → firstSquareEmitter` selects the first eligible lamp in sector order. Extremis supplies its radius, attenuation and color. The ports share neither lighting tables nor a mandatory lighting model. |
| Projectiles — **COMPLIANT** | [Projectiles::advance](../../src/player/projectiles.cpp) supplies guidance, target priority and impact consequences to `advanceFlights`, which retains the line error and owns substeps, expiry and retirement. | `WeaponFire::update → FixedFrameClock → ProjectileSlots::advanceRays` uses stable slots and continuous contact distances. The game queues the last impact sprite and selects when leaving the view retires a shot. |
| Navigation and collision — **COMPLIANT** | [Player/projectile collision](../../src/player/collision.cpp) and [actor motion](../../src/world/actor_motion.cpp) call `GridContact` for split-edge traversal and diagonal contact. The local probe was deleted. Actor sight selects origin or destination sampling for the Vortex integer cell traversal. | Player and enemy proposals use `slideCircle`, local broad-phase bounds and directed clearance. Player passage across successive sectors uses `blockedAlongSegment`; polygon lookup uses `locatePolygon`. The native sector words and correction distances stay in the port. |
| GPU resolution — **COMPLIANT** | [LevelRenderer](../../src/render/level_renderer.cpp) passes its destination through [GpuScene](../../src/integration/gpu_scene.cpp) to `PreparedSpanScene::submitIndexed`. The backend allocates, resizes and releases the intermediate texture and submits both passes. | `GpuView::present` consumes the resolved color target from `SceneRenderer` with `OverlayPass::draw`. This color path needs no intermediate index texture. |

`vortex_simulation_mechanisms` exercises the portable public API independently of both games. `vortex_scene_residency` reads back the entire indexed resolve after palette changes, rejected input and resizing. Debug and Release CTest each passed 77 WoE, 77 Extremis (original assets and both arrival frame references), and 28 Vortex with Metal. Release Vortex with SDL and GPU disabled passed 21 tests. All six standalone Metal verifiers passed their thresholds. An external CMake client built and ran against installed Core on macOS arm64 and x86_64 (Rosetta). The independent mechanism cases also passed AddressSanitizer and UndefinedBehaviorSanitizer. An initial Extremis audio volume test failed once, then passed in isolation and in the final suites. WoE's 30 world captures match the pre-extraction executable byte for byte and the CPU/Metal suite compares their RGBA pixels at scales 1–5. All 93 files in the IM-021E checksum list passed.

ARCH-019B selected the working Vortex source with `-DFETCHCONTENT_SOURCE_DIR_VORTEX=/path/to/VortexEngine` for WoE and `-DEXTREMIS_VORTEX_SOURCE_DIR=/path/to/VortexEngine` for Extremis. Both source pins at that milestone predated those APIs. No structural decision or temporary ARCH-014 exception was needed.

## Milestones

| Milestone | Deliverable and check |
|---|---|
| IM-001 | Complete. Portable build, SDL window, Vortex framebuffer and CTest startup check. |
| IM-002 | Complete. Native C++17 RSC reader. All 309 reference entries and payload digests match the local manifest. |
| IM-003 | Complete. Native level reader and decompressor verified byte for byte against the RE-006 Python decoder for levels 000–00B. |
| IM-004 | Complete. Indexed LIB textures and the initial normal palette. IM-003 covers map layout and attributes. |
| IM-005 | Complete. Original fixed-pose camera and full-detail column rays, checked against level 000 and the normal driver tables. |
| IM-006 | Complete in the local Vortex checkout. Ordered grid intervals and batched ray queries verified with Extremis RE. |
| IM-007 | Complete. Fixed-pose primary walls and inset hits in level 000, original projection, base palette and SDL3 presentation. |
| IM-008 | Complete. Textured horizontal planes of level 000, visible zero-ceiling mask and pooled row traversal. |
| IM-009 | Complete. Indexed level panorama through the IM-008 ceiling mask, with resting height, heading and original horizontal wrap. |
| IM-010 | Complete. Secondary upper faces, multi-depth CPU composition and two selectable validation poses. |
| IM-011 | Closed. Three unshaded DOS viewports match. The exact inset depth tie and the original HUD coverage of SKY-001 are verified. |
| IM-012 | Closed. Persistent CPU and GPU renderers validated at five internal resolutions. |
| IM-013 | Parallel rendering and performance validation. Check serial parity and Extremis compatibility. |

## Building the reconstruction

See [installation and file search](../../README.md#install-from-a-package) and [distribution and video issues](issues.md). Use CMake 3.21 or later, a C++17 compiler and an SDL 3.4 or newer development package discoverable by CMake. Set `CMAKE_PREFIX_PATH` to the SDL3 installation prefix if needed.

The [FetchContent declaration](../../cmake/Vortex.cmake) pins Vortex at `ff82b85eeefd87801625bf3c86aae8f30bf57dd7`, including FM synthesis and partial atlas replacement. For a local override set `FETCHCONTENT_SOURCE_DIR_VORTEX` to the sibling checkout root and check the resolved path in the build's `CMakeCache.txt`. Configuration stops if required headers are missing.

Run these commands from the WoE root with a single-configuration generator on macOS or Linux.

```sh
cmake -S . -B build/Debug -DCMAKE_BUILD_TYPE=Debug -DFETCHCONTENT_SOURCE_DIR_VORTEX:PATH="$PWD/../VortexEngine"
cmake --build build/Debug --parallel
ctest --test-dir build/Debug --output-on-failure
./build/Debug/WrathOfEarthRE
```

Replace Debug with Release throughout for the optimized build. Add `-DVORTEX_ENABLE_GPU=ON` at configuration for the GPU path. Original-data tests require the local game files and some comparisons require private captures. Check the registered cases with `ctest --test-dir build/Debug -N`.

For Visual Studio on Windows use PowerShell from the WoE root.

```powershell
cmake -S . -B build/vs "-DFETCHCONTENT_SOURCE_DIR_VORTEX:PATH=$(Resolve-Path ../VortexEngine)"
cmake --build build/vs --config Debug
ctest --test-dir build/vs -C Debug --output-on-failure
.\build\vs\Debug\WrathOfEarthRE.exe
```

Earlier builds used different revisions. IM-011 used Vortex `acf4e69ff634ea7b9f10ce2f47d09f91136d737d`. IM-019C required local integer-line and inset-overlay extensions over its published pin.

## Current ownership

In VORTEX-ARCH-021, [`run`](../../src/app/main.cpp) owns the [campaign](../../src/app/campaign.h) containing [`PlayLevel`](../../src/app/play_level.h) and drives simulation and presentation. WoE selects the order of game events, reads native records and applies their rules. See the [module map](#arch-001-to-arch-003--current-module-ownership) and [renderer trace](vortex-rendering.md#prepared-world-rendering-arch-017).

| WoE entry | Vortex mechanism and game policy | Focused WoE CTest cases |
|---|---|---|
| [`update_play_input`](../../src/app/play_input.cpp) and [`HudSession`](../../src/app/hud_session.cpp) | `SDLInput::pumpTimed` dispatches timed controls and focus resets. `ModalKeyboard`, `RelativeAxis` and `Pointer` retain state. WoE maps events to actions and chooses the active visor regions. | `play_input`, `hud_script_session` |
| [`PlayerMotion::update`](../../src/player/player_motion.cpp) and [`Level::step_actor`](../../src/world/actor_motion.cpp) | `ChannelMotion::advance` interleaves player steps and drift. `ActorGrid::move` updates the level's occupancy grid. `GridContact` and `GridOccupancy::firstWithin` evaluate [terrain](../../src/player/collision.cpp) and [occupants](../../src/world/level.cpp) with WoE's A9 rules and footprints. | `player_motion_collision`, `player_special_motion`, `actor_motion_dos` |
| [`LevelDoors`](../../src/world/doors.cpp) and [panel scripts](../../src/world/level_script.cpp) | `OpeningGroups::addChain`, `request`, `accrue` and `sample` coordinate linked leaves. Scripts use `visitOpeningChain`. WoE decodes the links, enforces locks and applies passage changes to A9. Rendering reads the same group poses. | `doors_dos_50_51`, `doors_dos_collision`, `wall_interaction_dos` |
| [`WeaponSight::update` and `Projectiles::advance`](../../src/player/projectiles.cpp) | `TargetLocks::acquire` tracks eligible candidates. One [level-local pool](../../src/world/projectiles.h) uses `DirectedProjectiles::launch` for actors and `launchBatch` for player and floor launches. Vortex advances contacts and impact frames. WoE supplies guidance, eligibility and damage. [Sprite selection](../../src/render/sprites/level_sprites.cpp) calls `publish`. Only a successful presentation of a redrawn world calls `presented`. | `projectiles_cpu_dos`, `projectiles_metal`, `combat_damage_dos` |
| [GameAudio](../../src/app/game_audio.cpp) and [SoundBank](../../src/resources/sound_bank.cpp) | WoE decodes the original data, selects cues and enforces the DOS block boundary and final quantization. Vortex ChannelMixer mixes the four voices and OutputStream owns SDL playback. | `audio_mix_dos`, `audio_events_dos`, `audio_device_sdl` |
| [Music](../../src/resources/music.cpp) and [PlaySimulation](../../src/app/play_input.cpp) | WoE decodes the seven lines and selects music. [FmSynth](../../../VortexEngine/include/vortex/audio/fm.h) clocks register writes and combines FM and PCM for the existing GameAudio stream. | `music_dos`, `audio_mix_dos`, `campaign_endings`, `campaign_endings_metal` |

The test column identifies coverage. At ARCH-021 closure the local build passed 63 CPU and SDL cases in Release, Debug and Debug with ASan and UBSan. Both GPU builds compiled. The 14 device cases awaited a Metal display at that point. [IM-028B](#im-028b--audio-en-partida) records the current CPU, Metal and audio checks.

### C++17 maintenance

The [shared C++17 guide](../../../VortexEngine/docs/cpp17.md) applies to production and tests. The following checks protect contracts that are easy to lose during maintenance.

| Contract | Implementation and regression |
|---|---|
| Stream width and field order | [CodeReader](../../src/resources/level_stream.cpp) consumes width changes for both decoding and skipping. [DOS record reads](../../src/resources/dos_data.h) assemble unaligned fields in little-endian order. `level_synthetic` tests partial records, reset codes, nested branches and retry after a failed event. |
| Simulation order | [PlaySimulation](../../src/app/play_input.cpp) retains actor, script and environment order. [Actor decisions](../../src/world/actor_decision.cpp) use separate gameplay and heading cursors. `actor_decisions_dos`, `actor_motion_dos` and `play_input` cover cursor positions, door waits and frame cadence. |
| Display lifetime | [LevelRenderer](../../src/render/level_renderer.cpp) prepares one indexed scene for Vortex CPU and GPU execution. In [run](../../src/app/main.cpp) the scene and frame targets go out of scope before the display. The outer entry point closes SDL even on an argument error. `panorama_reference`, `hud_instrument_bounds`, `campaign_endings` and `level_transition_lifetime` exercise output extents, retry, page ownership and level changes. |

The [test digests](../../tests/reference_digest.h) distinguish RGB, palette indices and HUD crops. A crop can contain 256 to represent an untouched pixel. Only the four-plane reference in [first_person_weapon.cpp](../../tests/first_person_weapon.cpp) maps that sentinel to the DOS clear value. Expected hashes remain in the individual tests.

## IM-001 source ownership and validation (historical snapshot)

- `src/app/` owns SDL video, window events, texture upload and presentation. The resizable window starts at 768 × 492 and letterboxes the logical viewport. Close the window to exit, or pass `--smoke-test` to present one frame and exit.
- `src/geometry/viewport.h` defines the 256 × 164 logical scene size from RE-008. `src/resources/` owns the independent woe_resources library. Private data resides under `original/`.
- `src/integration/` links the public Vortex::CPU target. It owns the RGBA8888 pixel vector and initializes a black frame with Vortex's packOpaqueRgb and first_person::fillBackground. These interfaces are defined in vortex/core/graphics/color.h and vortex/render/first_person/scene_renderer.h.
- `tests/` checks frame dimensions, length and pixel contents. CTest also runs the application with SDL's dummy video driver and software renderer.

Verified locally on macOS with AppleClang 21 and the pinned local Vortex checkout. Both CTest cases passed in Debug and Release. The Debug executable presented one frame and exited successfully with the native video driver. Windows and Linux execution and DOS frame comparisons remain pending.

## IM-002 validation

The [reader API](../../src/resources/rsc_archive.h) preserves directory order and opaque metadata. Case-sensitive names and bounded reads follow the RE-001 through RE-003 findings linked from the research status. Callers supply a resource-relative position for each partial read.

CTest runs `rsc_archive` with synthetic fixtures, including an archive truncated after opening. When `original/WOE.RSC` and `research/extracted/rsc_extracted/manifest.json` exist at configure time, CTest also registers `rsc_manifest` using Python 3. It compares all 309 directory records in order and hashes every payload read by name. Both tests and the two IM-001 tests passed locally in Debug and Release on macOS.

## IM-003 validation

`woe::Level::load(archive, number, library_size)` reads through IM-002, decodes through the first end code and retains both the complete RSC entry and the decoded bytes. The two RE-006 blocks occupy the first 0x29C00 bytes. Additional bytes remain opaque. The reader checks cell and plane indices, and checks each present library reference for alignment and full 4096-byte coverage within the supplied LIB size. Native safety limits are 32-bit dictionary codes and 16 MiB of decoded output per level.

Run CTest as above. With the reference WOE.RSC and WOE.LIB under `original/` at configure time, `level_reference` compares the complete first stream against `tools/verify_re006.py`, checks its end position in decoded bytes, then checks every attribute and library slot. All twelve streams produced 201762 bytes each. `level_synthetic` exercises control codes, dictionary expansion, malformed inputs and accessor bounds. All six CTest cases passed locally in Debug and Release.

## IM-004 validation

`TextureLibrary::read(level, slot)` returns an optional 4096-byte indexed texture. Wall access takes a column and row. Plane access takes the original 16-bit SI and DI coordinates. `NormalPalette::load` uses IM-002 for H4.PCX and reads the default 45-component ramp at offset 0x117C3 of the reference WOE.EXE. It exposes the initial 6-bit DAC triples and rounded RGB8 values. Source evidence and file revisions are recorded in [LIB-004 and LIB-005](../original/woe-lib.md#lib-004--indexed-surface-textures-re-005-library-investigation).

CTest requires Python 3 for the synthetic graphics fixtures. With the three original files and the private RE-005/007 Python tool under `research/levels/`, `graphics_reference` also requires Pillow. It compares all 254 level-000 blocks in stored, wall and plane order, checks all 256 palette entries, and reads every active slot across all twelve levels. All eight CTest cases passed locally in Debug and Release.

## IM-005 validation

`initial_camera_pose(level)` reads the decoded loader fields.
`CameraProjection::load(archive).rays(pose)` returns 256 left-to-right
headings and signed 16.16 direction pairs sharing the supplied origin.
The game owns both lookups. A future Vortex caller can consume each
direction with that origin. The SDL smoke frame still exercises presentation.

CTest runs `camera_synthetic` with independent table values and
`camera_reference` with the reference archive and LIB. Both compare
every column at quadrant boundaries and across wraparound. The reference
case also checks the loader pose and its full ray set against N_SETUP.DRV.
See the [original camera evidence](../systems/normal-renderer.md#level-000-load-time-pose).

## IM-006 validation

Vortex adds `GridRayTraversal::next` and `RenderWorkers::visitGridRays`.
Each cursor returns cell coordinates, entry and exit face masks and both
ray parameters. Consumers can call `intersectPreparedRay` within the
interval and stop independently. Both DDA paths share slab clipping.
The existing raycast object file was byte-identical across Release builds.

Vortex CTest passed 5/5 in Debug and Release, including axial rays, corner
ties, map edges, interior hits and exact interval parity with 1 and 4 workers.
Extremis tests used isolated Release builds of commit `b8ada5d` against
Vortex `9492fc8` before and after the patch. A second pair included the
local Extremis edits and its additional engine modules. The campaign
`raycast_benchmark GAME.LAB check` matched 2,469,600 hits on 30 levels
with the patched reference engine.

| Release CPU/software check | Reference | Patched |
|---|---:|---:|
| Fixed-camera frame, 1 thread | 0.604 ms | 0.608 ms |
| Fixed-camera frame, 8 threads | 0.296 ms | 0.297 ms |
| Extremis render_benchmark, median of 16 scenario p50s | 1.012 ms | 1.016 ms |
| Plane benchmark, median of 21 scenario medians | 95.73 µs | 96.14 µs |

Fixed-camera values are medians over four 960 × 600 views (initial and
+0.57 rad on levels 1 and 23), using three runs of 80 timed frames per
view after ten warmups. All four builds and both worker settings produced
byte-identical RGBA output (combined SHA-256
`9b717be53979d01d2ae30cc8dc9fe74644c75e543937f48b1bc43145a18b4bd0`).
The 21 plane outputs also matched byte for byte. Local-worktree fixed-frame
medians were 0.605/0.601 ms serial and 0.296/0.297 ms with eight workers
(before/after). Private probe source and timings are in
`research/validation/im006/`. Measurements cover software presentation on
this Mac. DOS traversal parity and the game adapter remain open.

## IM-007 fixed-pose primary walls

From the repository root run `./build/Release/WrathOfEarthRE`. The app reads
WOE.RSC, WOE.LIB and WOE.EXE from `original/`. The default Vortex pool and
`--serial` process the same 256 IM-005 rays. Each cursor writes one hit.
WoE applies the original generated column sampler after the synchronous batch.
Vortex's general wall raster applies distance shading. The fixed-pose adapter
uses the DOS paired writes and indexed base colours in the Vortex framebuffer.

The IM-011 capture confirms 253 direct A4=3 hits and three A4=2 hits on cell
(58,110), columns 136–138. Class 1 uses phase zero for this load-time view.
The tests exercise its selector separately. Run `ctest --test-dir build/Debug
-R primary --output-on-failure` for contacts, appearance, projected pixels
and byte-for-byte serial/four-thread comparison. To repeat the private
capture, pass `--smoke-test --capture research/validation/im007.bmp`.

| Column | Hit cell | Entry face of wall | DOS depth | Historical IM-007 depth |
|---:|---|---|---:|---:|
| 0 | 50,127 | min Y | 942751 | 942432 |
| 128 | 54,114 | min X | 1476299 | 1475436 |
| 137 | 58,110 | inset min X | 1826023 | 1824977 |
| 255 | 38,114 | max Y | 518576 | 518835 |

Depths are raw 16.16. The DOS values are static calculations at the named
faces. To reproduce, read the 1024 signed dwords starting at N_SETUP.DRV
72DBh. With camera basis (59583, −27200), reproduce the signed products
and arithmetic shifts in N_NORM 54B1–550D (column 0) or 6A4C–6AAC
(other rows). Scale the first step by the remaining cell fraction, add
whole axis steps to the named plane and add a quarter step for the inset.
The along-face coordinate uses the corresponding tangent from the same
table. Vortex instead intersects the IM-005 direction and projects the
displacement onto the camera basis. The four measured differences preserve
the same reciprocal scale. IM-011 supersedes this historical comparison for the captured poses.

## IM-008 horizontal planes

The same CPU RenderWorkers instance traces primary rays, synchronizes, then
walks horizontal scanlines as ordered grid intervals. Each row task owns two
destination rows. Vortex groups consecutive samples by cell. WoE supplies
the original fixed-point coordinates, phase-zero A1/A2 slots, paired pixels,
A7 visibility and IM-007 column coverage. All row tasks share immutable
textures and a packed IM-004 palette. The app builds its static view once.
The CPU PlaneBank API at the pinned revision supplies one RGB texture per
surface. Its projectRow uses pixel-centre perspective. Neither API exposes
the DOS distance table or the source ceiling index. The WoE adapter retains
visible ceiling zeros in WallFrame::ceiling_zero for IM-009.

Run the application from the repository root with
`./build/Release/WrathOfEarthRE`. The primary_reference test checks four
plane sample pairs across three floor and three ceiling slots, wall coverage,
and full framebuffer and mask equality with one and four workers.

## IM-009 panoramic sky

The existing level reader retains the end of the spatial stream. Panorama
loading skips two intervening streams by their codes and expands the fourth
with the same decoder. The immutable indexed rows feed the existing Vortex
CPU plane workers at revision `5ec4fe7d06e78a05b05fd9a14f340ce9d1ec51da`.
Each visible ceiling-zero pixel selects a panorama index before the IM-004
DAC lookup. Wall coverage and mixed ceiling tiles use the IM-008 mask.
The fixed view uses the host's resting vertical offset.

Run `ctest --test-dir build/Release -R 'panorama|primary_reference'` for
orientation, wrap, mixed texels, occlusion and pooled framebuffer parity.
The private frame can be reproduced with
`./build/Release/WrathOfEarthRE --smoke-test --capture research/validation/im009.bmp`.

## IM-010 secondary faces

Build from the WoE repository root with the local Vortex extension. The
upstream base revision alone predates composeVerticalSpans. Run the
following commands for both suites, including the native graphical GPU
regressions on a Metal desktop. WoE continues to render using Vortex CPU.

```sh
for cfg in Debug Release; do
  cmake -S ../VortexEngine -B "build/im010/v-$cfg" -DCMAKE_BUILD_TYPE="$cfg" -DVORTEX_ENABLE_GPU=ON -DVORTEX_TEST_GPU_EFFECTS=ON &&
  cmake --build "build/im010/v-$cfg" --parallel &&
  ctest --test-dir "build/im010/v-$cfg" --output-on-failure &&
  cmake -S . -B "build/$cfg" -DCMAKE_BUILD_TYPE="$cfg" -DFETCHCONTENT_SOURCE_DIR_VORTEX="$PWD/../VortexEngine" -DVORTEX_ENABLE_GPU=OFF &&
  cmake --build "build/$cfg" --parallel &&
  ctest --test-dir "build/$cfg" --output-on-failure || exit 1
done
for pose in initial 79.5,3.5 25.5,19.5; do
  ./build/Release/WrathOfEarthRE --pose "$pose" --smoke-test --capture "research/validation/im010-$pose.bmp"
done
```

The two named cell-centre poses face +Y at heading 1024. The three Release
captures match byte for byte with the default pool and `--serial`.
The frame's ceiling-zero mask records the plane/sky stage before upper-face
and primary-wall composition. [Extremis compatibility measurements](vortex-rendering.md#im-010-cpu-column-composition).

## IM-011 DOS frame validation

The DOS capture at N_NORM:0A48h includes planes, sky, secondary faces and primary walls, before sprites and HUD. The initial pose was X=218200h, Y=7B8200h, heading EE8h and camera height −48. Both IM-010 poses used heading 1024 and the same height.

| Level 000 pose | Matching source indices with identity shading tables | RGB pixels differing with original shading |
|---|---:|---:|
| Initial | 41,984 / 41,984 | 541 |
| (79.5, 3.5) | 41,984 / 41,984 | 22,329 |
| (25.5, 19.5) | 41,984 / 41,984 | 18,822 |

All 768 primary records matched on cell, depth, scale, slot and texel column. All 1,045 secondary records matched in encounter order on cell, side, texel column, depth and saved boundary. A separate exact-corner regression checks DOS depth 69458. IM-014D.2 subsequently matched the original shaded captures.

### IM-014D.2 CPU shading

LevelRenderer owns one ShadeTables instance. The CPU path selects a table per primary column, secondary face or sampled plane cell and translates the texture index before palette conversion. Raster scales above 1 use the integer logical wall scale and horizon-relative logical row. Transparent ceiling texels fetch the panorama directly. The renderer uses level A0 as the static working value. For A0 above 31 it displays the source index; runtime selector updates remain unresolved.

At scale 1, all 41,984 RGB pixels matched the shaded pre-sprite IM-011 capture independently at each of the three poses above. The same three comparisons matched their identity captures with `--unshaded`. Reproduce with `--smoke-test --pose <pose> --capture frame.bmp` in CPU mode and compare the RGB viewport with the corresponding private IM-011 DOS PNG. The Release `primary_reference` test checks the captured RGB fingerprints for both modes.

### IM-014E Metal shading

GpuScene uploads persistent Vortex material atlases during initialization. IM-014E used identity and static shade tables 0–15. [IM-027B](#im-027b--native-infrared-vision) adds the second bank to the same catalog. Prepared horizontal spans use the CPU plane selector; vertical spans select a wall variant by the recorded A0 and logical scale. Raw ceiling zero reveals the shared panorama. In shaded mode, primary spans omit source-zero runs and preserve the underlying secondary composition. Unresolved A0 values retain the source index.

Release `gpu_level_reference` compares RGBA readbacks from Metal and CPU in default and `--unshaded` modes. All 30 comparisons matched exactly across the three IM-011 poses and scales 1–5.

### IM-014F static shading closure

Debug and Release builds succeeded. CTest passed 22 of 22 selected tests in each configuration using `-E '^gpu_level_reference$'`. The closure reuses the 30 CPU/Metal comparisons from IM-014E and the three native-resolution CPU/DOS pose comparisons in both modes from IM-014D.2. Static shading for A0 values 0–31 is complete. Dynamic selection for A0 above 31 remains open.

Debug and Release each passed all 14 CTest cases, including serial/pool equality. From the repository root, run `python3 research/validation/im011/indices.py` after building Debug to compare native indices with the saved private VGA pages. The [renderer notes](../systems/normal-renderer.md) document SKY-001 and the corner handler.

## IM-012C.1 persistent level renderer

SDL3 creates one `LevelRenderer` for level 000 and calls `render(pose)` on redraw. The context owns the decoded level, textures, palette, panorama, projection tables and CPU worker pool. The one-frame test entry point remains available. The DOS reference test also exercises successive poses on the same serial and pooled contexts.

At the initial pose, mean Release time per frame fell from 1.373 to 0.167 ms with one worker and from 1.359 to 0.110 ms with four. The IM-012B baseline includes setup per call. The persistent measurements exclude one-time initialization and SDL presentation (801 frames per setting after 20 warmups).

## IM-012E.3 native GPU view

Build Release with `-DVORTEX_ENABLE_GPU=ON` and the Vortex checkout containing IM-012E.1/E.2. Run `./build/Release/WrathOfEarthRE --gpu` for GPU rasterization or omit the option for CPU rendering. LevelRenderer shares the pooled ray traversal, hit records and plane cell intervals. Persistent GPU atlases and span buffers feed the horizontal plane/sky pass followed by ordered secondary and primary spans. The Vortex presenter displays the native target directly. Only explicit captures request a readback.

The Release gpu_level_reference test compares all four channels of the 256 × 164 target against serial CPU captures for the initial pose and both IM-010 poses. All 125,952 pixels matched on Metal.

## IM-012E.5A internal resolution

`--scale 1` through `--scale 5` selects 256×164 through 1280×820 on CPU or GPU. The default is 1. Each internal column has its own grid query. Higher scales interpolate the native angular offsets while keeping the two edge headings and the forward heading fixed. Plane scanlines use the original distances at native row positions and reciprocal depth between them. The higher-resolution paths sample planes per pixel and project vertical spans at internal resolution. The 1× path retains the DOS paired plane writes. Release tests compare CPU and Metal RGBA captures at all five scales and all three validation poses.

## IM-012F optimization phase closure

Both paths use CPU raycasting. The default CPU path rasterizes the scene with persistent resources and workers. With `--gpu`, Vortex rasterizes horizontal and vertical spans for floors, ceilings, panorama and walls. Both support 256×164, 512×328, 768×492, 1024×656 and 1280×820.

Debug and Release passed 19/19 Vortex tests and 15/15 WoE tests. CPU and Metal matched in all four RGBA channels at every resolution for the three validation poses. The native resolution retains the unshaded DOS reference. Further benchmarks are deferred until an explorable scenario is available.

## IM-013B unobstructed player motion

`PlayerMotion::update` consumes one digital action snapshot and the 16-bit elapsed PIT count per simulation update. `MotionClock::ticks` converts elapsed nanoseconds using the nominal PIT clock, retaining sub-tick time. The caller chooses update boundaries independently of rendering: each update applies acceleration and decay once, even when elapsed time rounds to zero. The resulting 16.16 pose can be passed directly to LevelRenderer. Terrain reads require valid level cells. SDL input and collision handling are deferred.

Release checks: `ctest --test-dir build/Release -R '^player_motion_' --output-on-failure`. The four cases cover PIT carry and wrap, signed turning, digital speed limits, destination-cell A5 decay and independent axial/oblique step budgets. The underlying evidence is in [player motion](../systems/player-motion.md).

## IM-013C interactive camera

W/S drive longitudinal input, A/D strafe, Left/Right turn, either Shift enables fast movement and Escape exits. Relative horizontal mouse displacement turns one heading unit per device unit, retaining fractional motion. Both renderers consume the same simulation pose at every internal scale. Vortex SDLInput owns focus transitions and relative capture. The application timestamps gameplay actions from the forwarded SDL events to preserve their order during render stalls.

The interactive scheduler consumes four PIT ticks per update (about 64 updates/s), a reconstruction choice. Input changes are applied after advancing the previous state to the event timestamp. Focus transitions discard pending movement, fractional mouse input and elapsed time. The play_input regression replays the same actions at 7 ms and 111 ms presentation intervals and compares final fixed-point poses. The native GPU equivalence checks remain in gpu_level_reference.

## IM-013D and IM-013E.2 player collision

IM-013 introduced per-axis A9 terrain checks in octant order. IM-017E corrected the leading offset, single-cell sampling endpoint and handling of a veto within the movement budget. Classes 1, 3, 4, 9 and A use the [interior tests](../original/woe-rsc.md#basic-movement-collision-re-006).

Run `ctest --test-dir build/Release -C Release -R '^player_motion_' --output-on-failure`. The collision case covers both axes and movement signs, class 1 fractional boundaries, both diagonal orientations, split probes, wall sliding, octant order and map edges.

## IM-013F movement and collision phase closure

Debug and Release each passed all 21 WoE CTest cases. The existing camera, graphics, panorama and primary-wall references passed. CPU and Metal captures matched pixel for pixel at three poses and five scales in each build. The interactive loop advances the simulation before selecting a renderer. The same timestamped input replay produced identical final X, Y and heading at 7 ms and 111 ms presentation intervals in both builds.

IM-013 closes for digital movement and normal static terrain collision. Four PIT ticks per simulation update and relative mouse sensitivity are reconstruction choices. Original DOS trajectory equivalence and alternate input paths remain unverified. The runtime border override (GS:9945), alternate class 1 probe, occupancy veto (C8F0) and changes driven by doors or sprites remain outside the implementation.

To repeat, build each configuration and run the complete CTest suite with access to a Metal display, for example `cmake --build build/Debug && ctest --test-dir build/Debug --output-on-failure`, then repeat with `Release`.

## IM-015F.2 — CPU sprite preparation

The IM-015F/G sections record the original integration. For current code ownership, physical sampling and GPU material handles, see [prepared world rendering](vortex-rendering.md#prepared-world-rendering-arch-017).

At IM-015F.2, WoE's `prepare_sprites` in `src/render/sprites/sprite_preparation.cpp` accepts decoded
64×64 Vortex Bank images, caller-supplied sprite inputs, the camera's forward
ColumnRay and 256 unsigned primary depths. It returns ordinary sprites in
stable far-to-near order with logical destination/source column pairs, the
vertical extent around row 82 and the selected shade table. It preserves the
IM-015D paired-column error accumulator through horizontal clipping. For an
alternate sprite, a translated nonzero sample produces FFh where x and y
have opposite parity. Runtime light rows outside ShadeTables' static range
require a caller-supplied resolved table. The output contains no framebuffer
writes. See [original projection and composition](../systems/normal-renderer.md#im-015d--world-sprite-projection).

Release test `sprite_preparation` uses synthetic positions and images with
the reference shade tables. It checks signed rounding, near and scale
cutoffs, orientation wrapping, reduction and enlargement, ordering, primary
depth ties, viewport bounds, transparency and alternate sample output.

## IM-015F.3 — CPU sprite rasterization

LevelRenderer::render accepts an optional caller-owned SpriteBatch. After
primary wall writes, draw_sprites prepares the inputs, samples indexed
columns and submits ordered opaque spans to the existing Vortex
RenderWorkers::composeVerticalSpans on the same framebuffer. The ordinary
sampler uses wall_row_offset with generated half-height k+1. Horizontal
preparation still emits k column pairs. Logical pixels replicate at enlarged
viewports, with the primary-depth gate applied independently to each physical
ray. Synthetic Release test sprite_raster checks pixel values at overlaps,
depth ties, transparent holes, vertical bounds and alternate parity in serial
and pooled rendering. With the reference level files it also exercises the
public CPU rendering entry point.

## IM-015G — GPU sprite rasterization

LevelRenderer::render_gpu accepts the same optional SpriteBatch as the CPU
entry point. Both paths use sprite_spans for logical sampling, source-zero
transparency, shade lookup, alternate parity and physical-column depth tests.
GpuScene appends these spans after each column's wall spans in their prepared
order. Their sample offsets address the 256 palette colors stored after the
black sample in the persistent Vortex wall atlas.

Confirmed with Vortex 655b300. On Metal, the Release test sprite_raster_metal
compares every RGBA pixel of a synthetic overlapping batch at scales 1 and 2,
with static shading and with shading disabled. Run it alongside sprite_raster
and sprite_preparation to reproduce the comparison and CPU sampling checks.

## IM-015H — Sprite subsystem validation

The decoder now reads the sprite count from the expanded offset table.
CTest passed 27/27 in both Debug and Release, including all twelve banks
and the existing IM-015G CPU/Metal comparison. The public CPU sampler also
reproduced the four-sprite DOS interval pixel for pixel using captured inputs.
The [DOS frame evidence and remaining coverage](../systems/normal-renderer.md#im-015h--dos-sprite-frame)
bound this closure to decoding and rendering caller-supplied sprites.

## IM-016C — Level instance reader

`Level::instances()` reads the two descriptor-counted lists from the
already decompressed first stream. Each resource record retains its bytes
in file order. Type 1 exposes cell-centred 16.16 coordinates and the bank
index. Type 4 exposes signed 16.16 coordinates, the base index and stored
facing. Indices refer to the existing `Level::sprites()` bank. Runtime
changes to coordinates and facing belong to the DOS frame evidence in
[IM-016B](../original/woe-rsc.md#im-016b--level-000-instance-records).

Release CTest `instances_000` verifies counts and whole-list byte
fingerprints, checks indices against the decoded bank, and checks the four
stored records against the documented DOS ordinals. With the documented
live facing values the reference calculation yields 246, 245, 13 and 15.
Malformed counts, offsets and a truncated block are rejected.

## IM-016D — Stored level instances in the world view

LevelRenderer owns LevelSprites. Construction reads the instance lists and
the level sprite bank once. After each ray traversal both backends use the
same visible batch, IM-015 preparation and primary depth tests. Metal uses
the existing persistent palette atlas. An explicit SpriteBatch still
overrides the level batch for pass-specific comparisons.

The type-1 pass selects visited cells. Type 4 tests the surrounding 3×3
cells (N_NORM 2895h–28EAh) after the +10h bit-1 and +0Fh low-three-bit
filter. The lists retain DOS insertion order for equal depths. The
off-grid type-1 placement (255,255) cannot address the visible grid.
Load-time type-4 selectors use the stored direct offset or directional
group and facing. Original static light uses cell A0 and projected scale.
Unresolved dynamic lights above 31 retain the source index, following
the existing static-world display policy.

**Release validation.** CTest `sprite_raster` checks the shaded RGB
fingerprints of two native-resolution DOS frames with the requested
families isolated. From a fresh level load, stop at host 0866:1555.
Keep the initial pose, or set X=4F8000h, Y=038000h and heading=0400h
before continuing. At N_NORM 202A:0A48h redirect the type-2 dispatch
word at CS:29D5h to 2BC7h (advance to the next node). At the second
pose also redirect entries 3 and 5, which have no nodes in that frame.
At 202A:0015h read the four VGA planes as in IM-015H and convert with
the initial DAC. Each of the 41,984 RGB pixels matched at both poses.
The initial list contained 14 type-1 and three type-2 nodes. Including
type 2 in DOS changes 204 RGB pixels relative to the reconstruction.
The second list contained four type-4 and five type-2 nodes. These
captures precede simulation updates. The Metal level reference matched
CPU across three poses, five scales and both shading modes.


## IM-016E.2 — Player collision with loaded instances

Level::load registers eligible entity indices in list order. PlayerMotion
checks the candidate centre against the current cell and its neighbours
before accepting each terrain-cleared axis step. See the
[original registration and contact rules](../original/woe-rsc.md#im-016e1--player-collision-with-level-instances).
Release tests cover the 278 level-000 placements, same-cell replacement,
inactive records, inclusive corners across cell boundaries, one-unit misses
and ordered oblique contact on both faces of an instance on open terrain.


## IM-016F.2 — Stored instance phase closure

Closed for level-000 stored placements. The reader reproduces the 721
cell-centred and 278 entity records. Type 1 contributes no entries to the
instance occupancy grid. Type 4 registers eligible records in list order.
The IM-016D family-isolated comparisons match both DOS frames pixel for
pixel, and the IM-016E.2 tests cover occupancy and per-axis contact.
One [DOS approach to entity 24](../systems/player-motion.md#im-016f2--dos-instance-contact-level-000)
matches the native accepted step and inclusive veto. Debug and Release
each passed all 28 CTests, including the IM-016D CPU and Metal references.
The synthetic graphics fixture now includes an empty instance block.

Graphics coverage is limited to the documented poses and stored selectors.
Live entity state, changing occupancy, dynamic lighting and the subsequent
DOS simulation displacement remain outside this closure.

## IM-017 — Type-2 textured panels

The playable CPU and Metal paths draw the initial level-000 panels from the
first instance descriptor. Level 000 contains 225 records; the initial view
includes the three window nodes. The complete native frame agrees with the
DOS pre-HUD reference in both palette indices and RGB. See the
[panel projection and draw order](../systems/normal-renderer.md#im-017--initial-textured-panel-rendering).
At scales 2–5 the renderer samples the oriented face at physical pixel centers.

### IM-017C — Level 000 doors

Vortex Core owns bounded integral travel, reversal and leaf translation through
`SlidingOpening::aim`, `advance` and `displacement` (using `segmentPoint`).
Render exposes `ProjectedSegment::crossesCenter` from the existing clipped endpoints.
CPU and GPU use the same ordered panel list. The last centered, closed candidate
within 0x18000 first-endpoint depth supplies the next use target, including locked doors.

WoE binds original panel indices to one motion per +06/+07 chain. `LevelDoors::use`
handles Space. `activate_cell` implements cell-based requests, including reversal
from the current closing phase. `MotionClock` uses Core's `elapsedTicks`;
the WoE byte accumulator resets at 30 PIT ticks and advances once per qualifying
update. WoE selects vertical or lateral half travel, proximity and A9 deltas.
`Level::attribute` supplies live A9 to movement. Source records and decoded
level bytes retain their stored values. IM-017D added visual animation. Door sounds belong to IM-028.

Release tests cover synthetic groups and the captured DOS 50–51 phase and A9
sequence, including Space selection and movement collision. Other levels retain
their existing loader. The selected Vortex checkout at `da31a94` includes the
local IM-017 projection and indexed-rendering changes plus the IM-017C Core
primitive, projected-center result and tests.

### IM-017D — Door rendering during play

WoE passes each visible leaf's live `SlidingOpening` displacement and the DOS center-column convention to Vortex Render. The original segment, primary-depth test and mixed panel/sprite draw order also apply during travel. A fully open leaf leaves the draw list. `appendSplitIndexedColumn64` translates the source halves before the existing indexed sampler applies projection-dependent row selection, clipping, transparent index zero and shade translation. Both backends consume the same spans and reuse the resident textures and palette. The selected Vortex checkout is `da31a94` with the local IM-017A/C extensions and this indexed sampler.

The Release executable accepts `--pose door-vertical` and `--pose door-lateral`. Space opens the centered door. Move at least two cells away from every linked leaf to see it close. The DOS phase fingerprints are in `tests/panels.cpp`. The Metal readback exercises both complete cycles at all five scales with original and neutral shading.

### IM-017E — Level 000 door collision

`doors_dos_collision` exercises both door modes through PlayerMotion, the live A9 accessor and the instance veto. WoE owns the DOS probe order, terrain decisions and closure policy. The build uses the same Vortex checkout and local Core and Render extensions as IM-017D. The DOS observations include crossings, linked-leaf proximity, oblique jamb contact and both diagonal A9 classes. [DOS capture and reproduction](../systems/player-motion.md#im-017e--level-000-door-contact)

### IM-017F — Level 000 closure

| Owner | Verified integration |
|---|---|
| WoE | `decode_instances` reads 225 panels. `LevelDoors` owns Space activation, linked leaves, proximity and A9. `PlayerMotion` checks passage at 20h and renewed blocking at 9Ch through its terrain and occupancy probes. |
| Vortex | Core supplies bounded travel and displacement. Render projects segments and samples split indexed columns. CPU and Metal consume the same spans in the DOS order selected by WoE. |

WoE passed 32/32 tests each in Debug and Release. The local Vortex checkout at `da31a94` with the IM-017 extensions passed 26/26 in Release. Extremis RE `f1dd755` passed 75/75 against that checkout, including its CPU and GPU frame references.

Both 17-frame cycles match DOS at 1×. CPU and Metal agree at 1–5× in both shading modes. At (18.5, 57.5) the background differs. Every door phase matches over the captured open-door background. Selector 6 uses the initial stipple phase. IM-028 owns sounds and IM-018 owns additional interactions, including cards and switches. [Phase references](../systems/normal-renderer.md#im-017d--phase-references)

### IM-018B — Level 000 wall interaction

WoE reads stream six. Its LE16 directory selects initialization (+12h), Space (+06h) and periodic updates (+00h). Closed doors consume Space at 1042:27BAh. Wall use repeats after 100h ticks (27C7h). Periodic rules run every 40h ticks (16FFh, 18D6h, 1B0Eh). Vortex (`c2f5e35`, clean) supplies the center hit on CPU and GPU. WoE owns selection, script state and effects.

| Hex codes | Interpreter behavior |
|---|---|
| Actions 00,01,03,04,06,07,08,0A | Conditional, 256-way dispatch, A3 write, return, linked lock/field collision, variable write, texture and stippled-panel phase. |
| Expressions 00,01,02,0B,0C,0E,10 | Byte, equality, short-circuit AND, targeted face, A3, variable and word. |
| Actions 05,09,1A,20–26,2C,37 | IM-018B consumed operands only. IM-018C added use acknowledgement (05) and level advance (09). |
| Actions 02,0B–19,1B–1F,27–2B,2D–36,38 and expressions 03–0A,0D,0F,11–1D | Unsupported instructions roll back the event. Access by identifier (+02h entry) remains unbound. |

`wall_interaction_dos` replays the [three DOS observations](../systems/scenario-interaction.md). `sprite_raster_metal` compares the switched wall and remote field with CPU output at scales 1–5.

### IM-018C — Manual interaction checks

From the repository root, run one command per session (the Release build below is `build/im017-public-release`).

```sh
./build/im017-public-release/WrathOfEarthRE --pose switch
./build/im017-public-release/WrathOfEarthRE --pose field
./build/im017-public-release/WrathOfEarthRE --pose controls
```

Tap Space at each control. Allow one second between uses. F12 cycles through the viewpoints in the same game. Append `--gpu` for Metal on macOS.

- **Switch** changes the wall and unlocks door 188. Press F12 and use the door. Return to the switch to relock it.
- **Field** disables nine linked panels. F12 shows the affected passage. Repeat the circuit to restore the field.
- **Controls** visits three separate switches and then door 180. Activate each switch, advance with F12 and use the door after the next periodic update. Skipping a switch keeps the door locked.

Action 09h enters the next scene using its stored arrival pose. Script execution remains scoped to 000. The same pinned Vortex renderer supports both scenes. [DOS handlers and pending dependencies](../systems/scenario-interaction.md#im-018c--efectos-del-guion)

### IM-018D — Level 000 closure

The manual switch checks passed. The native replay matches IM-018A/C for door priority, wall face and reach, remote lock 188 and field panels 28–36. Wall appearance, panel texture and collision persist across updates. Door 180 unlocks on the periodic check after all three controls latch. A rejected synthetic event restores variables, A3, A9 and linked panel records on both attempts. Its pending effects never reach the host. [DOS evidence](../systems/scenario-interaction.md) · [Interaction replay](../../tests/wall_interaction.cpp) · [Rollback fixture](../../tests/level.cpp)

WoE decodes stream six, resolves Space, owns script state and loads 001 at its stored pose. Both renderers use the same target selection. Vortex supplies projection and composition under VORTEX-ARCH-001. Both builds use the clean local `../VortexEngine` checkout at the pinned `c2f5e35`. Debug and Release each passed all 33 WoE tests, including CPU/Metal field comparisons at scales 1–5.

#### Pending interpreter dependencies

[IM-019A documents the DOS HUD and the level 000 briefing caller.](../systems/hud.md)

| Instruction or entry (hex) | Remaining work and roadmap milestone |
|---|---|
| 05 | The script acknowledges use. IM-019F records the outstanding five-draw visual acknowledgement below. |
| 09 | The implemented 000→001 exit and arrival pose are the baseline for IM-021 (level transitions), including the outstanding transition palette. |
| +02 entry | Using identifier 8 at (117,72) depends on IM-022 (inventory and item pickup). Ordinary Space leaves the access locked. |
| 1A, 26 | IM-019E connected the scenario message queue and briefing text to the HUD. |
| 20–25 | Wait/animate, restore H4.PCX, load Hn.PCX, redraw, select animation and draw a VGA line. IM-019E integrated the level 000 briefing and helmet restoration. IM-030 owns menu and configuration callers. |
| 2C, 37 | [IM-028B](#im-028b--audio-en-partida) plays positional SMP (2C) and exclusive SPC (37) after script commit. [Script operands and calls](../systems/audio.md#guiones) |
| Action 02 | IM-020C applies the destination and clears voluntary motion after the event commits. [Player motion](../systems/player-motion.md#im-020c--special-movement) |
| Actions 0B–19, 1B–1F, 27–2B, 2D–36, 38 and expressions 03–0A, 0D, 0F, 11–1D | These reject the event. Assign individual codes when their function is established. Player states and special movement belong to IM-020. Classify palette effects by their original use, including infrared (IM-027), transitions (IM-021), HUD (IM-019) or menus (IM-030). |

### IM-019B — HUD graphics resources

`woe_resources` exposes [HudResources::load](../../src/resources/hud_resources.h) for a caller-owned RSC archive and reference executable. H4 supplies the indexed screen and embedded palette. The existing normal-palette reader applies the executable's DAC ramp. The DOS aperture uses FFh inside the viewport. The frame piece has explicit opaque runs, including covered zero indices.

The first two streams of 999 decode through the existing 64×64 sprite reader. Its third stream indexes 97 pieces by pairs of little-endian command and pixel offsets. Slots 28–30 and 47–61 use bytes. BB74h reads the others low nibble first, retaining nibble phase across runs and VGA planes. Piece width includes encoded empty columns. Height extends from the origin through the last covered row.

Release tests compare the bank with the DOS memory references and check frame placement, compass, portrait and message glyphs against the [IM-019A captures](../systems/hud.md). The selected Vortex checkout matches the pin `c2f5e35`. WoE owns the DOS format readers.

### IM-019C — Static helmet during play

Run `./build/Release/WrathOfEarthRE --gpu --scale 2` from the repository root for the helmet with Metal on macOS. Omit `--gpu` for CPU rendering. Add `--world-only` to reproduce the earlier viewport-only capture commands.

WoE prepares H4, the visor opening and the opaque runs of piece 30 once per session. Vortex composes the indexed assets and overlays the same logical layer over the independent world texture or CPU framebuffer. The 4:3 window starts at 640×480. At 1× each scene sample occupies 2×2 pixels. At 2×–5× the visor retains every internal scene sample. Resizing uses nearest sampling and letterboxing.

The local engine is based on `c2f5e35` with changes in Core integer lines, overlay layout, the GPU overlay pass and shader, and their tests. The B234h vertical convention omits the bottom endpoint. A coincident pair emits zero pixels with that convention; the engine avoids the DOS zero-counter wraparound. Dynamic instruments and hands remain pending.

### IM-019D — Live helmet instruments

Run `./build/Release/WrathOfEarthRE --gpu --scale 2` for search mode. Add `--automap` to inspect the automap at startup. Movement and turning drive both views. The still-capture path samples 128 PIT ticks at the initial pose to allow the panel transition and bars to settle.

WoE retains indexed instrument patches, the static frame and one prepared logical layer. Changed bounds restore the frame and replay intersecting patches in DOS order. CPU and Metal consume that layer through the IM-019C overlay paths. WoE owns the DOS phase tables, panel layouts, thresholds and split portrait selection. The local VortexEngine checkout based on `c2f5e35` adds a sampled tick interval in Core and exposes the native projected center in Render. The same center serves sprite sampling and target labels at all scales.

The simulation supplies pose, stride and view displacement. The scene supplies eligible projected entities. Two gauges read the current level cell. The remaining four accept optional values from equipment and player systems. The map uses the original A6 level plane and accepts versioned exploration edits. Messages and portraits accept a glyph stream, speaker identity and shared random source at the presentation boundary. IM-019E connects the live script queue to the HUD and restores the helmet after the level 000 briefing. Energy-dependent scanning awaits the player equipment state. [DOS comparisons and controls](../systems/hud.md)

### IM-019F — HUD closure

The player confirmed the manual checks for the helmet, indicators, automap, briefing and interactions. The automated checks reuse the DOS captures and memory samples from IM-019A–E. They cover H4, the masked pieces of 999, fonts, cursors, instruments, portraits, active areas, message timing and H4 restoration. Both CPU and Metal reproduce the reference helmet regions and complete briefing pages at scales 1×–5×. [DOS evidence](../systems/hud.md) · [Session replay](../../tests/hud_session.cpp) · [Briefing comparison](../../tests/hud_briefing_dos.py)

Under VORTEX-ARCH-001, WoE owns the DOS resources, coordinates, draw order, script and player inputs. Both backends use the same prepared HUD layer and regional updates. Vortex supplies indexed blits, integer lines, animation intervals, sprite projection and overlay composition. All three projects use the local VortexEngine checkout at the pinned revision `c2f5e35` with the IM-019C/D extensions. [Shared preparation](../../src/render/helmet.cpp) · [Regional updates](../../src/render/hud_instruments.cpp) · [Vortex selection](../../cmake/Vortex.cmake)

WoE passed all 43 tests in Debug and all 43 in Release with Metal enabled. Vortex passed all 27 Release tests, including integer lines, overlay residency, sprite sampling and animation intervals. Extremis RE (`f1dd755`) passed all 48 application tests in Release against the same engine, including the original HUD and GPU presentation. Local CTest logs are in `build/im019f-*-tests.log`.

| Milestone | HUD dependency at closure |
|---|---|
| IM-018 / IM-019 | 05h acknowledges use. Its five-draw visual countdown remains an IM-019 exception. [Original counter](../systems/scenario-interaction.md#im-018c--efectos-del-guion) |
| IM-020 · Player state | IM-020D connected live suit power, vitality and instrument condition to the gauges and fault displays. |
| IM-021 · Level transitions | Restore the destination level and its palette during travel. The initial 000 briefing already restores H4. |
| IM-022 · Inventory and pickup | Connect pickup and selected-object script requests to the inventory, including access items. |
| IM-023 · Weapons and projectiles | IM-023 connected the equipped weapon, its charge and the first-person hand and weapon frames. [Closure](../systems/weapons.md#cierre-de-im-023) |
| IM-024 · Enemies and AI | Supply live enemy state for contact tracking and identification as enemies move or change state. |
| IM-025 · Combat, damage and death | Publish damage, vitality changes and death state for the affected instruments. |
| IM-026 · Special game mechanics | IM-020D completed the powered scans and A6 exploration edits previously assigned here. [DOS comparison](../systems/hud.md#im-020d--estado-del-traje-y-sonar) |
| IM-027 · Infrared vision | [IM-027B](#im-027b--native-infrared-vision) connects shared-area releases and held F8 to the same player request. |
| IM-028 / IM-029 · Sound and music | [IM-028B](#im-028b--audio-en-partida) plays the effects, steps and exclusive SPC traced in [IM-028A](#im-028a--audio-original). [IM-029A](#im-029a--música-original) documents SND.BIN. [IM-029B](#im-029b--reproducción-musical-nativa) plays its six scores. |
| IM-030 · Menus and configuration | Integrate presentation instructions used by menu and configuration callers. Before public release, modernize input and provide configurable keyboard and mouse bindings, including inventory actions. |

### IM-020E — Player state and special movement closure

The player accepted the manual checks for special movement, A9 displacement, instruments and sonar. The regression tests replay the IM-020A–D measurements, including exposure at 64 PIT ticks, gains of 51 battery and 204 shield units under the measured conditions, and an eight-tick A9 displacement of 1400h in level 008. The sonar replay checks the entire A6 map, remaining charge and next random sample. [State and movement evidence](../systems/player-motion.md#im-020a--player-state-and-special-movement) · [HUD faults and sonar evidence](../systems/hud.md#im-020d--estado-del-traje-y-sonar)

Each play session owns one `PlayerState` for health and all eight suit conditions and one DOS random stream. The environment and sonar update that state. HUD instruments read it. Script action 02h repositions the same `PlayerMotion` that processes controls and collisions. Under VORTEX-ARCH-001, WoE owns these rules and the explored map. Vortex supplies input, ray traversal, animation intervals and indexed composition for the shared CPU/Metal presentation. Both builds use the clean local Vortex checkout at the pinned revision `f3c3431`. [Play session](../../src/app/play_input.h) · [Gameplay update](../../src/app/play_input.cpp) · [HUD inputs](../../src/render/hud_state.h)

Debug and Release each passed all 48 WoE tests. CPU and Metal matched pixel for pixel at three scene poses, scales 1×–5× and both shading settings. Both backends also passed the existing helmet and briefing references. The full CTest logs are in `build/im020e-Debug-tests.log` and `build/im020e-Release-tests.log`.

| Pending milestone | Integration with player state and HUD |
|---|---|
| IM-022 · Inventory and pickup | Supply collected and selected items for inventory display and scripted use. |
| IM-023 · Weapons and projectiles | IM-023 connected the suit battery and ammunition reserves to firing and the visor gauges. [Closure](../systems/weapons.md#cierre-de-im-023) |
| IM-025 · Combat, damage and death | Apply combat damage to the existing health, shield and suit values and handle death. |
| IM-027 · Infrared vision | [IM-027B](#im-027b--native-infrared-vision) uses the existing suit words for activation, interval debit and automatic shutdown. |

### IM-021E — Phase two closure

The campaign validation covers eleven scripted exits, twelve destination loads, player and script state, resource replacement and the special presentations. The closure records the remaining progression dependencies and the IM-034 Metal memory measurement. [Phase two validation and dependencies](../systems/level-progression.md#cierre-de-la-segunda-fase)

### IM-022B — Inventory and ground objects

`PlaySession` owns the ten slots and their selection. The active level owns the ordered ground records in the fourth instance list. Loading a destination rebuilds that list and retains the session inventory and item catalog. WoE decodes the 77 descriptors and resolves their graphics against the existing 999 sprite and piece banks. The host icon table has 56 entries. IDs 38h–4Ch have no entry in that table. [DOS evidence and format](../systems/inventory.md) · [Resource and slot tests](../../tests/inventory.cpp)

### IM-016G.2B physical sprite sampling

At 2×–5×, sprite preparation projects the camera-relative center and half-size with fractional precision. The horizontal origin retains the split between DOS columns 128 and 129, and the vertical half-extent retains the extra logical row. Vortex coverageEdge clips the projected edges and sourceTexel selects source columns and rows at physical pixel centers. CPU and Metal consume the same indexed spans. Wall comparisons and sprite ordering use the existing integer depth, shading uses the logical scale selector, and alternate transparency retains logical checkerboard coordinates. At 1× the paired DOS column and row samplers remain active.

Release validation uses sprite_preparation for lateral and forward camera trajectories, sprite_raster for two existing 1× frame hashes, and sprite_raster_metal for pixel comparisons in both shading modes at all five scales. Building requires the Vortex checkout containing the public sprite_sampling.h header; the pinned upstream revision predates it.

### IM-016G.3 visual validation closure

Manual inspection confirmed the visual improvement from physical sprite sampling at higher scales. The existing Release tests passed for lateral and forward camera movement, both reference frame hashes at 1×, and CPU/Metal pixel agreement in both shading modes at 1× through 5×.

IM-034 owns the pending performance comparison. WoE currently has no end-to-end benchmark that times scene preparation and rendering separately. Compare the previous and current samplers in Release on CPU and Metal at 1×, 3× and 5× using identical scenes and conditions. Record the median and P95 for each phase.

IM-034 also owns the Metal memory measurement from IM-021C. Across five consecutive twelve-level campaigns, the Metal process reached 1,521,408 KiB peak RSS on pass three and held that peak through pass five. The CPU process reached 34,768 KiB. These figures measure resident process memory. Attribution to individual GPU allocations remains open. [Transition lifetime test and conditions](../systems/level-progression.md#im-021c--estado-y-recursos-durante-la-carga)

## ARCH-001 to ARCH-003 — Current module ownership

The map includes the [ARCH-021 production paths](#current-ownership). The application owns the loaded level assets and supplies them to simulation and rendering. LevelRenderer borrows these assets and owns its workers, visibility buffers and optional GPU scene. Its constructor rejects temporary assets. Previously, primary_walls.cpp also owned level loading, frame orchestration and GPU initialization, and input obtained world data from the renderer.

| Source | Responsibility |
|---|---|
| `src/app/` | Window, frame timing, game events and capture requests. main.cpp uses PresentationSDL for both outputs. play_input.cpp binds input policies to InputSDL. |
| `src/resources/` | RSC and LIB access, level stream and instance decoding, palette and DOS shade tables, textures, sprites and panorama decoding. TextureLibrary reads a resolved offset. Panorama decodes the caller's PCX bytes. |
| `src/world/` | Assemble the level, validate library references and own native records, occupancy, script state, door groups and projectiles. |
| `src/geometry/` | Read the driver direction, angular offset and slope tables and configure tabulated projection. The initial pose belongs to the world. |
| `src/player/` | Movement timing, rotation, step budgets, contact rules and game responses to impacts. |
| `src/render/` | level_assets.cpp loads shared resources. level_renderer.cpp binds the active scene to Vortex `IndexedGridFrame`. frame.h holds hit and output buffers. |
| `src/render/walls/`, `planes/`, `panels/`, `sprites/` | Interpret cell and object records, select materials and supply the original draw priorities. grid_resources.cpp maps LIB slots and secondary face selectors. |
| `src/integration/` | gpu_scene.cpp supplies the sparse catalog to `IndexedGridScene::replace`. scene_frame.cpp retains the original CPU framebuffer smoke fixture. |

[CMake dependencies](../../CMakeLists.txt) run from the application through woe_scene, woe_player, woe_camera and woe_world to woe_resources. Geometry and scene preparation link Vortex::CPU. The scene optionally links Vortex::GPU. SDL input and presentation enter at the application. Resource decoding, world state and player code build independently of SDL. A local include scan during the original review found no file-level cycles in either WoE or Vortex. The Vortex package keeps GPU dependent on CPU and SDL, AudioSDL dependent on Audio and SDL, and InputSDL dependent on SDL.

Add future simulation state at its owning game domain when a verified feature first needs it. Pass renderable state to preparation and resolved draw inputs to Vortex. Keep original selection, precedence and shading policy in WoE. Configure fixed arithmetic and coverage through the public Vortex projection APIs. GPU upload buffers and the reusable worker pool retain their existing lifetimes.

### Files changed by the review

The following inventory and measurements record the original ARCH-001 to ARCH-003 review. Paired names cover both the header and implementation unless an extension is shown.

| Repository | Paths |
|---|---|
| WoE build and documentation | `CMakeLists.txt`, `docs/README.md`, `docs/research-status.md`, `docs/integration/implementation.md` |
| WoE host and simulation | `src/app/{main.cpp,play_input.*}`, `src/world/level.*`, `src/player/{collision,player_motion}.*`, `src/geometry/{camera.*,grid_projection.*,viewport.h}` |
| WoE rendering | `src/render/{frame.h,level_assets.*,level_renderer.*}`, `walls/{primary_walls.*,secondary_faces.*,wall_pass.h}`, `planes/horizontal_planes.*`, `sprites/{level_sprites,sprite_preparation,sprite_raster}.*` under `src/render/` |
| WoE resource and backend adapters | `src/resources/{level_stream.*,panorama.*,sprites.cpp,texture_library.*}`, `src/integration/{gpu_scene.*,scene_frame.cpp}` |
| WoE test consumers | `tests/{camera_probe,graphics_probe,instances,level,level_probe,panorama,play_input,player_motion,primary_walls,scene_frame,secondary_faces,sprite_preparation,sprite_probe,sprite_raster}.cpp` and the private IM-015H replay includes |
| Vortex | `tests/vortex/render_benchmark.cpp`, `docs/architecture.md` |
| Extremis | Temporary out-of-tree builds and captures only |

### Validation and performance

WoE started from c352388 with local IM-016 changes. Both the development checkout and the WoE dependency declaration identify Vortex 655b300. Building this state also requires the local public sprite sampling header. Extremis 297c948 bundles 5ec4fe7. The two intervening Vortex commits add CPU span composition and GPU prepared spans. The local sampling work predates this review.

The pre-change WoE Release suite passed 28/28. Final Debug and Release builds with Metal each passed 28/28, including CPU/Metal RGBA equality at three poses, five scales and both shading settings. The reorganized Release CPU-only build passed 26/26. The three 1× Release CPU pose captures matched the pre-change images byte for byte. The sprite test checked the two family-isolated DOS frame hashes. The private IM-015H replay matched all indices, including 266 changed pixels. The existing tests cover player motion, collision, original resource inventories and fractional sprite sampling. At this milestone the initial frame still differed at 204 RGB pixels. IM-017 subsequently reproduced them with the three window panels.

Extremis passed 44/44 tests in Debug and Release against separate installations of the local engine. A Debug run with SDL_AUDIO_DRIVER forced to dummy failed the unavailable-driver test. The complete suite passed in its normal environment. The raycast check found 2,469,600 equivalent hits over 30 levels. Vortex passed 16/16 tests per configuration with GPU enabled and 14/14 in the portable Release build with SDL disabled. The six Release Metal demo checks passed for walls, planes, sprites, materials, effects and fisheye within their existing tolerances.

Extremis Release, level 23 arrival, audit preset, 384×150 world, eight render threads, 90 timed frames per pass. Three paired passes alternated the order of the pinned and local engines. The table gives the median of each run statistic in milliseconds. Each framebuffer matched the pre-change capture for its backend. The in-game comparison reported zero differences across 2,304,000 pixels.

| Backend | Pinned total P50 | Local total P50 | Pinned total P95 | Local total P95 |
|---|---:|---:|---:|---:|
| CPU | 8.2842 | 8.2322 | 9.0060 | 9.1413 |
| Metal | 7.9147 | 7.9265 | 9.0490 | 9.0508 |

The Vortex sprite benchmark had stopped compiling because its positional SceneStyle initializer preceded the optional decal fields. The repaired driver assigns fields by name. Using the same driver against the two Release libraries, three paired runs of `time 21 sprites` at 640×400 gave total P50/P95 of 0.891/0.942 ms for the pin and 0.907/0.949 ms for the local engine. At 3840×2160 the values were 24.935/25.553 and 25.049/25.696 ms. These comparisons include all differences between the two engine trees. The review changed benchmark setup only. WoE's end-to-end performance measurement remains with IM-034.

To reproduce, build Vortex in each configuration with VORTEX_ENABLE_GPU and VORTEX_BUILD_RENDER_BENCHMARK enabled, then install into configuration-specific prefixes. Point Extremis at each prefix with EXTREMIS_USE_INSTALLED_VORTEX enabled. For the control, use its bundled submodule. Run CTest in each build and use the existing level_render_benchmark with `GAME.LAB window 23 90 1 audit` and EXTREMIS_RENDER_BACKEND set to cpu or gpu. Build WoE with FETCHCONTENT_SOURCE_DIR_VORTEX pointing to the local checkout and run its complete CTest suite with Metal available. Private historical IM-011 instrumentation addresses the source layout of that milestone.

### ARCH-005

The pinned Vortex revision includes sprite sampling. Primary walls share prepared spans, including the original zero-index mask. The host selects shade tables and texture columns. Vortex composes the resolved samples on CPU and GPU. IM-017 subsequently added type-2 panels.

### ARCH-007

Plane traversal emits clipped intervals with base and panorama UVs for both backends. The CPU adapter supplies original indexed samples, visibility and shade selection to Vortex horizontal composition. Metal uses its resident material atlas. At 1× each prepared interval preserves VGA pixel pairs.

Sprite preparation groups contiguous physical rows with the same source row and logical mask parity before submitting vertical spans. A fully GPU-indexed implementation would need shade-table and checkerboard evaluation after sampling and the paired DOS selectors at 1×. The current Vortex sprite atlas stores resolved RGB and a source-zero mask. IM-034 owns measurement before any new pipeline. IM-017 remains independent.

Use Vortex indexed materials, masked spans and ordered column batches for CPU and GPU composition. WoE selects the paired projection convention, shade tables, panorama and logical mask. Vortex generates sample phases, clips spans and applies checkerboard coverage. MotionClock owns movement timing policy and feeds elapsed nanoseconds to Vortex Core. The application owns the window and presents after PresentationSDL draws the CPU framebuffer.

The CPU wall passes resolve the selected column or subrange through IndexedMaterial after choosing the DOS shade table. Primary, secondary and sprite passes share per-scene span storage sequentially. Wall samples retain their capacity between passes.

### IM-024D — Actor movement

WoE selects the DOS octant and axis order. Vortex Core’s `IncrementalLine` visits the axes and `SlidingOpening` advances the linked door leaves. The game interprets each A9 probe, applies the original integer footprint and updates its existing occupancy grid after each repetition. Both renderers read the same actor coordinates and door phases. Release used the local VortexEngine checkout at `b1fd186` with a clean worktree. [DOS comparisons and manual checks](../systems/enemies.md#im-024d--navegación-y-movimiento)

### IM-024E — Actor animation

WoE owns the actor phase, sequence lengths, camera-relative octant and the DOS order of sampling, accrual and decisions. Vortex Core exposes the sampled-interval operation on a caller-owned unsigned counter. This preserves DOS byte wrapping and lets actors and doors consume the same pulse. Both rendering paths use the resident level sprite bank and the existing indexed billboard preparation.

Release used the sibling VortexEngine checkout at `b1fd186` with local changes to `include/vortex/core/rational_time.h` and `tests/vortex/subsystem_contracts.cpp`. Select this checkout with `-DFETCHCONTENT_SOURCE_DIR_VORTEX:PATH=../VortexEngine` when configuring WoE from the repository root. WoE passed 74 tests, Vortex 25, and Extremis RE 72 against this checkout. [DOS comparison and manual controls](../systems/enemies.md#im-024e--animación-de-actores)

## IM-027A — Infrared specification

**Research complete.** See the [IM-027B implementation and validation](#im-027b--native-infrared-vision). The DOS contracts are
[request, priority and power](../original/driver-loader.md#im-027a--order-within-a-play-pass)
and [indexed rendering and oracles](../systems/normal-renderer.md#im-027a--infrared-rendering).
RE-005's two selectors matter even with resident resources. A mode change
affects light programs, visible records and shading before composition.

**Architecture self-review, COMPLIANT for the proposed ownership.**
WoE `25b92acd` on `arch-020-closure` selects the clean sibling Vortex
`8b8819ebe8f6f6a6c968841fa98e9c39022c81e2` in Debug, Release and
arch-021-metal-native. Only .gitignore differs from the FetchContent pin
`814797fd66406c80bc830dd9a282bb9d29205ba7`. The [existing ARCH-021 paths](vortex-rendering.md#production-paths-in-arch-021)
cover the required mechanisms. No change to Vortex, Extremis or production
code in the research step. The plan and acceptance criteria below record the IM-027A proposal before implementation.

#### Minimal IM-027B plan

1. **One game state.** [PlaySession](../../src/app/play_input.h) owns
   [PlayerState](../../src/player/player_state.h), already storing
   SuitSystem::infrared and battery. Keep requested and active mode there,
   initially normal for play. Share the DOS eligibility and XOR operation.
   In [PlayerState::update](../../src/player/player_state.cpp) debit once
   inside the existing 64-tick interval before exposure and force normal
   after recharge on every update when condition requires it. Preserve
   sonar, ECM and repair ordering. Treat FFh as overlay invalidation and retain the request.
2. **Input and time.** In [PlaySimulation](../../src/app/play_input.cpp)
   keep SDLInput::pumpTimed, ModalKeyboard and focus reset. Connect the
   currently unbound [HudSession::requestInfrared](../../src/app/hud_session.cpp)
   in attach_hud. Preserve both shared-area releases and their multiplicity.
   At the input point after lighting, service HUD events before the held
   F8 sample, then movement and the suit update. Apply final requests at
   the next simulated view boundary, before sonar and lighting. Keep the
   active mode stable for the whole pass, including a debit if due on
   manual exit. Suppress CombatLighting::advance while active, retaining
   colors, track counters and random position. Count visits to the keyboard
   handler, including key-up passes. One visit per eligible native play
   update (normally four PIT ticks) is a proposed adaptation. DOS elapsed
   ticks vary. Neither SDL repeat events nor presented frames define it.
   Preserve modal, result, transition and focus handling.
3. **Protect the existing test input.** [prepare_replay](../../src/app/campaign_replay.h)
   enables weaponReplay_ for both 005-weapons and 005-salvo. After modal
   and result/level guards, F8 down with that flag and a HUD currently
   calls consume_for_attack with the attack-mode predicate and 4,4, then
   returns. Keep that priority and exclude replay F8 from held infrared
   sampling. Normal F8 must never trigger the replay flash. Preserve the
   ordinary HUD action independently.
4. **Select resources in WoE.** [LevelAssets](../../src/render/level_assets.cpp)
   already loads [NormalPalette](../../src/resources/normal_palette.cpp)
   and [ShadeTables](../../src/resources/shade_tables.h). Retain H4, contrast,
   DAC[0] and current colors through apply_palette and vortex::palette.
   The 32 translations are loaded but lighting() exposes only 16 resident
   rows plus identity. Supply an infrared IndexedLighting with a selector per t
   independent of depth. For example, a 16×1 selector array can map t to
   16+t with all 32 translations resident. Check atlas size and replacement
   cost before settling on this layout.
   Use withCells in [wall_policy](../../src/render/walls/primary_walls.cpp)
   to select A5 high instead of scene_light and avoid preparing projectile
   lighting for infrared. Preserve normal A0 for recharge. Use a constant
   one-texel C0h sky material with source ceiling key zero in both
   [grid_view](../../src/render/planes/horizontal_planes.cpp) and
   [replace_materials](../../src/integration/gpu_scene.cpp). Keep FFh fill.
5. **Share the prepared scene.** [LevelSprites::visible](../../src/render/sprites/level_sprites.cpp)
   selects the visibility veto by mode, actor +0Ch and the projectile
   override. Feed actor_batch and LevelPanels::prepare through the existing
   IndexedActorLayer. Preserve contact predicates and stipple. Supply
   the same mode to [first_person_weapon](../../src/render/first_person_weapon.cpp)
   through HUD readouts. Keep geometry-only sonar, normal diagnostics,
   single-frame captures and the unshaded test convention independent.
6. **Lifetime and output.** [run](../../src/app/main.cpp) drives
   [PlayLevel](../../src/app/play_level.h). [LevelRenderer](../../src/render/level_renderer.cpp)
   borrows its assets. render, render_into and render_gpu converge at
   State::prepare_scene and IndexedGridFrame::prepare. CPU uses
   IndexedGridFrame::render and compose. Metal uses IndexedGridScene::render,
   the same plane traversal and columns, and PreparedSpanScene::submitIndexed.
   Match the lighting variants and sky at GPU initialization, level changes
   and mode changes. Reuse IndexedGridScene::replace and publish only on
   success. Validate resource failure and retry. A DAC update alone needs
   no atlas replacement. Invalidate retained world/hand output on a visible
   mode change even when DAC bytes match. Preserve Helmet::compose and
   output.present with or without the HUD. Scene destruction releases GPU
   residency and workers before borrowed assets expire. No new render pass,
   framebuffer filter, timer or duplicated palette traversal is justified.

#### Acceptance for IM-027B

- Extend play_input, hud_script_session and player_state_dos with the
  [DOS input and interval matrix](../original/driver-loader.md#im-027a--dos-reproduction).
  Include rejected holds becoming eligible, key release during cooldown,
  simultaneous requests, manual exit on a debit, repair across 8000h,
  focus/modal interruptions and equal simulation under different frame rates.
- Preserve [first_person_weapon.cpp](../../tests/first_person_weapon.cpp)
  normal-input and replay assertions, exercise both replay names and guard
  against a latent infrared request. Cover hand and flash translations
  separately from HUD text, contrast, mode controls, sonar and shared battery.
- Compare the [DOS indexed frames](../systems/normal-renderer.md#dos-oracles-and-limits)
  at 1× before HUD and compare the live DAC separately. Include the Mentor
  and A5 controls, ceiling zero, ordinary and inset walls, secondary faces,
  panels, pickups, alternate sprites and projectile light suppression.
  Capture isolated DOS cases still missing before claiming fidelity.
  Check lighting pause/resume and the next RNG value.
- Follow CPP-QUALITY-001 with a matching baseline, warnings, clang-tidy
  and focused tests. Compare serial/pooled CPU and Metal at 1×–5×,
  normal→infrared→normal, level replacement, failed upload/retry, and the
  existing normal, unshaded and combat lighting references. Measure switch
  cost and steady Release frames. Cross-backend agreement alone cannot
  establish DOS equivalence.

## IM-027B — Native infrared vision

**Integrated on arch-020-closure.** The [IM-027A specification](#im-027a--infrared-specification)
remains the DOS reference. This implementation uses the same Vortex checkout
and ownership reviewed above. No engine, architecture or asset changes.

### Play and presentation

[PlayerState](../../src/player/player_state.cpp) carries two initially
false flags for active and requested infrared across level loads.
[PlaySimulation](../../src/app/play_input.cpp) commits the request before
sonar on each play update, leaves modal time out of the repeat count and
samples input after the trigger. Shared HUD releases accumulate by parity
until that sample. They share the active-mode eligibility test with F8
and bypass its timer. Focus loss and level entry clear pending releases.
One keyboard visit per eligible native update (normally four PIT ticks) is
the timing adaptation. The next eligible held toggle is ten visits later.
Both weapon replays keep their F8 trigger. The HUD release remains independent.

The existing 64-tick suit interval debits the active view, including the
exit pass. Borrow requests normal even if A0 recharge follows. Equality
leaves infrared on at zero. The guard after repair runs on every suit update.
[CombatLighting](../../src/resources/combat_lighting.cpp) returns before
either track or its RNG advances. Independent flash, contrast and HUD
updates remain live. [run](../../src/app/main.cpp) passes one shading choice
to both backends and prevents reuse of a frozen world on a visible switch.
The explicit unshaded world diagnostic retains priority. First-person pieces
use the player mode and existing translation-sensitive layer comparison.

### One prepared scene

[GridResources::lighting](../../src/render/grid_resources.cpp) supplies
the field to the existing wall trace and IndexedGridFrame. Geometry-only
sonar needs no light preparation. Normal keeps scene_light and projectile
illumination. Infrared uses A5 high and a depth-independent 16×1 selector
into [tables 16–31](../../src/resources/shade_tables.cpp). Placement cells
still supply panel, pickup and cell sprite selectors. [LevelSprites](../../src/render/sprites/level_sprites.cpp)
uses the full actor +0Ch, bypasses the normal visibility veto and forces
table 31 for flights and impacts. Values outside 0–15 fail explicitly
because there is no corresponding translation in the supplied bank.
Targeting predicates, alternate columns, stipple and projection stay shared.

[Panorama](../../src/resources/panorama.cpp) reserves column 639 of the
expanded texture, including prefix rows. Normal ends at 511 + floor(255/2)
= 638. [grid_view](../../src/render/planes/horizontal_planes.cpp) groups
all 256 logical columns at origin 639 for the C0h sky. Source ceiling zero
continues to expose that sky. Both modes retain FFh fill and the live DAC.
[IndexedGridScene::replace](../../src/integration/gpu_scene.cpp) installs
identity and all 32 translations together at initialization and level
replacement. Switching mode changes the prepared view without replacing
materials, rebuilding the sky or uploading a new palette. A prototype with
a separate sky material took about 190 ms to enter infrared on Metal
because it replaced the catalog. Both banks now share one catalog.

### Verification and limits

[infrared_test](../../tests/infrared.cpp) checks the stored FNV-1a digests
without distributing any captures. With the private IM-027A directory it
also compares each byte. From a configured build directory, pass absolute
paths to the original directory and the private captures.

```sh
./infrared_test "$original" cpu "$captures"
./infrared_test "$original" metal "$captures"
```

- All 20 [DOS oracles](../systems/normal-renderer.md#dos-oracles-and-limits)
  matched at 1× on CPU and Metal, **0 differing indices out of 839,680**
  per backend. The test maps each index to its own gray value before
  readback. The returned normal frame matches the initial 41,984 indices.
  All three 768-byte DAC samples also match after the first four-tick
  lighting update. The Mentor controls distinguish hidden, visible and
  occluded actors, +0Ch and the two A5 nibbles.
- Serial CPU, four-worker CPU and Metal agree at 1×–5×. The tests include
  an inset selector, secondary-face texel, field and door views, a synthetic
  alternate Mentor and recovery from an invalid Metal target. An actual GPU
  allocation or upload failure was not injected. One of five full
  [transition cycles](../../tests/level_transition_lifetime.cpp) exercises
  infrared through all twelve levels with independent cold loads.
- [Suit](../../tests/player_state.cpp), [keyboard](../../tests/play_input.cpp)
  and [HUD](../../tests/hud_session.cpp) tests cover all eight debit bands,
  rejected holds, timer expiry across key release, different frame pacing,
  simultaneous requests, repair, shutdown, briefing and focus. [Lighting](../../tests/combat_lighting.cpp)
  checks frozen tracks and the next RNG byte in isolation, resumption and
  projectile light suppression. [First-person tests](../../tests/first_person_weapon.cpp)
  check both replay names, tables 24/31 and exact overlay restoration at
  fixed world, clock and DAC.
- Isolated DOS pixels remain unverified for inset and secondary faces,
  panels, pickups, alternate columns, flights, impacts, hands and flashes.
  The native comparisons do not extend the DOS evidence to reduced detail,
  all transitions, physical mouse reach beyond the existing pointer clamp
  or switch audio. The shared DOS rectangle ends at x=319. The native
  pointer reaches x=312 and the tests use the reachable overlap.

### IM-027B validation record

Debug and Release passed 81/81 tests each with GPU enabled, including
equipment, HUD, combat, lighting, animation, normal and unshaded
references. The pre-change baseline passed 79/79 in each configuration.
The Debug baseline lifetime test exceeded an initial 100-second timeout
and passed separately without it. The final Debug run split the three
long Metal tests from the other 78. Focused runs covered the final
capture and visor assertions. CPU Debug with ASan and UBSan passed 7/7
(player state, input, HUD session, infrared, combat lighting, first-person
pieces and transition lifetime). Logs are local under `build/im027b/`.

With `-Wall -Wextra -Wpedantic` the GPU builds were warning-free. The
CPU sanitizer build retained two baseline unused Metal parameters.
clang-tidy 23.1.6 with the project checks reported no project diagnostics
across 22 translation units. Architecture and validation were self-reviewed
against the production paths above, without an independent reviewer.

Release timings in milliseconds at the 000 start pose, 2× and four
workers, excluding initialization, HUD and presentation. Each value is
the median of three rounds after 15 warmup frames. Steady measurements
average 300 frames per round. Each switch measures the first frame in
the new mode. Metal waits for device idle per frame.

| Backend | Baseline normal | Normal | Enter infrared | Infrared | Return to normal |
|---|---:|---:|---:|---:|---:|
| CPU | 0.378 | 0.290 | 0.277 | 0.270 | 0.296 |
| Metal | 1.015 | 1.001 | 0.474 | 0.412 | 1.191 |

These local timings describe switch cost. Small differences in steady
times are sensitive to scheduling. Keeping both banks resident increases
Metal load and memory cost. In the same single-level benchmark,
`/usr/bin/time -l` reported peak process RSS of 708 MiB before and
1,288 MiB after. The separate Release lifetime test peaked at 2,481,392
KiB in its first campaign and retained that high-water mark through the
fifth. RSS covers the whole process and does not isolate GPU allocations.

## IM-028A — Audio original

**CONFIRMADO.** [IM-028A](../systems/audio.md) identifica la vía digital y el controlador musical por sus consumidores. [RSC-007 y RSC-008](../original/woe-rsc.md#rsc-007--smp-resources) describen las 245 muestras, las señales de presentación y los prefijos que el original reproduce. La integración posterior figura en [IM-028B](#im-028b--audio-en-partida). IM-029 conserva la interpretación de SND.BIN, los temas por nivel, instrumentos, temporización y control musical.

### Ruta disponible y límites

Autorrevisión de WoE `9b7def0` y del Vortex local limpio `8b8819ebe8f6f6a6c968841fa98e9c39022c81e2`, seleccionado por `FETCHCONTENT_SOURCE_DIR_VORTEX` en Release. El [pin](../../cmake/Vortex.cmake) `814797fd66406c80bc830dd9a282bb9d29205ba7` solo difiere en .gitignore. [VORTEX-ARCH-001](../../../VortexEngine/docs/architecture-contract.md) y [ARCH-021](../../../VortexEngine/docs/arch-021.md). **COMPLIANT** para el reparto propuesto y la prueba aislada. La ruta de producción de WoE sigue **NOT IMPLEMENTED**.

[main.cpp](../../src/app/main.cpp) crea PlaySession y PlayLevel en `run`, adjunta el HUD cuando procede y termina antes de SDL_Quit. [CMakeLists.txt](../../CMakeLists.txt) todavía no enlazaba los dos destinos de audio con la aplicación al cerrar IM-028A. La configuración de Vortex ya activa SDL3. La sesión debe mantener estables el banco y el contexto del productor durante el cambio de nivel, sin referenciar datos prestados del nivel destruido.

| Responsabilidad | API verificada y uso previsto |
|---|---|
| WoE | [RscArchive::find/read](../../src/resources/rsc_archive.h), nombres y tabla del EXE, eventos, claves, prioridades, exclusión, reloj de admisión por bloque y cuantización DOS. [traceGridCells](../../../VortexEngine/include/vortex/core/geometry/grid_contact.h) de Vortex con `AxisSample::before` permite usar los ejes originales. WoE ordena extremos, incluye el último solo en la vertical y aporta exclusión de fuente y costes A9. |
| Vortex::Audio | [Sample y MixerConfig](../../../VortexEngine/include/vortex/audio/mixer.h) y [ChannelMixer<4>](../../../VortexEngine/include/vortex/audio/channel_pair.h) con `{1,0,1.F}` mantienen un banco compartido, una voz por canal, sin rampas ni bucles. `setSamples` fuera del productor, `replace` o `cues` para cortar o disparar, `active` y `render` para estado y mezcla. |
| Vortex::AudioSDL | [OutputStream](../../../VortexEngine/include/vortex/audio/sdl_player.h) ofrece `open(rate,gain,produce,context,error)`, `withLock` y `close`. El [backend](../../../VortexEngine/src/vortex/audio/sdl_player.cpp) inicializa y libera SDL_AUDIO, gestiona dispositivo, conversión y bloqueo. Cerrar fuera del bloqueo antes de destruir el contexto. `ChannelPlayer<4>` reúne mezcla y dispositivo pero no expone el punto de cuantización posterior a la suma. |

**Prueba de compatibilidad.** En `research/validation/im028a/`, `vectors.py` preparó ventanas de las muestras originales y `check.cpp` ejercitó el mezclador público en C++17 fuera del juego. Para cada byte s de SMP/FST, la columna k seleccionada da `(tabla[4*s+k]−128)/512` como float. Para SPC aislada corresponde `(s−128)/128`. Las cuatro aportaciones están acotadas y las fracciones son binarias exactas. La suma de Vortex no satura prematuramente. Al final se obtiene el índice DOS con `128 + floor(128 * salida)`. Truncar hacia cero cambiaría las fracciones negativas. En reproducción mono float el valor normalizado sería `floor(128 * salida)/128` antes de la conversión al dispositivo.

Se usó un banco por caso para probar las ventanas, con canales libres para el silencio y longitudes reales de 13 en las dos colas. Se llamó a `render` con 137 y luego 263 marcos. Resultado de [las diez referencias](../systems/audio.md#validación-dosbox-x) con el código fuente seleccionado y también con `libvortex_audio.a` de `arch-021-metal-native`, **0 diferencias en 4 000 bytes**. La biblioteca local en `build/Release/_deps/vortex-build` no exportaba `Mixer::setBank`. Para IM-028B regenerar el destino desde la revisión seleccionada. `ctest --test-dir ../VortexEngine/build/arch-021-metal-native -R '^vortex_audio_'` pasó `vortex_audio_consumer` y `vortex_audio_sdl`. Se ha probado la aritmética de las ventanas y la API general. Quedan **PENDIENTES** la secuencia completa a tiempo real, la salida SDL de WoE y el final audible de SPC. La prueba no requiere cambios en Vortex.

### Plan mínimo y aceptación de IM-028B

Plan registrado en IM-028A. Véanse los [resultados y límites de IM-028B](#im-028b--audio-en-partida).

1. Leer las entradas por nombre y validar tamaños y tabla fuera de la devolución de llamada. Conservar la identidad lógica aunque se compartan muestras idénticas. Contrastar las [245 filas](../reference/im028a-audio.csv), incluidos GE/GF, 08.SPC, los extremos de longitud y todo el prefijo SCRS. Probar datos truncados, clave inexistente, longitud no múltiplo de 400 y múltiplo exacto. No inferir un bucle de los metadatos.
2. En los propietarios de cada evento recoger la clave, posición y DL con el orden original. [LevelScript](../../src/world/level_script.cpp) descartaba en IM-028A 2Ch, 37h y el séptimo operando de 15h. Mantener el orden respecto a la presentación y publicar solo si la operación se confirma. En [HudSession](../../src/app/hud_session.cpp) distinguir encolar 1Ah y presentar el mensaje. Probar un guion rechazado sin audio residual. Reutilizar las extracciones de [profile_roll](../../src/world/actor_decision.cpp) sin avanzar de nuevo el cursor aleatorio, también en silencio. Conectar puertas, pasos, disparos, impactos, actores, artefacto y avisos en la simulación, una vez por evento, independientemente de los dibujos.
3. Aplicar las decisiones DOS en WoE y entregar órdenes a los canales Vortex. Verificar límites de coste 1/2, 7/8, 21/22 y 42/43, ambos sentidos, vertical, oblicuas, empates y A9 con puerta abierta y cerrada. Probar repetición, etiquetas distintas, igualdad de prioridad, rechazo, sustitución y FST en voces 0 y 3. Para SPC probar AL→DO, 07→07→11→12, agotamiento, retirada de B252 e interrupción de las cuatro voces. Comparar por separado 8798h/879Bh durante SPC antes de generalizar la exclusión.
4. Usar `OutputStream` a 12 658 Hz y ganancia unidad con `ChannelMixer`. Conservar fronteras de 400 muestras aunque SDL solicite otro tamaño. Aplicar la cuantización final de WoE sin sumar canales en el juego. Evitar E/S, reservas y excepciones en el productor. Contrastar los diez bloques byte a byte antes del remuestreo, el avance de cursores, silencio B277, cambios de nivel, ausencia de dispositivo y cierre. Verificar las secuencias reales de 000 y combates con trazas DOS adicionales donde solo hay evidencia estática. Mantener separados los casos sin demostración auditiva y la ruta de altavoz.

## IM-028B — Audio en partida

**CONFIRMADO en la reconstrucción.** [Original y referencias DOS](../systems/audio.md) · [Inventario](../reference/im028a-audio.csv). Base WoE `9b7def0` en `arch-020-closure`. La revisión local de Vortex `8b8819e` seleccionada por `FETCHCONTENT_SOURCE_DIR_VORTEX` solo difiere en `.gitignore` del pin `814797f`. Autorrevisión **COMPLIANT** según VORTEX-ARCH-001, ARCH-021 y CPP-QUALITY-001. Sin cambios en el motor, excepciones ARCH-014 ni revisión independiente.

[run](../../src/app/main.cpp) crea [GameAudio](../../src/app/game_audio.cpp) una vez antes de adjuntar el HUD. Las capturas de un solo fotograma omiten el dispositivo. [SoundBank](../../src/resources/sound_bank.cpp) usa el RSC de la partida y la tabla del EXE en 5F20h. Conserva los prefijos SCRS, valida longitudes, claves y duplicados y prepara 680 variantes mono de las 245 entradas. Cada SMP y FST aporta cuatro columnas, cada SPC una. El banco pasa al mezclador de Vortex. El productor trabaja con almacenamiento fijo, sin E/S de archivos ni referencias al nivel.

Con autorización del propietario, la partida usa `ChannelMixer<4>` con `OutputStream` de Vortex. `ChannelPlayer<4>` se valida con SDL dummy y carece del punto de control necesario entre suma y salida. WoE ordena `ChannelCue` con `PlayOptions` sin bucle y aplica la admisión de 89A9h y 8654h bajo el bloqueo del flujo. Vortex suma los canales en orden 0–3. WoE aplica `floor(128 × salida) / 128` y conserva el resto de cada bloque de 400 muestras a 12 658 Hz. Una orden entre dos lecturas del mismo bloque afecta al siguiente. Vortex gestiona la conversión al dispositivo. La pérdida de foco pausa el flujo. Si falla la apertura, se registra el error y continúa la partida en silencio. El dispositivo sobrevive al cambio de nivel y a las presentaciones de victoria y derrota, y se cierra antes de destruir el banco y salir de SDL.

| Origen | Integración y alcance |
|---|---|
| [Simulación](../../src/app/play_input.cpp) y [jugador](../../src/player/player_state.cpp) | Paso en el cambio de fase de marcha con A4=0 y clave A3 hexadecimal, disparo aceptado, artefacto S7, cambios F1–F7 e infrarrojo, daño y cruces de 4000h. El receptor de sesión vuelve a enlazarse al instalar otro nivel. |
| [Nivel](../../src/world/level.cpp), [puertas](../../src/world/doors.cpp) y [movimiento](../../src/world/actor_motion.cpp) | `traceGridCells` y costes de A9 al emitir. Apertura manual desde el jugador, automática desde el contacto y cierre en 9Ch. Terna normal y sustitución del nivel 00B. |
| [Actores](../../src/world/actor_decision.cpp) y [proyectiles](../../src/resources/projectile_catalog.cpp) | Reutiliza las extracciones de `profile_roll` y el contador de FS:0060. Disparo del actor, impacto por FS:57D7 o muerte por ficha +4, incluida la mina. Se conservan las reglas de daño y generación de objetos. |
| [Guiones](../../src/world/level_script.cpp), [HUD](../../src/app/hud_session.cpp) y [películas](../../src/app/campaign_presentation.cpp) | 2Ch evalúa la posición al ejecutar y 37h solicita SPC. Se publica en orden tras confirmar el guion. 15h usa el séptimo operando, 1Ah espera a mostrar el mensaje, F0 acompaña al retrato. La presentación consulta los registros SND al avanzar de fotograma. |

### Comprobación reproducible

Con los originales de IM-028A, configurar CMake con `BUILD_TESTING=ON` y el checkout indicado. Situar las diez capturas privadas `*.dma` en `research/validation/im028a/` antes de configurar para activar la comparación directa. Sin capturas se comprueban las huellas de los mismos bloques. Ejemplo para la configuración local de Release desde la raíz.

```sh
cmake --build build/im027b/Release
ctest --test-dir build/im027b/Release -V -R 'audio_|projectiles_'
```

- [audio_mix_dos](../../tests/game_audio.cpp) verificó 7 579 431 bytes de origen, 124 SMP, 21 FST, 100 SPC y 1 085 registros de nueve SND. Incluye datos malformados, muestras de longitud exacta, colas, prioridades, repetición, interrupción y pausa. Se comparó el productor de partida antes de SDL con [las diez ventanas de IM-028A](../systems/audio.md#validación-dosbox-x), una natural y nueve controladas. **4 000/4 000 bytes idénticos**, lecturas de 137 + 263 y colas de 13 según los cursores DOS.
- [audio_events_dos](../../tests/audio_events.cpp) cubre los cuatro rangos espaciales y descarte, guiones confirmados y rechazados, puerta, marcha, ataque, impacto, modos, artefacto, escudo, AN/AL, conversación, aviso y SH en A3. [projectiles_cpu_dos y projectiles_metal](../../tests/projectiles.cpp) observan E3 y R7, el aviso 13 y el impacto E0 tras recargar el nivel, junto a las comprobaciones existentes de estado, cursores y píxeles CPU/Metal.
- `audio_device_sdl` ejercitó `ChannelPlayer<4>` y la ruta de partida con apertura fallida, pausa, avance, cierre y reapertura. En Release se ejecutó la aplicación con vídeo dummy, render software, foco simulado, espacio cada 350 ms y salida a los 3,2 s. Con `SDL_AUDIO_DRIVER=disk` se obtuvieron 135 168 marcos F32LE a 44 100 Hz, canales iguales y 75 915 valores no nulos por canal. Con `im028-invalid` hubo aviso y salida normal. Estas medidas comprueban la entrega a SDL.
- Base con avisos `-Wall -Wextra -Wpedantic` y Metal, 81/81 en Debug y Release. Release final 84/84. Debug 83/83 antes de añadir la prueba de eventos y 14/14 al repetir audio y regresiones afectadas con los últimos cambios. Debug CPU con ASan y UBSan 20/20 tras corregir en la prueba la vida útil del casco prestado al HUD. `clang-tidy` revisó las 17 unidades modificadas sin diagnósticos propios. Quedaron 16 advertencias en cabeceras SDL3. La compilación sin GPU conserva avisos de parámetros sin uso en pruebas ajenas.

**Límites de IM-028B antes de la revisión funcional.** La igualdad es digital y se limita a las ventanas medidas. No acredita la temporización de una partida completa, el remuestreo de cada equipo, el DAC ni el altavoz físico. IM-028B entregaba silencio en la IRQ vacía de salida de SPC. IM-028C corrigió esa decisión. Si llega una señal directa durante SPC se reserva hasta que se libere la voz exclusiva. Es una decisión nativa cubierta con datos sintéticos, sin solapamiento real observado en DOS. A9 superior a Ah y la variante de puerta 6 quedan sin sonido demostrado. Faltan los contextos nativos de SL/SK y el lanzamiento por guion 1Fh. No se asigna un sonido universal de recogida, explosión o clic. Las claves sin llamador identificado, el altavoz de PC y la música de SND.BIN quedan fuera de esta integración. El análisis musical posterior figura en [IM-029A](#im-029a--música-original).

## IM-028C — Revisión funcional del audio

**No aceptada en la segunda escucha.** Comparación con las [secuencias de DOSBox-X](../systems/audio.md#im-028c--secuencias-en-dosbox-x). Base IM-028B local sobre WoE `9b7def0`. La compilación seleccionó Vortex `8b8819e` por la ruta de FetchContent. El commit difiere del pin `814797f` en la lista de exclusiones. El árbol del motor tenía además 28 archivos modificados y 15 nuevos de geometría, render, ejemplos, pruebas y documentación. Audio sin cambios.

| Situación | IM-028B y causa | Resultado de IM-028C |
|---|---|---|
| Briefing 000 | Espacio confirma la espera. La segunda página pide AL y la restauración de H4 conserva esa voz. | Se conserva la secuencia verificada en DOS. En la aplicación sin entrada se reprodujeron AN y AL completas. Con dos pulsaciones, AN se interrumpió y AL siguió hasta agotarse. Una petición posterior de 01 sustituyó AL en una prueba aparte. |
| Fin de SPC | Un único bloque se rellenaba con silencio al liberar la exclusividad. | [GameAudio](../../src/app/game_audio.cpp) alterna los dos destinos de 400 muestras. La IRQ vacía conserva su destino una sola vez. En dos ejecuciones Release con SDL dummy, hasta la muestra 186 000 solo cambiaron los bloques 127 600 y 184 800, con los datos de AN +116 400 y AL +50 000 respectivamente. |
| Conversación 15h | Se enviaba una SPC ordinaria. 11 podía bloquear el diálogo. El aviso interrumpido seguía en su fase anterior. | [HudCommand](../../src/world/level_script.h) identifica 15h. [HudSession](../../src/app/hud_session.cpp) y la [ruta sin casco](../../src/app/play_input.cpp) lo comunican al mismo receptor. Bajo el bloqueo de salida se cancelan las voces y señales directas pendientes y se pide la nueva SPC. El port reúne en una operación el corte y la admisión posterior a la carga DOS. Al salir se reinicia la entrada y duración del aviso pendiente. |
| Retrato | El índice de fotograma previo al avance se comparaba con 1. | F0 pasa de la segunda a la primera actualización al entrar y al salir. En la prueba con conversación se observó F0, AA, AH, F0, AA y después el F0 de salida. |
| Impacto sobre el jugador | [Level](../../src/world/level.cpp) excluía al jugador de la emisión de impacto. La prueba anterior simulaba terreno. | El proyectil BFh de 005 emite G7/B2 al disparar y E3/F2 justo antes del daño en el subpaso 28. Una SPC de daño puede cortarlo. |
| Frecuencia y solapamientos | Las órdenes provienen de la simulación y las transiciones de entrada. La salida avanza por demanda del dispositivo. | Sin cambios de prioridad. Con la misma entrada a 30, 60 y 144 FPS simulados coincidieron los ticks, clases, claves y etiquetas. Diez peticiones de paso, diez G0 separados por 120 ticks. DO/D6 y DC/94 pueden coincidir. En 009, tres usos de 2D dieron tres S7/FF. |

**Autorrevisión ARCH-013/014, COMPLIANT.** Desde [run](../../src/app/main.cpp), CPU y GPU comparten la simulación y el receptor de sesión. El cambio de nivel conserva el dispositivo y vuelve a enlazar el nivel. Las películas siguen enviando señales directas al avanzar. Una captura de fotograma único omite la apertura. No se encontró una orden de vaciado general al restaurar H4 o instalar el nivel. WoE decide la secuencia y el destino DMA. `ChannelMixer<4>::replace`, `cues` y `render` ejecutan parada, inicio y mezcla. `OutputStream::withLock`, `feed`, `pause` y `close` coordinan control, entrega, pausa y destrucción antes del banco. No hay otra cola en la aplicación. Ninguna excepción nueva ni cambios en Vortex.

**Validación.** En macOS, Release con avisos y Metal pasó 84/84. Debug con ASan y UBSan pasó los tres casos de audio y `projectiles_cpu_dos`. `clang-tidy` analizó nueve unidades sin diagnósticos propios. [Pruebas del productor](../../tests/game_audio.cpp) y [secuencias de partida](../../tests/audio_events.cpp) cubren las diez referencias originales (4 000 bytes), lecturas parciales, interrupción, cierre, bloqueo 11 con SH pendiente, briefing, aviso, paso, puerta, ataque e inventario. Repetir con `ctest --test-dir build/im028c/Release -R 'audio_|projectiles_' --output-on-failure`.

Para medir la entrega, registrar las muestras mono F32 y el número de marcos de entrada pendientes justo antes de cada `SDL_PutAudioStreamData`. Comparar `128 + 128 × muestra` con los PCM originales. Con Metal y CoreAudio, Espacio a 1 655 y 2 497 ms desde la primera entrega. Se registraron 91 409 muestras en 311 solicitudes de 293–294, con hasta siete pendientes antes de cada entrega. El primer Espacio llegó con 21 162 ya entregadas. AL empezó en 21 200 y conservó sus 50 686 bytes, relleno y bloque de salida. En SDL dummy con foco simulado, pasaron 697 ms entre entregas durante una pausa de 700 ms y la secuencia de AL se mantuvo íntegra.

**Límites.** Estas mediciones no incluyen la latencia posterior a la conversión ni una escucha comparativa. Los cuatro ticks por paso nativo y los intervalos variables de DOS producen distintas trayectorias y oportunidades de sonido aleatorio. No se ha establecido equivalencia temporal completa de I0 ni de los ataques en partida libre. Los avisos exclusivos pueden descartar órdenes espaciales. La prueba de FPS compara las órdenes, sin garantizar el mismo instante de entrega al dispositivo ante una parada del render. La animación específica de 15h sigue pendiente. IM-029 queda fuera del cambio.

## IM-028D — Reproducción en tiempo real

**Corrección parcial, aceptación abierta.** Misma base de WoE y Vortex que IM-028C. [Comprobaciones DOSBox-X](../systems/audio.md#im-028d--cierre-de-puertas-y-fin-de-dma). En `000-actor-door`, IM-028C emitía DC en el cambio a 9Ch dentro de `LevelDoors::sample_phase`. El actor todavía podía recuperar 20h en esa pasada. En SDL disk se admitieron 13 DC/94 entre 5,759 y 7,221 s. Los doce reinicios truncaron la muestra de 18 876 tras 1 200–2 000 marcos. La nueva prueba `actor_door` falló en ese código.

[PlaySimulation](../../src/app/play_input.cpp) llama ahora a [Level::play_door_closures](../../src/world/doors.cpp) tras actores y proyectiles. Usa la pose actual, la cabecera y el estado final de cada grupo. Cero DC mientras el actor sostiene la puerta. Al quedar libre se observaron ocho solicitudes en unos 0,1 s tanto en disk como en CoreAudio. El original vuelve a pedir DC por pasada en 9Ch, cuatro veces en el control DOS con pasos de distinta duración. En ambas pruebas nativas el aviso exclusivo 11 interrumpió después DC, I6, I8 e I9. DC ya había avanzado 6 400 marcos.

### Recorrido y puntos de medida

1. CPU y Metal utilizan el receptor de sesión de [main](../../src/app/main.cpp). [GameAudio](../../src/app/game_audio.cpp) resuelve la muestra, admite o rechaza bajo el bloqueo del flujo, sustituye la voz y elimina duplicados por clave, clase y etiqueta. La reproducción empieza en cero sin bucle. Los cuatro mezcladores de Vortex avanzan en la preparación del bloque y liberan cada canal al agotarlo. Los marcos preparados aún se entregan aunque la voz ya se haya liberado.
2. Cada 400 marcos mono a 12 658 Hz (31,60 ms), WoE alterna el destino y cuantiza a pasos de 1/128. Si la voz SPC ya terminó al empezar el bloque, se libera la exclusividad una vez y se conserva el destino alterno. En la siguiente preparación se mezcla de nuevo, también sin voces. El cursor de entrega solo cruza al siguiente bloque tras entregar los 400 marcos.
3. `OutputStream::feed` pide el déficit de SDL en tramos de hasta 512 marcos y llama a `SDL_PutAudioStreamData`. Se midieron entradas de 293–294 y salidas de 1 024 marcos estéreo F32 a 44 100 Hz. Registrar antes y después del remuestreo con memoria acotada, vaciada al cerrar. En la traza de órdenes guardar tiempo monotónico, número de bloque, marcos entregados, clave, tipo, etiqueta, canal y máscaras de actividad y espera. Reconstruir las posiciones a partir de inicios y avances de 400, comprobar las máscaras y calcular cada byte con el inventario y la tabla del EXE. Se compara solo la parte entregada del último bloque.
4. Reproducir la misma secuencia de lecturas y escrituras en un flujo SDL independiente. La primera lectura devuelve 1 000 marcos y se completa con 24 de silencio. Las siguientes devuelven 1 024. Tras limitar al intervalo F32 del dispositivo, el resultado coincide muestra a muestra con el postmix. El flujo de comprobación conserva hasta siete marcos de entrada antes de cada entrega y hasta 301 inmediatamente después (23,78 ms). El archivo de disk coincide con el postmix. Estas medidas terminan antes del DAC y no miden la latencia física.

### Secuencias medidas

Usar nivel 000, escala 2 y dos pulsaciones de Espacio hacia 1,65 y 2,49 s. En recorrido, ↑ entre 6,7 y 11,7 s, D entre 12,2 y 14,1 s, F2 a 14,15 s, Ctrl entre 15,6 y 20,1 s y ↑ entre 20,3 y 23,9 s. La variante con carga añade 80 ms en el sondeo de entrada del hilo principal durante intervalos alternos de tres segundos desde 7,2 s. La instrumentación es privada y temporal.

| Controlador y escena | Solicitudes | Marcos mono pedidos y entregados | Bloques generados | Diferencias PCM |
|---|---:|---:|---:|---:|
| CoreAudio y Metal, puerta con actor | 667 | 196 044 | 491 | 0 |
| CoreAudio y Metal, recorrido | 1 378 | 405 020 | 1 013 | 0 |
| CoreAudio y Metal, recorrido con carga | 1 578 | 463 803 | 1 160 | 0 |
| disk, puerta con actor | 627 | 184 287 | 461 | 0 |
| dummy, recorrido | 1 106 | 325 074 | 813 | 0 |

**Límite de la comparación.** La referencia PCM usa las órdenes admitidas por el port. En el recorrido normal, dos pares consecutivos no silenciosos coincidieron (255–256 y 284–285). En ambos se admitió I0/1E de nuevo tras 400 marcos. Hubo 64 inicios y 51 reinicios de I0, diez G0 y diez E0. Con carga, el par 374–375 también coincide con una orden de I0. En la puerta hubo 95 inicios de I6 y 74 reinicios con CoreAudio. DOS admite reinicios rápidos, pero la frecuencia de oportunidades de F340h con pasos nativos de cuatro ticks sigue sin equivalencia demostrada. La agrupación temporal de órdenes puede cambiar bajo carga. No se modificaron las prioridades, el reloj ni la política de SPC.

**Comprobación de regresiones.** [Secuencias](../../tests/audio_events.cpp) cubre el enlace de puerta, la salida de 9Ch, cuatro transiciones entre 000 y 005, la continuidad de AL, entradas a 12/30/60/144 FPS y avisos. [Productor](../../tests/game_audio.cpp) comprueba cada muestra de un disparo aislado, 32 reinicios a 5 600 marcos, AL con un único bloque conservado, saturación, conversación y cancelación, reutilización y periodos prolongados de silencio. En el recorrido normal, tres de los diez disparos llegaron tras 5 600 de los 5 792 marcos de G0. El resto terminó. Con carga se registró un reinicio de E0 tras 4 800. No se demostró que estos cortes concretos difieran de DOS.

Repetir con Release, GPU habilitada, checkout y capturas de IM-028B, mediante `ctest --test-dir build/im028d/Release --output-on-failure`. Se superaron 84/84, incluidos los 4 000 bytes originales. En Debug con ASan y UBSan pasaron 6/6 (audio, entrada y cambios de nivel en CPU y Metal). Sin diagnósticos propios en cinco unidades con clang-tidy. El ejecutable de Release sin trazas internas también entregó los 338 594 marcos solicitados en 1 152 llamadas de CoreAudio. Ocho ejecuciones alternas de cinco repeticiones de la misma prueba de cadencia en Release dieron medianas de 203,25 ms en IM-028C y 207,80 ms en IM-028D. La medida incluye construir los niveles.

**Autorrevisión VORTEX-ARCH-001 y ARCH-021, COMPLIANT.** ARCH-013/014 mantiene una sola ruta de órdenes en juego, con los mismos propietarios y ciclo de vida de IM-028C. Sin modificaciones de Vortex, duplicación del mezclador en producción ni revisión independiente. El diagnóstico local temporal se ejecuta con `sh research/validation/im028d/play.sh` en la estación de prueba. Al salir normalmente deja hasta 120 s de PCM mono, postmix, WAV, solicitudes, voces y resumen en una carpeta privada nueva. Las posiciones de `audio.voices` se expresan en segundos de audio entregado y número de bloque. La posición dentro de una muestra se reconstruye con el inventario y se contrasta con el PCM y las máscaras. El reloj monotónico de los CSV permite distinguir pausas de interrupciones. Las capturas y el ejecutable instrumentado se mantienen fuera del repositorio.

## IM-029A — Música original

**Investigación completada, sin implementación musical.** [Controlador, partitura y escenas](../systems/music.md) · [Referencias por selector](../reference/im029a-music.csv). El objetivo es interpretar los datos originales directamente. El seguimiento del juego requiere conservar cursores de siete canales, fase del reloj, estado del sintetizador y control de volumen durante presentaciones y cambios de nivel.

### Propiedad y capacidades disponibles

Autorrevisión de VORTEX-ARCH-001, ARCH-013/014 y [ARCH-021](../../../VortexEngine/docs/arch-021.md) sobre WoE `9b7def0` con los cambios locales de IM-028A–D. [CMake](../../cmake/Vortex.cmake) fija `814797fd66406c80bc830dd9a282bb9d29205ba7`. El override de `build/im028d/Release` selecciona el hermano `8b8819ebe8f6f6a6c968841fa98e9c39022c81e2` (diferencia confirmada entre commits solo en .gitignore, 28 archivos modificados y 15 nuevos locales, sin cambios en audio). La fila histórica «Audio de W» de ARCH-021 precede a IM-028B.

**COMPLIANT para la ruta existente examinada.** [CMakeLists](../../CMakeLists.txt) enlaza woe_resources con Vortex::Core y Vortex::Audio, y la aplicación con Vortex::AudioSDL. En [run](../../src/app/main.cpp), CPU y Metal comparten un GameAudio de sesión salvo captura de un fotograma. Carga SoundBank, abre la salida y conecta PlaySimulation::attach_audio a GameAudio::play. Si falla la apertura libera el propietario. [PlaySimulation](../../src/app/play_input.cpp) vuelve a enlazar el receptor al cambiar de nivel. La pérdida de foco llama a pause. [GameAudio](../../src/app/game_audio.cpp) usa el mismo produce en referencia sin dispositivo y en la salida. prepare_block conserva las reglas del juego y delega la mezcla de cuatro voces. close cierra la salida antes de liberar voces. El [orden de miembros](../../src/app/game_audio.h) mantiene vivo el contexto hasta cerrar el dispositivo. Sin mecanismos sustituidos, excepciones nuevas ni revisión independiente.

| Propietario actual | Reutilización y límite para música |
|---|---|
| [Core](../../../VortexEngine/include/vortex/core/rational_time.h) | advanceFraction y elapsedTicks para cocientes y restos enteros. Las constantes PIT y la primera espera pertenecen al juego. |
| [Audio](../../../VortexEngine/include/vortex/audio/mixer.h) y [ChannelMixer](../../../VortexEngine/include/vortex/audio/channel_pair.h) | Mixer y ChannelMixer reproducen muestras. MonoTrack permite preparar PCM finito. addSaturated suma muestras ya alineadas a igual frecuencia. No se encontró un sintetizador OPL ni coordinación continua entre fuentes con relojes distintos. |
| [AudioSDL](../../../VortexEngine/include/vortex/audio/sdl_player.h) y [ejecutor](../../../VortexEngine/src/vortex/audio/sdl_player.cpp) | OutputStream::open admite un productor mono float a una frecuencia de origen. feed solicita fragmentos de hasta 512 marcos y llama a SDL_PutAudioStreamData. Reutilizar conversión final SDL, control para lotes ordenados bajo withLock, pause y close. startQueue es otro modo de alimentación del flujo. |

**Recomendación de diseño pendiente de autorización.** WoE valida el recurso, decodifica órdenes y tablas, decide selección, continuidad, pausa y volumen, y especifica las escrituras FM con su orden temporal. Las operaciones reutilizables de programación temporal y síntesis por registro, conversión de frecuencia y mezcla entre fuentes corresponden a Vortex::Audio cuando sean necesarias. Vortex::AudioSDL conservaría la única salida y su ciclo de vida. No se requiere que el motor conozca SND.BIN, el nivel ni las reglas de SPC.

Conservar la vía digital a 12 658 Hz, sus límites de 400 muestras y su cuantización antes de combinarla con FM. Mantener el sintetizador a su frecuencia propia, convertir las fuentes con fase persistente y mezclarlas a una frecuencia común. Evitar que FM consuma una de las cuatro voces, se cuantice como PCM de ocho bits o dependa de dibujar un fotograma. Distinguir la suspensión general por foco del control musical DOS. Medir ganancia y saturación por separado. Quedan por decidir la API común y el núcleo FM. Cualquier cambio en Vortex o dependencia requiere autorización previa.

### Alternativas de síntesis

| Opción | Precisión y coste a verificar | Portabilidad, licencia y mantenimiento |
|---|---|---|
| [ymfm](https://github.com/aaronsgiles/ymfm) | Primer candidato por su modelo explícito [YM3812](https://github.com/aaronsgiles/ymfm/blob/main/src/ymfm_opl.h) con escritura de registros, frecuencia y generación de muestras. Comparar ataques, envolventes y frecuencia con las capturas. Coste local sin medir. | C++14 compatible con el proyecto C++17. El proyecto contempla GCC, Clang y MSVC. [BSD-3-Clause](https://github.com/aaronsgiles/ymfm/blob/main/LICENSE). Revisar avisos, fijar revisión y limitar el adaptador a la interfaz de chip necesaria. |
| [Nuked OPL3](https://github.com/nukeykt/Nuked-OPL3) | Contraste con el emulador configurado en DOSBox-X. Verificar modo compatible, retardos internos y diferencias de versión. [DOSBox-X](https://github.com/joncampbell123/dosbox-x/blob/master/src/dosbox.cpp) señala mayor coste de CPU para Nuked. | API C, LGPL-2.1 o posterior según la [cabecera](https://github.com/nukeykt/Nuked-OPL3/blob/master/opl3.h). Revisar distribución y enlace antes de elegirlo. Comprobar compilación y evitar doble remuestreo o doble retardo al usar WriteRegBuffered o GenerateResampled. |

No se instaló ni se midió ninguna biblioteca. Antes de decidir, comparar la misma traza en Release en ARM64 y x86-64, medir CPU y duración máxima del callback con siete canales, cambios de programa, SPC y efectos, y comprobar disponibilidad de compilación y mantenimiento de cada revisión. Conservar pruebas tras cada actualización. La conversión a MIDI perdería el control directo de operadores y ataques. WAV, MP3 y OGG fijos tampoco resuelven la pausa sin reataque, los bucles independientes ni los cambios de nivel. Reservar las capturas para comparación.

### Plan mínimo de IM-029B

1. Validar en WoE el formato y los límites sobre la edición identificada. Comparar sin dispositivo las seis secuencias completas con el CSV, incluidos registros redundantes, fase inicial, volumen y reanudación. Exigir los mismos resultados con distintas divisiones de la demanda de audio.
2. Presentar para aprobación el alcance del motor y de la biblioteca antes de incorporarlos. Validar el mecanismo genérico con datos sintéticos de otro consumidor y comprobar compatibilidad de Extremis. Comparar las dos alternativas con los mismos registros y tiempos, y medir los intervalos dentro de cada fila antes de decidir la fidelidad.
3. Tras autorización, conectar la política musical a la sesión común y comprobar inicio, salto, transición, reentrada, opciones y cierre en las rutas existentes. Verificar FM aislada y con PCM, conservar los 4 000 bytes originales de IM-028A y las regresiones de efectos. Comparar CPU y Metal, salida sin dispositivo y dispositivo real, carga variable y escucha del propietario. No atribuir una escena al selector 1 mientras falte evidencia.

## IM-029B — Reproducción musical nativa

**Implementado. El propietario confirmó música durante la partida.** [Original DOS](../systems/music.md) · [Inventario y SHA-256](../reference/im029a-music.csv) · [API FM](../../../VortexEngine/docs/audio.md#optional-fm-synthesis). WoE `9b7def0` y Vortex `8b8819e`, ramas locales `arch-020-closure` con las modificaciones previas descritas en IM-029A. El pin publicado `814797f` carece de esta ampliación. Se ha conservado el pin y utilizado el checkout hermano mediante el override de FetchContent. El paquete FM evaluado tiene la huella de fuentes `9f3ac1672476b353df467e8d8136f041535c459396cab6dd9deeff16acf29ade`.

### Ejecución

Desde la raíz de WoE con los originales locales, CMake, SDL3 y las herramientas Metal disponibles, configurar y compilar en macOS con `cmake -S . -B build/im029b/release -DFETCHCONTENT_SOURCE_DIR_VORTEX="$PWD/../VortexEngine" -DVORTEX_ENABLE_FM=ON -DVORTEX_ENABLE_GPU=ON -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DCMAKE_CXX_FLAGS="-Wall -Wextra -Wpedantic" && cmake --build build/im029b/release -j6`. La primera configuración con FM descarga la revisión indicada abajo. La compilación local ya está preparada.

```sh
SDL_GPU_DRIVER=metal SDL_AUDIO_DRIVER=coreaudio ./build/im029b/release/WrathOfEarthRE --gpu --scale 2
```

- En IM-029B y en los diagnósticos directos, F10 recorre 250 → 0 → 25 → … → 250. Es un acceso nativo al comportamiento de opciones de 44E3. Una pulsación mantenida cuenta una vez. Cero libera las notas y congela la partitura. La pérdida de foco suspende toda la salida. Desde IM-030 el perfil interactivo reserva F10 para el menú y usa F11 para la música.
- `--no-music` mantiene la ruta digital a 12 658 Hz. `--no-effects` omite el banco digital completo, incluidas las voces. `--music-only N` permite escuchar de forma aislada cualquiera de los seis selectores 0–5 hasta Ctrl+C. El selector 1 sigue sin escena asignada.
- **Estado histórico anterior a IM-030.** La aplicación entra directamente en el nivel solicitado. El arranque del reloj conserva la espera inicial de 256 interrupciones incluso en esta entrada directa. No hay menú inicial, introducción completa, demo automática ni retorno interactivo al menú en el port actual. Pueden oírse la pieza 0 en audición y el reinicio antes de la derrota. Tras los créditos de victoria se envía la orden de retorno y el programa sale. No se han añadido escenas. Se usa de partida el volumen 250 de la edición de referencia. El port no lee ni modifica WOE.CFG.

### Elección del sintetizador

Se evaluaron [ymfm 7c14828](https://github.com/aaronsgiles/ymfm/tree/7c14828549bcfc0fde5347aa32518eb25386d68b) y [Nuked OPL3 267ec68](https://github.com/nukeykt/Nuked-OPL3/tree/267ec689abd2792469698a85bec1ebb4d57254ce) en macOS ARM64 con Clang, optimización O3. Para cada uno se tomaron los primeros 12 s de cada una de las seis trazas desde frío, cinco repeticiones alternando el orden, 72 s por repetición. Se midió tiempo de CPU del bucle de escritura y generación mediante clock(), excluyendo lectura, construcción y guardado. Memoria aproximada por instancia según sizeof más bytes solicitados por operator new al construir, sin contar el asignador, ejecutable, trazas ni búferes de medida. No equivale al RSS del proceso.

| Núcleo | Frecuencia | Mediana de CPU por segundo generado | Estado por instancia | Similitud de envolvente / espectro al inicio de 0 |
|---|---:|---:|---:|---|
| ymfm YM3812 | 49 716 Hz | 2,020 ms | 10 760 B | 0,99999 / 0,99365 |
| Nuked OPL3 compatible | 49 716 Hz | 9,597 ms | 20 960 B | 1,00000 / 0,99953 |

Se eligió ymfm por el modelo específico YM3812, su coste, integración C++ y [licencia BSD de tres cláusulas](../../../VortexEngine/licenses/ymfm.txt). Nuked se aproximó más al espectro medido. Se utilizó exclusivamente para contraste local. La [declaración de Vortex](../../../VortexEngine/src/vortex/CMakeLists.txt) fija la revisión y verifica el archivo. [NOTICE](../../NOTICE) conserva el aviso. La opción de Vortex está desactivada por defecto. WoE solicita FM salvo desactivación expresa con `-DVORTEX_ENABLE_FM=OFF`. En una revisión antigua del motor se avisa y queda disponible la vía digital.

### Propiedad y secuencia de ejecución

**Autorrevisión VORTEX-ARCH-001, ARCH-013/014 y ARCH-021, COMPLIANT.** Sin cambios estructurales ni excepciones nuevas. Sin revisión independiente. Se examinó la ruta de [IM-029A](#propiedad-y-capacidades-disponibles) desde el consumidor hasta la liberación. La ampliación está dentro de Audio y reutiliza Core y AudioSDL. Las API de mezcla y salida existentes se mantienen.

1. [Music](../../src/resources/music.cpp) lee SND.BIN y los doce selectores de WOE.EXE. Antes de abrir el dispositivo comprueba tamaño, punteros little-endian, programas y límites de las notas. Sigue listas, sustituciones y patrones hasta repetir el estado de decodificación por línea. Conserva el punto de repetición y las órdenes temporizadas. Los seis temas fijan una sola transposición global antes de la primera nota. Se rechazan ciclos sin tiempo, combinaciones fuera del banco y órdenes ajenas al inventario. Los límites de preparación y trabajo por fila corresponden a esta edición. No es un intérprete de código x86 ni de controladores arbitrarios.
2. [run](../../src/app/main.cpp) abre una sesión común para CPU y Metal. El modo de captura de un fotograma sigue sin audio. [PlaySimulation](../../src/app/play_input.cpp) enlaza el nivel antes del briefing y conserva la pieza entrante durante los cambios de página. En 003 mantiene la saliente durante A3/A4/A9. enter_level envía la selección al instalar el destino. Reentrar en el mismo nivel conserva la posición y cambiar de nivel reinicia incluso el mismo selector. finish pide 0 al producirse el resultado, después de la secuencia de victoria o antes de la derrota.
3. [GameAudio](../../src/app/game_audio.cpp) serializa las órdenes mediante OutputStream::withLock. En el productor, [FmSynth](../../../VortexEngine/src/vortex/audio/fm.cpp) aplica la cola de registros, genera FM y solicita el PCM bajo demanda. `vortex::advanceFraction` conserva la fase de PIT y de conversión. WoE recibe `1193182/4659` interrupciones por segundo, cuenta 256 y luego grupos de cinco, y suma el tempo módulo 256. No hay temporizador de renderizado para la música. Las escrituras conservan su orden. Se eligieron 49 µs por par como aproximación a los [32 intervalos medidos](../systems/music.md#interfaz-con-el-juego). La cola de 256 admite la ráfaga observada más larga de 103. La detección se reproduce como escrituras de inicialización, sin sondear hardware.
4. La generación digital mantiene ChannelMixer<4>, SPC, 400 muestras y cuantización previa. El motor interpola PCM causalmente desde 12 658 Hz hasta 49 716 Hz con un marco de historia y conserva el resto entre callbacks. Se usan ganancias fijas 0,6 FM y 0,4 PCM para reservar margen, tomando como referencia la relación aproximada 1,5 entre el RMS FM de DOSBox-X y el sintetizador en la introducción. Es una decisión de mezcla nativa, pendiente de escucha. AudioSDL entrega un único flujo y SDL efectúa la conversión final. Sin archivos, asignaciones del secuenciador ni bloqueos adicionales en el productor. El cierre detiene el flujo antes de destruir el chip, y la reapertura lo reinicializa. Un recurso musical inválido se comunica sin impedir la reproducción de los efectos.

### Comprobaciones y límites

- Ejecutar `ctest --test-dir build/im029b/release --output-on-failure`. [music_dos](../../tests/music.cpp) reproduce las interrupciones y [contrasta](../../tests/music.py) las capturas temporales con las seis huellas de IM-029A. Coincidieron 494 138 escrituras ordenadas en 260 000 llamadas del controlador, incluidos al menos dos ciclos por selector. También se ensayan errores de formato, volumen, reanudación, primera espera y selección. En la prueba local prolongada se sintetizaron 252 656 439 marcos, unos 84 min 42 s. Tras cada bloque de hasta 983 marcos el recuento coincidió con `floor(marcos × 1193182 / (49716 × 4659))`. Ninguna escritura rechazada ni saturación. Picos absolutos sin ganancia de salida entre 0,390 y 0,525.
- [audio_mix_dos](../../tests/game_audio.cpp) conserva los 4 000 bytes originales de diez bloques. Para cada pieza se comprobaron los primeros 12 s con entregas repartidas a 12 y 144 FPS y huellas propias de ymfm. Estas huellas detectan regresiones nativas. La prueba de mezcla compara cada marco con la suma independiente de FM y PCM durante AL, pasos y efectos simultáneos, pausa y cambio de nivel. [audio_events_dos](../../tests/audio_events.cpp) incluye 12, 30, 60 y 144 FPS, controles y cambios de nivel. [campaign_endings](../../tests/campaign_endings.cpp) comprueba las órdenes durante las transiciones y ambos finales en CPU y Metal.
- Comparación acústica con las [capturas multipista de IM-029A](../systems/music.md#sonoridad-y-coexistencia-con-pcm). Retirar la ganancia nativa para comparar el chip, alinear por primer valor no nulo, interpolar a 48 kHz y tomar seis segundos. Similitud coseno de 60 RMS de 100 ms y de las magnitudes concatenadas de los bins 1–1023 de la FFT sobre los primeros 4 096 valores de cada ventana, con Hann. En producción, selector 0, RMS 2 833,86 frente a 4 246,11 en DOSBox-X y similitudes 0,99999 / 0,99363. En el briefing de 000, selector 4, se buscó la mejor alineación de envolvente en pasos de 10 ms entre 0 y 190 ms por la cola de la pieza anterior. A 50 ms de desplazamiento de la captura DOS, 0,98133 / 0,87584. Ese desplazamiento solo se aplicó al análisis. No hay igualdad de onda ni prueba sobre una tarjeta física.
- Prueba de la aplicación con Metal, CoreAudio, foco e input de prueba, salto, movimiento y disparo durante 17 s. Se entregaron 845 824 de 845 824 marcos, sin fallos de entrega ni saturación, pico absoluto 0,407. También se probaron dummy y disk, con 208 896 y 210 944 marcos. La salida disk coincidió con la captura postmix. Es una medida digital previa al DAC. Se verificaron los seis selectores por línea de órdenes, las dos desactivaciones por separado y el silencio con ambas.
- WoE Release pasó 85/85 frente a 84/84 antes del cambio. Debug con ASan y UBSan pasó los seis casos de audio, secuencias y finales. La variante sin FM pasó las cuatro pruebas de audio y secuenciador. Vortex con FM sin SDL pasó 40/40 y sin FM con SDL 46/46, incluido el cliente instalado. También se compiló y ejecutó [fm.cpp](../../../VortexEngine/tests/vortex/fm.cpp) fuera del árbol con solo el componente Audio instalado. Dos casos portables con sanitizadores. Extremis RE `1c1b5cd` con el checkout hermano pasó 5/5 con FM activada y desactivada, incluidas las pruebas de audio original, nativo y pasos. Clang con avisos y clang-tidy sin diagnósticos propios en las unidades afectadas. Los avisos de SDL3 y ymfm se separaron de los del proyecto. No se validaron otras plataformas.
- Material local en `research/validation/im029b/`. Comparación en bench.cpp, compare.py, level.py, render.cpp y sus registros. Comprobación larga en drift.cpp y drift2.log. Capturas del dispositivo en live2-stats.log y los ficheros pre y postmix. Se mantienen privados los datos y las trazas. La revisión de propietario sigue pendiente.

## ARCH-022

The canonical sibling or explicit `FETCHCONTENT_SOURCE_DIR_VORTEX` supplies the LevelSource API. The historical FetchContent revision is unchanged. The new [provider](../../src/integration/level_source.cpp) is a separate static target named `woe_source`. Run the SDK client `woe_levels` with the directory containing the reference EXE, LIB and RSC and a zero-based ordinal or `all`. The tests `woe_world` and `woe_catalog` check the first level and the complete catalog. No resources are included in the SDK.

LevelAssets still owns loading and scenario initialization. The provider publishes all ten native attribute planes, a 128 by 128 grid with full and inset faces, directed materials, secondary bands, panorama, floor and ceiling images, sprites, start, items, actor poses and panel dynamics. Positions are in cells. A9 remains a host contact policy. Wall and ceiling zero keys, transposed columns and the native stipple color stay with the adapter. `panel_slot` supplies both the actual renderer and the reader with travel-dependent mode 4 frames and the mode 6 exception. Device translations and transient lighting caches are outside the snapshot.

`LevelRenderer::State::materials` translates the native digit windows. Core `IndexedPatches` stages immutable-source copies, tracks mappings, identifies single-slot updates and commits after successful publication. Existing `replace_materials` owns resident scene updates. Clear the staging state on level replacement. CPU selection and GPU creation both call the same material path.

`GameAudio::produce` uses `BlockStream` with two slots and 128 quantization steps. Speech completion, deferred voices, gains and cue order stay in the host. A suppressed refill preserves that slot. `author_art.cpp` uses PresentationSDL for surface scaling, generated pixel traversal, texture filtering, blending and ownership. The original type design, image source and animation remain local. See the audio device, author intro, panel, scene and runtime video tests.

### External editing host

Build `woe_source` with the canonical Vortex checkout and use `woe_source-Release.cmake` from the Release build directory in a matching host. Supply the original resource directory at runtime. The provider publishes the native facing convention, panorama crop, secondary strip heights and per-side exposure, along with panel obstruction, sprite poses and the original cell channels. Exposure follows entry from an uncovered neighbor. The game retains the projection tables, lighting rules, animation and panel behavior.
