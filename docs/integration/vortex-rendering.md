# RE-009 — Level 000 normal-view integration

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
