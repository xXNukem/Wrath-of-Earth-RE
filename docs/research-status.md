# Research Status

## Current milestone

[WOE-VDL-003](lighting/continuous.md) replaces the stepped base only in the opt-in RGB path. The shared field now reconstructs ambient joints. Indexed receivers follow subcell anchors. The editor and game share [partial lighting profiles](lighting/profiles.md). Matched open edges and synthetic subdivision tests establish a limited continuity result. Occluder-adjacent seams and Windows presentation remain separate validation questions. No new interpretation of DOS executable fields is implied.

[WOE-VDL-002](lighting/overview.md) extends the optional VDL-001 indexed RGB path with calibrated ambient and sky, openings, local diffuse transfer, emissive texels, held-object response and [combat lighting](lighting/combat.md). Original remains the default. CPU and Metal passed the [local validation](lighting/validation.md). The [camera survey](lighting/level-review.md) covers the initial level geometry. Native Windows verification, exhaustive scripted states and the [dense-scene cost target](lighting/performance.md) remain open.

[WOE-FIX-001–004](integration/issues.md) covers adjacent DOS files, startup diagnostics, physical output aspect and live video settings. [WOE-FIX-003](integration/issues.md#woe-fix-003) confirmed that the Windows beta DLL lacked Vulkan and reproduced a failed automatic selection under Wine. Native Direct3D 12, Vulkan and Auto tests and performance measurements remain open.

[WOE-MODERN-001G](integration/modern-001.md#woe-modern-001g) restores 616 cyclic placements and 50 random placements. The [DOS cell pass](original/woe-rsc.md#cell-animation) consumes the shared random table even off screen. Timed probes match all records in 000 and 002 and two views of 000. The later [demo trajectory](systems/menus.md) still diverges. Historical replays retain the old random consumption.

[WOE-MODERN-001F](integration/modern-001.md#woe-modern-001f) restores ATTACK-only firing and INVENTORY-only use and drop in MODERN. [DOSBox-X probes](systems/hud.md#permisos-de-los-instrumentos) cover all seven trigger modes and pending sonar in SEARCH and ENERGY SAVING. Historical MODERN journal segments retain their recorded semantics.

[WOE-MODERN-001E](integration/modern-001.md#woe-modern-001e) adds contextual interaction and fixed and temporary HUD control to MODERN. The original CLASSIC paths and previous control journals remain supported. The focused tests use controlled poses and scenario conditions. Owner playtesting remains pending.

[WOE-MODERN-001C](integration/localization.md) adds Spanish and optional subtitles to the native presentation paths. All 372 inventoried game text fields and 100 SPC keys have Spanish coverage. Independent language review and a continuous playthrough in Spanish remain open.

[WOE-MODERN-001B](integration/modern-001.md#woe-modern-001b) corrects the near-wall height limit in expanded views while retaining the DOS sprite cutoff and classic projection. The owner’s visual review of the wall correction is pending.

[WOE-MODERN-001A](integration/modern-001.md#woe-modern-001a) replaces the rejected helmet cutouts with independent instruments and adjusts first-person placement. The owner reported generally satisfactory results and flagged the wall distortion addressed in 001B.

[WOE-MODERN-001](integration/modern-001.md) adds configurable wide views, the optional helmet surround, CLASSIC and MODERN input and the startup credit. [DOS cursor dispatch](systems/hud.md#ordinal-de-movimiento) explains the corrected right-hand turn. The owner reported a satisfactory base test. Artistic and hands-on acceptance of this update remains open. Direct state serialization remains a separate future task.

[WOE-BASE-FINAL-001](integration/base-final.md) integrates [menus, the demonstration and save slots](systems/menus.md), presentations, nine previously missing [scenario actions](systems/scenario-interaction.md) and GPU atlas improvements. IM-026 powered scans and A6 edits were implemented in IM-020D. The eleven exits and final condition have controlled tests. A continuous campaign by ordinary controls, the later demo trajectory and long multi-level save recovery remain open. The owner confirmed in-game music and provisionally accepted the IM-028D corrections. Final acceptance is reserved to the owner.

### Earlier milestones

[IM-029A](systems/music.md) verified the AdLib controller, seven melodic channels, ten programs and [six scores](reference/im029a-music.csv). DOSBox-X confirmed selection for all twelve levels, continuity through presentations, suspension and restart, and simultaneous FM and digital audio. Selector 1 plays in isolation. Its use by the game remains unresolved. [IM-029B](integration/implementation.md#im-029b--reproducción-musical-nativa) plays the six scores using the optional Vortex YM3812 synthesizer. Native traces matched all 494,138 register writes. The DOSBox-X timing measurement supports an average inter-write interval. Exact instruction-level timing, physical hardware timbre and owner listening approval remain open.

[IM-028A](systems/audio.md) identified the four Sound Blaster voices, exclusive SPC path and separate music driver. [IM-028B](integration/implementation.md#im-028b--audio-en-partida) connects gameplay, steps, speech and presentations to Vortex. The production path matched all 4,000 reference bytes across ten DOSBox-X blocks before device conversion. [IM-028C](integration/implementation.md#im-028c--revisión-funcional-del-audio) confirmed that AL continues after skipping the briefing in DOS. It corrected the final DMA block, conversation interruption, pending messages, portrait cues and player impacts. The owner still heard stalls after IM-028C. [IM-028D](integration/implementation.md#im-028d--reproducción-en-tiempo-real) moved the closing sound check after actor and projectile updates. CoreAudio traces reproduced rapid actor restarts on new commands. No uncommanded indefinite DMA replay was observed. Exact actor timing, other audible stalls, untraced callers, PC speaker validation and functional acceptance remain open.

IM-027A verified the [infrared control and power cycle](original/driver-loader.md#im-027a--order-within-a-play-pass) and [driver differences](systems/normal-renderer.md#im-027a--infrared-rendering) in the reference binaries and DOSBox-X. [IM-027B](integration/implementation.md#im-027b--native-infrared-vision) integrated the mode and matched the 20 DOS index captures and three DAC samples on CPU and Metal. Isolated DOS references for secondary paths remain pending.

IM-025 is closed. All 77 WoE tests passed in both Debug and Release, including combat damage, loot, defeat, the 00B victory condition and CPU/Metal lighting. IM-033 covers polish and IM-034 covers optimization. [Final validation and remaining dependencies](systems/combat.md#cierre-de-im-025)

IM-025E reproduces projectile lighting, animated shade selectors, VGA palette cycling and deployed explosives. Both native 005 scanouts matched DOSBox-X at every index. [Combat graphics](systems/combat.md#im-025e--luz-paleta-y-explosiones)

IM-025D connects lethal suit damage to the shared WO/DE presentation. DOSBox-X confirmed the live-scene fade, the final suit update and the two random cursors. [Combat defeat](systems/combat.md#im-025d--derrota-del-protagonista)

IM-025C connects lethal impacts to item drops, actor animation, occupancy release and the original campaign death predicate. [Mentor and 00B verification](systems/combat.md#im-025c--muerte-de-actores-y-botín)

IM-025B resolves player and actor damage at impact, including the allied-fire variable and the original suit and ECM draws. Release passed 75/75 WoE tests. [Combat validation](systems/combat.md#im-025b--resolución-del-daño)

IM-025A traced projectile and contact damage, suit deterioration, actor death and the campaign death predicate. IM-027A later identified actor byte +0Ch as the infrared translation selector. [DOS comparisons and original formulas](systems/combat.md)

IM-024 is closed. WoE passed 74/74 tests in both Debug and Release. Vortex passed 25/25 and Extremis RE passed 72/72 with the local timer extension. [Manual acceptance, final validation and remaining dependencies](systems/enemies.md#cierre-de-im-024)

IM-024F connects enemy attacks to the shared projectile pool and delivers contact and impact events for IM-025. DOSBox-X reproduced the Subducator’s BFh and the Rad-out’s contact frame. [Measurements and manual commands](systems/enemies.md#im-024f--ataques-efectivos)

IM-024E advances actor animation from the PIT clocks before decisions. DOS-selected images agree with the live CPU and Metal views at scales 1–5. [Actor animation and manual commands](systems/enemies.md#im-024e--animación-de-actores)

IM-024D connects the eight actor headings, live occupancy and linked door waits. DOSBox-X reproduced the Rad-out pursuit and the crossing of both level 000 door leaves. [Movement, DOS measurements and manual commands](systems/enemies.md#im-024d--navegación-y-movimiento)

IM-024C connects actor decisions to the play loop. The DOS comparisons cover ranged and contact decisions, directional sight, script changes, PIT timers and both random cursors in record order. [Actor decisions and DOS comparisons](systems/enemies.md#im-024c--decisiones-de-los-actores)

IM-024B loads the level actor profiles and preserves both DOS random streams. The twelve levels share the original actor records across scripts, occupancy and sprite preparation. [Actor model and Release validation](systems/enemies.md#im-024b--modelo-de-actores)

IM-024A catalogued 2,472 type-4 placements across all twelve levels. DOSBox-X confirmed ranged and contact activation, an obstructed sight line, directional detection and a double-door request. [Actor catalog, formulas and measurements](systems/enemies.md)

IM-023 is closed. WoE passed 71/71 tests in both Debug and Release. Vortex passed 25/25 and Extremis RE passed 72/72 with the local incremental line extension. [Final validation and outstanding dependencies](systems/weapons.md#cierre-de-im-023)

IM-023E completes the F3 catalog and ammunition gauges, the F2 radar and multi-target indicators. The HUD reads the session weapon state and the acquisition results used for firing. [DOS comparisons and manual controls](systems/weapons.md#im-023e--instrumentos-de-armamento)

IM-023D connects Ctrl, target acquisition, seven projectile types and animated impacts to the play loop. Level 005 reproduces four independent launches. The level 000 door admits or stops the same shot according to its current opening. [Validation and manual controls](systems/weapons.md#im-023d--disparo-y-proyectiles-en-partida)

IM-023C reproduces the first-person hands, seven weapons, recoil, muzzle flashes and rearming indicator. CPU and Metal share the retained HUD composition. [DOS comparisons and manual replay](systems/weapons.md#im-023c--manos-y-armamento-en-el-visor)

IM-023B connects the original weapon catalog, ammunition pickups, selection and PIT reload to session state. [Weapon model and validation](systems/weapons.md#im-023b--estado-de-sesión)

IM-023A traced all seven suit weapons. DOSBox-X verified resource costs, target-dependent launches, projectile steps, door contacts and HUD draw selectors. The four-target measurement supplied original instance offsets to the acquisition slots. [Catalog and DOS evidence](systems/weapons.md) · [Vortex responsibilities](integration/vortex-rendering.md#im-023a--armas-y-proyectiles)

IM-022 is closed. Debug and Release each passed all 64 WoE tests, including the 00A→00B exit with the alien key collected in play and the inventory HUD on CPU and Metal. [Manual acceptance, validation and outstanding dependencies](systems/inventory.md#cierre-de-im-022)

IM-022E connects item and scenario events to the session inventory. The original scripts control card acceptance, item consumption, and the 00A exit with an unselected alien key. [Access tests and manual controls](systems/inventory.md#im-022e--accesos-y-progresión)

IM-022D connects the ten inventory rows, selected icon, pickup prompt and original mouse buttons to session actions. Seven DOS frames cover selection, use and discard at scales 1×–5× on CPU and Metal. [Inventory HUD and controls](systems/inventory.md#im-022d--inventario-en-el-casco)

IM-022C connects manual and automatic pickup, slot use and discard to the live ground list. CPU and Metal share its sprite preparation. [DOS comparisons and manual replay controls](systems/inventory.md#im-022c--acciones-durante-la-partida)

IM-022B loads the item catalog and all twelve ground lists. The session keeps its slots and selection across level changes. [Model ownership and references](integration/implementation.md#im-022b--inventory-and-ground-objects)

IM-022A traced the original inventory and floor lists. DOSBox-X confirmed pickup, discard, persistence across 005→006, slot selection, consumable effects and the access checks in 000 and 00A. [Item data, script operations and measurements](systems/inventory.md)

IM-021E closed IM-021 and phase two. Debug and Release each passed all 57 WoE tests, including CPU and Metal presentation. IM-022 covers inventory and pickup, the next campaign dependency. [Phase two closure and outstanding work](systems/level-progression.md#cierre-de-la-segunda-fase)

IM-021D.2 corrected the lower WO/DE image using direct DOSBox-X scanout. Pixel comparisons also cover the top of the panorama and the helmet opening. [Defeat screen](systems/level-progression.md#im-021d2--pantalla-de-derrota) · [Sky evidence](systems/normal-renderer.md#extensions-and-open-identifications)

IM-021D.1 traced the health write and the WO/DE defeat presentation through the return to the DOS menu. CPU and Metal present the alternate ending before releasing the session. [DOS timings and current menu boundary](systems/level-progression.md#im-021d1--final-alternativo-de-003)

IM-021D plays both outcomes of 003 and the 00B finale from the original campaign resources. The isolated replay commands exercise the same script conditions used in play. [Sequence timings, DOS evidence and manual controls](systems/level-progression.md#im-021d--secuencias-y-desenlaces)

IM-021C preserves player and interpreter state across level loads. Five consecutive passes through all twelve levels exercised CPU and Metal resource replacement. [Transition state and resource lifetimes](systems/level-progression.md#im-021c--estado-y-recursos-durante-la-carga)

IM-021B executes the twelve entry scripts and validates the eleven sequential exits against their original conditions. [Interpreter coverage and dependencies](systems/level-progression.md#im-021b--intérprete-y-dependencias)

IM-021A traced the eleven campaign exits and the finale. DOSBox-X verified the 003→004 sequence, the 005→006 request and a controlled re-entry into 005. [Routes, arrival poses and persistence](systems/level-progression.md)

IM-020 is closed for player state, special movement, environmental effects, HUD faults and sonar. [Final validation and outstanding dependencies](integration/implementation.md#im-020e--player-state-and-special-movement-closure)

IM-019 is closed for the level 000 HUD. Manual acceptance and the remaining five-draw use acknowledgement are recorded with the [validation and milestone dependencies](integration/implementation.md#im-019f--hud-closure).

IM-018 is closed for level-000 scenario interaction. The 000→001 exit provides the baseline for IM-021. [Final validation](integration/implementation.md#im-018d--level-000-closure) · [Pending interpreter dependencies](integration/implementation.md#pending-interpreter-dependencies)

IM-017 closed level-000 panels and doors. IM-028 covers door sounds. [Panel validation and remaining graphical limitation](integration/implementation.md#im-017f--level-000-closure)

The [architecture review](integration/implementation.md#arch-001-to-arch-003--current-module-ownership) records module ownership and cross-consumer validation. The [IM-034 measurements](integration/base-final.md) cover the updated renderer.

[IM-013 closed](integration/implementation.md#im-013f-movement-and-collision-phase-closure) for digital movement and static terrain collision. Debug and Release each passed 21/21 WoE tests, including graphics references and frame-cadence independence.

IM-013A confirmed the live timer, digital speed limits, turn integration and translation step budgets. IM-013A.2 verified all 16 longitudinal acceleration and decay coefficients and their selection by the A5 high nibble. IM-013A.3 confirmed the signed error recurrence, octant dispatch and longitudinal-first interleaving for unobstructed oblique motion. See [player motion](systems/player-motion.md).

IM-020A verified forced terrain steps, script relocation, environmental exposure, suit recharge and HUD condition thresholds in DOSBox-X. [Player state and special movement](systems/player-motion.md#im-020a--player-state-and-special-movement)

RE-009 assessed Vortex rendering compatibility and established the [incremental level-000 roadmap](integration/vortex-rendering.md). IM-001 established the native application and build. IM-002 validated the native WOE.RSC reader against all 309 entries and their manifest digests. IM-003 verified the complete first compressed stream, ten map attributes and 256 library slots for each of the twelve levels against the RE-006 Python reference. IM-004 verified the 254 level-000 textures and initial normal palette against the RE-005/007 Python tool and checked active LIB references across all twelve levels. IM-005 reproduces the level-000 loader pose and all 256 normal-view column headings from original tables. IM-006 validated generic ordered grid queries in the local Vortex checkout. IM-007 renders the 256 primary walls of level 000, with identical serial and pooled output. IM-011 corrected the inset count and the fixed-point crossing depths. IM-008 renders the indexed A1/A2 planes at the initial pose using the Vortex CPU pool at revision 5ec4fe7d06e78a05b05fd9a14f340ce9d1ec51da. IM-009 loads the embedded level panorama and samples it through visible ceiling zeros. The resting-height projection includes three rows from the memory preceding the panorama. IM-011 matched the unshaded DOS frames at all three validation poses. See the [implementation roadmap](integration/implementation.md).

RE-008 established the normal-view world pipeline and its camera, panoramic sky and secondary upper faces. See the [normal-view renderer](systems/normal-renderer.md).

IM-014C confirmed the [shared floor and ceiling shade selector](systems/normal-renderer.md#horizontal-plane-row-coordinates-at-the-initial-pose) and the direct panorama write for transparent ceiling texels.

IM-014D.1 added the standalone native resource reader in `src/resources/shade_tables.cpp`.
It loads all 32 translations and the first 32 selector rows from N_SETUP.DRV
through RscArchive. Wall scales saturate at 127; plane callers supply
horizon-relative rows 0..81. A0 values above 31 return an empty optional.
Release tests `shade_tables_limits` and `shade_tables_reference` cover
malformed data, API bounds, and the complete translation and static selection
results against fingerprints from IM-011 initial.gs. IM-014D.2 integrated static CPU shading and matched all three shaded IM-011 poses. See the [CPU validation](integration/implementation.md#im-014d2-cpu-shading).

IM-014E integrated static GPU shading with persistent Vortex materials. [Metal validation](integration/implementation.md#im-014e-metal-shading) matched CPU output in both modes for all 15 pose/scale pairs.

IM-014 is closed for static lighting on CPU and GPU (A0 0–31). Debug and Release passed the [closure tests](integration/implementation.md#im-014f-static-shading-closure). Dynamic selection for A0 above 31 remains pending.

IM-016E.2 integrates load-time instance occupancy with IM-013 per-axis movement. Release regression coverage includes contacts and lateral sliding.

IM-016E.1 confirmed the [instance registration rule and player exclusion square](original/woe-rsc.md#im-016e1--player-collision-with-level-instances). Both level 000 DOS snapshots match all 278 occupied cells. Contact trajectories remain unverified.

IM-013E.1 confirms the [per-axis interior collision predicates](original/woe-rsc.md#basic-movement-collision-re-006) for classes 1, 3/9 and 4/A by static analysis. The separate runtime occupancy veto also applies. DOS trajectory comparison remains pending.

IM-013D integrates the unconditional RE-006 A9 movement rules and map bounds in PlayerMotion. IM-013E.2 implements the five conditional classes for normal static terrain probes. Native regression tests cover wall sliding and axis order. DOS trajectory comparison remains pending.

RE-006 identified the twelve level streams, their host loader and the layout of their 128 × 128 stored map with ten interleaved byte attributes. Plane 9 selects movement collision through its high nibble. Plane 4 selects the basic normal-view traversal response, including a within-cell hit variant. The base normal view projects floor and ceiling symmetrically and scales wall spans by horizontal hit distance.

RE-007 traced the initial normal-view DAC palette to H4.PCX and the executable ramp for entries 1–15, and identified index translation on walls, floors and ceilings. See [LIB-005](original/woe-lib.md#lib-005--normal-view-vga-palette-and-index-translation-re-007).

IM-014B.1 verified both embedded index-table banks against three IM-011 memory dumps and identified their startup copy in N_SETUP.DRV. LIB-005 records the comparison. IM-027A verified infrared use of the second bank.

IM-014B.2 identified the [primary and secondary wall shade lookup](systems/normal-renderer.md#secondary-upper-face-sampling-im-010). The runtime trigger for changes to selector rows 32–43 remains open.

## Research summary

| Area | Status | Reference |
|---|---|---|
| Original file inventory | Confirmed | original/file-inventory.md |
| DOS executable header | Confirmed | EXE-001 |
| Driver selection and invocation | Confirmed paths | [Host loader](original/driver-loader.md) |
| N_SETUP dispatch and configuration | Confirmed | [Driver payloads](original/driver-payloads.md) |
| Setup call and return | Observed in DOSBox-X | [Debugger record](original/driver-debugger.md) |
| RSC container directory | Confirmed | RSC-001 |
| RSC resource boundaries | Confirmed | RSC-002 |
| RSC metadata field | Hypothesis | RSC-003 |
| Resource extraction | Completed locally | RSC-004 |
| PCX image identification | Confirmed | RSC-005 |
| Level resource identification | Confirmed | RSC-006 |
| SMP and FST audio | Confirmed unsigned 8-bit mono effects and footsteps. All bytes including SCRS prefixes play at the DSP rate. | [RSC-007](original/woe-rsc.md#rsc-007--smp-resources) |
| SPC and presentation audio | Confirmed exclusive PCM and separate SND cue records. SND.BIN controls music. | [RSC-008](original/woe-rsc.md#rsc-008--spc-and-other-proprietary-resources) |
| Music | SND.BIN contains the FM driver, instrument bank and sequences. Register traces cover at least two complete cycles per selector. | [IM-029A](systems/music.md) |
| LIB surface blocks | 64 × 64 indexed textures and level-slot mapping confirmed | [LIB-004](original/woe-lib.md#lib-004--indexed-surface-textures-re-005-library-investigation) |
| LIB initial padding | Confirmed | LIB-002 |
| World geometry | Dimensions, row stride and byte-plane layout confirmed | [RSC-006](original/woe-rsc.md#rsc-006--level-resources-and-spatial-data) |
| World rendering | Base pipeline and upper-face extension confirmed | [RE-008](systems/normal-renderer.md) |
| Game scripting | Level 000 use entry, wall predicates and panel actions confirmed | [DOS evidence](systems/scenario-interaction.md) and [IM-018D closure](integration/implementation.md#im-018d--level-000-closure) |
| Helmet and HUD | Level 000 presentation and interaction validated | [DOS references](systems/hud.md) and [IM-019F closure](integration/implementation.md#im-019f--hud-closure) |
| Other gameplay systems | Open | [HUD dependencies by milestone](integration/implementation.md#im-019f--hud-closure) |
| Vortex integration | ARCH-021 CPU, Metal and SDL paths tested with [IM-028D audio](integration/implementation.md#im-028d--reproducción-en-tiempo-real). | [Production paths and checks](integration/implementation.md#current-ownership) · [CPU and GPU rendering](integration/vortex-rendering.md#production-paths-in-arch-021) · [RE-009 design](integration/vortex-rendering.md#re-009-design-record) |

## Completed work

- Identified the local DOS reference files.
- Recorded reference SHA-256 hashes.
- Inspected the DOS executable header.
- Identified the RSC directory structure.
- Validated all 309 resource ranges.
- Extracted all resources locally with a SHA-256 manifest.
- Identified preliminary resource groups.
- RE-001 through RE-003 established the archive helpers, startup loader and DOS request order. The consolidated historical record is available with `git show 186fcf5:docs/original/woe-rsc.md`.
- RE-004 identified three manifest drivers, both N_SETUP dispatch entries, host callbacks and the configuration mapping for music_device. A DOSBox-X capture verified the complete setup buffer and measured the effective dispatch value.

- RE-005 identified the infrared control and automatic conditions selecting the NORM overlays. See [DRV-003](original/driver-loader.md#drv-003--infrared-selection-re-005) for the five host writers and IM-027A runtime checks.

IM-010 implements A6/A8 upper faces and ordered multi-depth CPU composition.
Two fixed poses have centre-ray source-index and primary occlusion checks.
See [integration and compatibility results](integration/vortex-rendering.md#im-010-cpu-column-composition).

## RE-009 research objectives at the time

1. Compare a plane-4 class-2 edge with the same location and viewing direction in the original game.
2. Match a visible upper or floor structure to its contributing cells and records before evaluating further geometry requirements.

Driver internals, controls and configuration research are deferred.

## Historical RE-009 limitations

- **SKY-001 resolved in IM-011.** The upper helmet frame covers all three matching framebuffer rows during presentation. The [renderer notes](systems/normal-renderer.md) preserve the verified HUD placement.

- Exact DOS game revision has not been established.
- Startup and the setup wrapper have been disassembled. The semantics of the NORM inner routines remain open.
- Resource payload formats remain largely unknown.
- Level-local LIB slots supply indexed floor, ceiling and wall textures. The colour sheet uses the verified initial palette; per-frame lighting remains open.
- RE-009 identifies gaps in ordered cell traversal, indexed plane sampling and clipped multi-face rendering. Exact DOS agreement and Extremis performance require runtime validation.

## Research rules

Read existing findings before beginning new investigations.

Do not repeat validated work without a concrete reason.

Update this document when a research milestone changes.

IM-015A identified the indexed world-sprite bank in the numbered level
resources through the loader and two normal-view drawing paths. Matching
level-000 decorations to individual indices remains open. See
[WOE.RSC](original/woe-rsc.md#im-015a--world-sprites-in-numbered-level-resources).

IM-015B verified the [level-000 sprite encoding](original/woe-rsc.md#im-015b--level-000-sprite-encoding)
against all 395 record boundaries and three private indexed PNGs.
IM-015C implemented the C++ level-000 sprite decoder with checked record and column bounds.
Release test `sprites_000` decoded 395 sprites, matched three IM-015B hashes and rejected a truncated column.

IM-015D established camera-space depth, lateral projection, scale, horizon
anchor and conditional eight-direction selection by static analysis. A
DOS frame comparison remains open. See [normal renderer](systems/normal-renderer.md#im-015d--world-sprite-projection).

IM-015E confirmed the [sprite depth test, draw order and shade selector](systems/normal-renderer.md#im-015e--sprite-occlusion-and-shading)
in the IM-015A/D drawing paths by static analysis. Primary walls win
depth ties. Secondary encounter depths do not enter the sprite column test.

IM-015F.2 implemented [CPU sprite preparation](integration/implementation.md#im-015f2--cpu-sprite-preparation).
The Release synthetic test passed. Rasterization and live sprite inputs remain pending.

IM-015F.3 integrated [CPU sprite rasterization](integration/implementation.md#im-015f3--cpu-sprite-rasterization).
The indexed sampler shares the wall dispatch's vertical half-height k+1.
Synthetic sprite inputs exercise post-wall compositing. Live inputs remain pending.

IM-015G integrated [GPU sprite rasterization](integration/implementation.md#im-015g--gpu-sprite-rasterization).
Four synthetic frames matched the CPU pixel for pixel on Metal. Live sprite inputs remain pending.

IM-015H closed validation of the decoder and caller-supplied sprite renderer.
All [twelve banks](original/woe-rsc.md#im-015h--sprite-banks-across-all-twelve-levels)
decoded. One [DOS frame](systems/normal-renderer.md#im-015h--dos-sprite-frame)
matched across four ordinary sprite draws. Live instance production and
the DOS cases listed with that frame remain open.

IM-016A traced the four IM-015H decoration instances to the first
decoded stream of level 000 and verified their loader destination
against DOS memory. The full record layout and frame-list construction
remain open. See [instance locations](original/woe-rsc.md#im-016a--level-000-decoration-instances).

IM-016B confirmed the [278-entry instance list and renderer fields](original/woe-rsc.md#im-016b--level-000-instance-records).
The live fields reproduce all four DOS image indices. A semantic static-object
classifier and the unused or unidentified fields remain unresolved.

IM-016B.1 confirmed the [cell-centred object sprite list](original/woe-rsc.md#im-016b1--cell-centred-object-sprites):
721 type-1 placements are selected by list membership. The 278 IM-016B
entries take the type-4 path. Decorative-only purpose remains unresolved.

IM-016C implemented the [C++ level instance reader](integration/implementation.md#im-016c--level-instance-reader).
Release test `instances_000` passed for both complete level-000 lists and
the four documented DOS references.

[IM-016F.2 closed](integration/implementation.md#im-016f2--stored-instance-phase-closure) for stored level-000 types 1 and 4. DOS and native movement agree on one accepted step and the following inclusive contact veto. Later simulation displacement remains unresolved. [IM-017](integration/implementation.md#im-017--type-2-textured-panels) owns type-2 panels.

IM-016F.1 traced the [type-2 textured panels](systems/normal-renderer.md#im-016f1--type-2-textured-panels) to the nine-byte level list and reproduced the 204-pixel initial-frame difference. Door interaction for those placements remains unverified.

IM-016D integrated both stored instance families with the persistent CPU
and GPU world renderer. Two family-isolated DOS frames matched exactly,
and all 30 CPU/Metal level comparisons passed. [Validation and remaining
scope](integration/implementation.md#im-016d--stored-level-instances-in-the-world-view).

IM-016G.2B integrated [physical sprite sampling](integration/implementation.md#im-016g2b-physical-sprite-sampling) at 2×–5×. The shared CPU/Metal preparation retains the original 1× sampler. [IM-016G.3 visual validation is closed](integration/implementation.md#im-016g3-visual-validation-closure). The [IM-034 comparison](integration/base-final.md) includes combined frame and component measurements.

ARCH-017 migrated tabulated grid rendering, indexed sprite preparation and prepared GPU passes to Vortex. See the [production ownership and regression references](integration/vortex-rendering.md#prepared-world-rendering-arch-017).
