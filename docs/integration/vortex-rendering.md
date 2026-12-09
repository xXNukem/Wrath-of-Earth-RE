# RE-009 — Level 000 normal-view integration

The production resource readers for level descriptors and driver tables are in
`src/resources/level_data.cpp`, `plane_tables.cpp` and `projection_tables.cpp`.
`src/world/level.cpp` builds the spatial index and `src/player` applies movement rules.
The camera supplies original tables to Vortex tabulated projection. LevelRenderer
retains projection scratch across frames. Planes, primary and secondary walls
select indexed materials in `src/render`. Both backends use resolve_primary
and resolve_secondary. Sprite preparation selects image, placement and lighting
before Vortex projects, clips and prepares the indexed spans. GpuScene orders
the resulting spans for PreparedSpanScene, which owns atlas residency and submission.


## Prepared world rendering (ARCH-017)

`LevelRenderer` borrows immutable `LevelAssets`. Each renderer owns the worker pool, frame visibility, plane scratch, sprite preparation and optional GPU scene. Trace the primary and secondary walls first. Resolve cell materials for the planes, compose secondary faces, then primary walls, then the mixed panel and sprite list. Secondary faces do not contribute to sprite depth. Equal primary depth hides a sprite. At equal sprite depth a later submitted opaque sample wins.

| Responsibility | Production entry points |
|---|---|
| Decode the level stream, instances, LIB and driver tables | `resources/level_stream.cpp`, `resources/instances.{h,cpp}`, `resources/texture_library.cpp`, `resources/plane_tables.cpp`, `resources/projection_tables.cpp` and `resources/level_data.cpp` |
| Interpret the world and move the player | `world/level.cpp` resolves cell attributes, material words, initial pose and occupancy. `player/player_motion.cpp` and `player/collision.cpp` apply the movement and contact rules. |
| Select sprite appearances | `render/sprites/level_sprites.cpp` filters placements in original tie order. `sprite_preparation.cpp` resolves directional groups and shade/effect policy. Each image supplies a 64 × 64 row-major index plane. |
| Project and trace walls | Vortex `tableColumns`, `projectGridColumns` and `visitProjectedCells` execute the fixed arithmetic and grid traversal. WoE's wall visitor interprets the cell shape and records hits and visibility. Wall span descriptors retain the original scale, side, clipping threshold and material phase. |
| Prepare and draw planes | `render/planes/horizontal_planes.cpp` supplies the per-cell material, source-zero ceiling key, panorama, distances and primary visibility to `renderGridPlanes`. The engine computes physical rows and coverage, preserves native pairs and adjusts UV for clipping. |
| Prepare and draw sprites | Vortex `prepareIndexedBillboards` and `prepareIndexedSpriteSpans` produce the same ordered palette-index spans for CPU and GPU. `composeIndexedSpriteColumns` writes CPU pixels. The palette and translations remain owned by WoE. |
| Execute the GPU scene | `integration/gpu_scene.cpp` selects semantic handles and layers. `Vortex::GPU` packs and uploads the catalog in `PreparedSpanScene::replaceMaterials` and prepares, records and submits through `submit`. The application supplies the target. |

`render/visited_cells.h` describes per-frame ray visibility. `resources/texture_library.h` describes the sparse material slots. Both renderers call `require_texture` for selected LIB slots. An unvisited cell has an explicit fill material. Palette, image or shade-table edits require replacing the GPU catalog before drawing.

WoE pins Vortex revision `da31a9459618b1aa13149102e6edba7ba417cd04` through the `GIT_TAG` in `cmake/Vortex.cmake`. IM-017 requires the local extension on this base. Configure WoE with
`-DFETCHCONTENT_SOURCE_DIR_VORTEX=../VortexEngine` (or its absolute path).
`src/render/panels/level_panels.cpp` selects fixed segment endpoints and
orders level objects. Vortex projects both segment faces, prepares indexed
columns and appends billboards into the same ordered palette spans. Metal
submits these spans using the resident palette in PreparedSpanScene.

**Verification.** `primary_reference` checks original per-column records and shaded and unshaded pre-sprite fingerprints. `sprite_raster` checks the family-isolated DOS sprite frames. `gpu_level_reference` compares the four RGBA channels for the three poses at 1× through 5× in both shading modes. The 30 CPU captures also matched the pre-migration BMPs by SHA-256. In pose order initial, (79.5, 3.5), (25.5, 19.5), the shaded 1× file hashes are `ff34f6ccb9eb9565df673210fcd881f91c61033d00f7760d5d23e315810be124`, `0b6d54da026bdc9ec3cbd8e506d219cd750873ceb2932d069cef60729500ee02` and `66364e1ac28b610c6c3bc2e49a9ec6b567990f314ad7610705e4ecf2542e38fb`. The complete initial frame check in `panels_reference` includes the 204 RGB pixels contributed by panels.

## IM-023A — Armas y proyectiles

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
