# RE-009 — Level 000 normal-view integration

For the current VORTEX-ARCH-021 build use the [local VortexEngine checkout](implementation.md#building-the-reconstruction). The [RE-009 design record](#re-009-design-record) and milestone comparisons below describe their original revisions.

## Prepared world rendering (ARCH-017)

### Production paths in ARCH-021

[`PlayLevel`](../../src/app/play_level.h) owns the active `LevelAssets`. [`LevelRenderer`](../../src/render/level_renderer.cpp) borrows them and retains its workers, [visibility buffers](../../src/render/visited_cells.h), sprite scratch, `IndexedGridFrame` and optional GPU scene. Both `render` and `render_gpu` reach `State::prepare_scene`. WoE supplies camera tables, cell policies and object selection. Vortex prepares the columns through `IndexedGridFrame::prepare` for either backend.

The [resource readers](../../src/resources) decode level descriptors and streams (`level_data.cpp`, `level_stream.cpp`), placements (`instances.cpp`), LIB slots (`texture_library.cpp`) and driver tables (`plane_tables.cpp`, `projection_tables.cpp`). [`CameraProjection::rays`](../../src/geometry/camera.cpp) supplies the original directions to Vortex.

| Stage | Production calls and ownership | Focused WoE CTest cases |
|---|---|---|
| Walls and visibility | [`wall_profile` and `wall_policy`](../../src/render/walls/primary_walls.cpp) interpret shape, face and transition attributes. [`GridResources`](../../src/render/grid_resources.cpp) maps LIB slots and secondary materials. `TabulatedWalls::trace` publishes visibility, primary hits and secondary bands. `projectGridBand` clips the bands. The local `wall_pass.h` and `secondary_faces.*` were removed. | `primary_contacts`, `primary_reference`, `secondary_faces` |
| Optional indexed RGB | [VDL](../lighting/architecture.md) binds `lighting::Field` through `IndexedLighting::withRadiance` in the shared drawing pass. Vortex carries gains and emission masks in plane and column intervals through palette resolution. The port supplies environment cells and combat events. `Field::sample` returns the response for the weapon independently of the helmet. | `dynamic_lighting`, `dynamic_lighting_gpu`, `lighting_sequence_gpu`, `video_runtime` |
| Sonar | `LevelRenderer::sonar_visibility` traces the native 256 columns regardless of display scale. `GridTrace::publish` includes the traversed cells and direct wall hits. WoE owns the explored map. | `sonar_dos` |
| Lighting | [`Level::prepare_lighting`](../../src/world/level.cpp) calls `IndexedLightField::refresh` with A0 and the projectile revision. WoE supplies the emitter rules. [`ShadeTables::lighting`](../../src/resources/shade_tables.h) exposes the driver selectors and translations through `IndexedLighting` for walls, planes, panels and sprites. | `combat_lighting_cpu_dos`, `combat_lighting_metal` |
| Planes and panorama | [`grid_view`](../../src/render/planes/horizontal_planes.cpp) binds A1/A2, the palette, panorama and distances. `IndexedGridFrame::planes` calls `renderGridPlanes` for CPU pixels or GPU intervals. A zero ceiling texel reveals the sky before translation. Unvisited cells use fill index 255. Both backends clear to index 0, including masked holes outside the drawn surfaces. | `panorama_reference`, `gpu_level_reference` |
| Panels and sprites | [`LevelSprites::visible`](../../src/render/sprites/level_sprites.cpp) supplies the original tie order. [`actor_batch`](../../src/render/sprites/sprite_preparation.cpp) exposes visible records. [`LevelPanels::prepare`](../../src/render/panels/level_panels.cpp) selects `openingPanel` or `panelFrame`, materials and priorities. `IndexedActorLayer::prepare` uses the common camera, depths and lighting to prepare actors with or without a panel batch. [Isolated sprites](../../src/render/sprites/sprite_raster.cpp) use `prepareIndexedSprites`. | `panels_reference`, `sprite_raster`, `sprite_raster_metal` |

After the plane pass, Vortex composes secondary bands, primary walls, then the mixed object list. The sprite depth test uses primary hits only. Equal primary depth hides a sprite. At equal sprite depth a later opaque sample wins. `IndexedGridFrame::render` writes CPU pixels. `gpu::IndexedGridScene::render` takes the borrowed color target and calls `PreparedSpanScene::submitIndexed` through `submit`. A DAC change updates the palette used for resolution without replacing resident images.

**Level changes.** `PlayLevel::change_level` calls [`LevelAssets::prepare_level`](../../src/render/level_assets.cpp), which uses `prepareTextureSlots` to reuse textures by LIB offset. `LevelRenderer::prepare_level` builds the new sprite bank and, when GPU rendering is active, calls [`replace_materials`](../../src/integration/gpu_scene.cpp) before `LevelAssets::install`. `IndexedGridScene::replace` accepts sparse slots and prepares the translations, panorama and fill. Selected LIB slots must resolve through `require_texture`. Exercise both paths with `level_transition_lifetime` and `level_transition_lifetime_metal`.

**HUD and campaign.** [`HudInstruments`](../../src/render/hud_instruments.cpp) uses `IndexedLayers::setPieces` and `repaint`, wrapped compass blits and fixed-point radar projection. [`HudCanvas`](../../src/render/hud_canvas.h) supplies the WoE glyph mapping to `GlyphRun` and `TextCanvas`. [Campaign sequences](../../src/app/campaign_presentation.cpp) and [`Helmet`](../../src/render/helmet.cpp) use the engine's channel transforms. [`PlayLevel`](../../src/app/play_level.h) retains an `OverlayFrame` between presentations. `Helmet::compose` calls `OverlayComposer::compose` on CPU or `OverlayPass::drawLayers` on GPU. See `hud_instrument_updates`, `helmet_cpu_reference`, `helmet_gpu_reference`, `campaign_endings` and `campaign_endings_metal`.

**Presentation.** [`run`](../../src/app/main.cpp) owns the window and selects logical size and sync policy with `logicalCanvas` and `changeSync`. PresentationSDL's `FrameTarget::beginGpu` synchronizes GPU rendering. `FrameTarget::present` accepts CPU pixels or the completed GPU target and handles optional BMP capture and display. The scene and frame textures are released before the SDL renderer. [`gpu_level_reference`](../../tests/gpu_level_reference.py) compares the captured RGBA bytes at three poses, scales 1–5 and both shading settings.

### ARCH-017 and IM-017 evidence (historical)

At ARCH-017, WoE's `resolve_primary` and `resolve_secondary` supplied both backends. `GpuScene` ordered spans for `PreparedSpanScene`. IM-017 used a local extension over Vortex `da31a9459618b1aa13149102e6edba7ba417cd04`. At that milestone `src/render/panels/level_panels.cpp` selected fixed endpoints and ordered level objects. Vortex projected both segment faces and appended billboards to the ordered palette spans.

**Verification.** `primary_reference` checks original per-column records and shaded and unshaded pre-sprite fingerprints. `sprite_raster` checks the family-isolated DOS sprite frames. `gpu_level_reference` compares the four RGBA channels for the three poses at 1× through 5× in both shading modes. The 30 CPU captures also matched the pre-migration BMPs by SHA-256. In pose order initial, (79.5, 3.5), (25.5, 19.5), the shaded 1× file hashes are `ff34f6ccb9eb9565df673210fcd881f91c61033d00f7760d5d23e315810be124`, `0b6d54da026bdc9ec3cbd8e506d219cd750873ceb2932d069cef60729500ee02` and `66364e1ac28b610c6c3bc2e49a9ec6b567990f314ad7610705e4ecf2542e38fb`. The complete initial frame check in `panels_reference` includes the 204 RGB pixels contributed by panels.

## IM-023A — Armas y proyectiles

Esta sección conserva las observaciones de IM-023A y D. La [integración actual](implementation.md#current-ownership) documenta la ruta de ARCH-021.

VORTEX-ARCH-001. WoE selecciona el checkout de Vortex `f3c3431`, limpio y coincidente con la revisión fijada. En Extremis RE (`f1dd755`), `world/door_clock.cpp` convierte tiempo con `elapsedTicks`. El HUD usa `composeIndexed` y la presentación usa `composeOverlay` y `OverlayPass`. WoE puede reutilizar esos mecanismos, los sprites indexados con profundidad y el trazado entero de la mira para ambas rutas gráficas. [Contrato de integración](implementation.md) · [Reglas originales y mediciones](../systems/weapons.md)

WoE selecciona los recursos, procesa la entrada y conserva la cadencia, las reservas, los blancos y los contactos A9. La consulta continua `nearestSegmentDistance` empleada por Extremis no reproduce los dos contactos ordenados de un subpaso DOS. La parte reutilizable que falta en Core es avanzar una línea entera en su dirección original, conservar el error entre llamadas y entregar cada movimiento axial por separado. El actual `visitIntegerLine` ordena los extremos y entrega píxeles completos. La colisión de WoE puede compartir la lectura de A9 y de ocupantes con el movimiento, parametrizando las dimensiones y evaluando las condiciones propias de cada actor.

IM-023D utiliza el checkout local de Vortex sobre `f3c3431`. Core proporciona `IncrementalLine` para avanzar por ejes con error persistente. El trazado de píxeles, el movimiento del jugador y los proyectiles comparten esa primitiva. WoE resuelve cada consulta `vortex::effects::CollisionQuery` con las dimensiones del proyectil, A9 y los ocupantes del nivel. CPU y Metal reciben los mismos sprites y tablas de luz. Para configurar una compilación nueva, añadir `-DFETCHCONTENT_SOURCE_DIR_VORTEX="$PWD/../VortexEngine"`. [Validación DOS y controles](../systems/weapons.md#im-023d--disparo-y-proyectiles-en-partida)

## RE-009 design record

**Design decision.** Use the existing Vortex::CPU renderer and add optional low-level operations in its current raycast, plane and wall modules. The first target is a fixed-pose world view of level 000 at full detail. Gameplay, HUD and the infrared driver are separate milestones.

**Evidence.** Original requirements and reproduction procedures are in [RE-008](../systems/normal-renderer.md), [RSC-006](../original/woe-rsc.md#rsc-006--level-resources-and-spatial-data) and [LIB-004/005](../original/woe-lib.md). Engine findings below refer to Vortex commit `9492fc83032d3ea43a4abebd19d123c9b9e9dcc` under VORTEX-ARCH-001. To reproduce the source audit, inspect the named symbols at that revision with `git show <revision>:<path>`. Renderer source paths below are relative to `src/vortex/render/first_person/`, with public headers in the corresponding include tree.

| Confirmed requirement | Existing implementation and limit | Smallest integration step |
|---|---|---|
| 256 × 164, 16.16 origin, 4096 headings, sampled rays spanning 71.806640625° | View, ColumnProjection and caller-owned pixels accept the dimensions. In scene_renderer.h, columnRay uses the pixel centre and a linear camera plane. Setting a nominal 72° cannot establish equality with the DOS offset table. | WoE supplies the original column directions and forward-depth convention to the optional trace. Check all 256 rays, horizon and projected endpoints. Paired columns can reuse one trace in reduced detail. |
| X/Y/corner DDA, direct and inset hits | In raycast/raycast.cpp StaticRayGrid advances both axes on equality, indexes prepared segments and returns one RayHit. intersectPreparedRay can test a segment inside a cell. The acceleration grid exposes neither level-cell visits nor the previous cell at a corner. | Expose ordered crossings over a caller-defined grid, sharing stepping logic where the numeric rules agree. WoE resolves A4/A6 and side-specific intervals, records visits and accepts or rejects each hit. Check quarter-cell endpoints and ties against original fixed-point results before relying on floating-point intersections. |
| Several faces per column, two depths for upper clipping | walkColumns and visitWallColumns project one hit. rasterizeWallColumn returns one covered range. renderScene can expand a column depth for sprites but discards the encounter history. | Keep one primary and an ordered variable-length secondary list per ray in WoE. Supply clipped vertical spans to an optional wall raster operation with independent destination bounds and texture origin. WoE derives clip limits from the saved boundary and primary depths and draws secondary faces before the primary. |
| Textured planes, panoramic sky visible through individual ceiling texels | planes/plane_renderer.cpp samples horizontal rows. PlaneBank holds one global texture per surface. renderScene draws walls then planes around one covered interval. A flat ceiling background cannot supply the wrapped panorama through a partially transparent tile. | Reuse row traversal with an optional cell-aware sampler and the original projection increments where required. WoE selects A1/A2, gates by visited cells, and resolves a zero ceiling sample from the 512 × 82 panorama using row and heading. Trace first, then draw paired planes, then composite columns. |
| Indexed 64 × 64 surfaces and translated colour | Core Texture holds row-major RGB. WallMaterial resolves one texture column and walls/wall_raster.cpp applies RGB shading. Pre-expanding each LIB slot loses the index needed for translation and zero tests. | Preserve source bytes in WoE. Use the same optional sampling operation for clipped wall texels and plane samples where practical. WoE selects layout, side, translation table and current DAC, resolves transparency before translation and supplies final pixels without additional shading. Reuse the existing 32-bit destination. |
| Parallel rendering | RenderWorkers already divides wall columns and plane rows into ranges inside the engine. Its public render entry runs the existing scene sequence. | Use the same pool internally for optional passes. Store records per column, visited bits per task, then merge bits and reduce minimum wall scale at a barrier. Draw disjoint row pairs, synchronize, then composite disjoint columns. Freeze map, lookups and palette for the frame. |

## Ownership and implementation order

1. **WrathOfEarthRE** loads the local RSC level stream and the 254 populated level-000 LIB slots, verifies the 128 × 128 interleaved map and prepares per-side appearance, sky and initial palette. Check the slot inventory and palette against LIB-004/005. Capture matched DOS poses for a direct wall, an inset edge, a mixed ceiling tile and an upper-face overlap. Keep captures private.
2. **Vortex raycast + WoE adapter** implement the optional crossing query and trace primary walls from the original ray table. Compare per-column cell, side, depth and U at corners and inset boundaries before accepting a base-wall image. Keep positional rounding in WoE where it is dictated by the DOS driver.
3. **Vortex plane/wall sampling + WoE materials** render base walls, paired planes and the panorama with original indices and translation tables. Compare indices before DAC conversion to distinguish sampling errors from palette differences. The verified initial palette supports a base-colour diagnostic. Matching a lit frame also requires its translation state and active DAC.
4. **Vortex clipped spans + WoE composition** add the secondary records selected by A2/A6/A8 and check both depths, unclipped texture phase and coverage at a visible overlap. Compare the full viewport against the matched DOS frame before claiming fidelity. A pictured pillar or floor structure still needs a cell/record match. Lower-face primitives, arbitrary heights and stacked walkable spaces remain unverified.
5. **Compatibility gate at each engine increment.** Keep current public entry points and dispatch the optional path outside existing hot loops. Extremis RE remains the unchanged compatibility consumer. Run Vortex cpu_scene plus fixed-camera Extremis framebuffer comparisons, single-worker and multiworker. Compare release render/plane benchmark distributions and Extremis frame times against the same revision, hardware, scenes and worker counts, investigating any repeatable regression before adoption. Enable parallel WoE passes only after output matches the serial reference byte for byte.

These are proposed changes within existing module ownership. Exact arithmetic, per-frame lighting and DOS pixel agreement remain validation work. RE-009 performed a source comparison and did not measure execution or performance.

## IM-010 CPU column composition

Audit of Vortex `5ec4fe7d06e78a05b05fd9a14f340ce9d1ec51da` under
VORTEX-ARCH-001. RenderWorkers::visitGridRays already exposes each ordered
crossing. A WoE visitor can retain earlier encounters when it reaches the
primary hit. No traversal change is required.

The public rasterizeWallColumn in walls/wall_raster.cpp computes its write
interval from unclippedTop and unclippedBottom even when top and bottom
differ. Shortening that interval by changing the unclipped bounds also
changes the texture phase. Its sampling uses linear RGB texture coordinates
and distanceShade. Its optional depth output overwrites the entire column.
Thus it cannot express the independent saved-boundary clip at N_NORM
092F–0A0D with the DOS-generated row sampler and the existing plane pixels
as destination. That revision predates the standalone column composition pass.

**Implemented extension.** RenderWorkers::composeVerticalSpans accepts flat
arrays of ColumnSpans, VerticalSpan and packed RGBA samples. A span gives
half-open write bounds, source origin, integer phase, signed step, positive
divisor and atlas offset. The pool validates the batch before writing and
composes each column in supplied order. This data-only interface supports
a future GPU implementation. CPU scene and GPU rendering entry points used
by Extremis retain their previous paths. WoE owns the DOS record order,
depth conversion, source phase, clip threshold and A8 material.

**Extremis compatibility.** Release build of Extremis
`297c9488dd43c7d36b74b2a05ac0d976cb4a8556`, using separate installed
Vortex packages for the base and candidate. Level 23 arrival, audit mode,
fisheye on, 384 × 150 world in a 1920 × 1200 window, 12 warmup and 90 timed
frames per run. Three interleaved before/after runs per backend gave
byte-identical framebuffer readbacks within each backend. Median of run
medians for total frame time in ms: CPU 8.3013 → 8.2542, Metal 7.9328 →
7.9179. Median of run p95: CPU 9.0872 → 8.9900, Metal 9.0591 → 9.0505.
These results cover the measured scene and machine. The CPU and Metal
RGB SHA-256 digests are respectively
`ba271c3561c1d942a06cc73b4f9c7f9831be291de86286a36f77f3623874fc8f`
and `395f2ef6749712e7720706f30f7254db960da258f27b8ee367b71faac2ef51e2`.

**Level-000 validation poses.** Use cell-centre coordinates, heading 1024
(+Y), and full detail. From (79.5, 3.5) the centre ray reaches the candidate
face (79,5), A8=1, before the solid cell (79,17). From (25.5,19.5) it
reaches (25,21), A8=6, before (25,38). Reproduce with the RE-006 map:
walk increasing Y at the listed X, check A6 bit 0 and previous A2=0 at the
face, then continue to the first nonzero A4. The secondary_faces test also checks both centre-ray records, all visible
rows of the near face, primary overlap and serial/four-worker frame equality.
Matched DOS captures and fixed-point corner tie comparisons remain open.

Apply the ownership review in VORTEX-ARCH-001 before implementation and verify every equivalent production path afterwards. Record the selected Vortex source or package, Git revision, local changes and any divergence from the pinned contract.
