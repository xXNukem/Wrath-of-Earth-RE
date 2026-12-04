# RE-008 — Normal-view world renderer

**Confirmed by static analysis.** The normal driver casts horizontal view
rays across the level grid, collects a primary hit and optional secondary
faces, then draws paired floor/ceiling rows and vertical columns. Address
references are raw offsets in N_NORM.DRV unless qualified. Use the
reference hash and level layout in [RSC-006](../original/woe-rsc.md#rsc-006--level-resources-and-spatial-data).
The host calls the loaded driver at 1042:1555. The world pass described
here runs inside the first near call, 02B0, from the driver entry.

## Camera and sampling

| Quantity | Code and interpretation |
|---|---|
| Position | GS:98B2 and GS:98B6 are 16.16 X and Y in cell units. The integer bytes at 98B4/98B8 form the packed cell index. The fractional words seed the distances to the next grid lines at 5477–5520. |
| Heading | GS:98AE wraps at 4096 units per turn. 0A4B uses a quarter-turn table at GS:BB82 to form signed 16.16 components at 98CA and 98CE and select a plane-drawing quadrant. In the first quadrant zero faces +X and increasing heading turns toward +Y. |
| Horizontal FOV | 0846–086B adds the signed per-column offset at GS:DCCA to the heading. Full-detail columns 0, 128 and 255 use +409, 0 and −408 units. The extreme sampled rays span **71.806640625°** (about 72° horizontal). The table fixes the projection, including its nonuniform angular spacing. |
| World viewport | **256 columns × 164 rows**. DI runs from 5A08h to 5A48h exclusive; four VGA planes supply four horizontal pixels per address. The horizon is between the upper and lower halves of 82 rows each. The 100h memory pitch is a planar address stride. This measures the world viewport inside the video frame. |
| Reduced detail | 02B0–0319 patches the column step to 1 or 2 based on GS:14638. With step 2, 0873 copies the primary hit to its neighbour; the VGA output uses paired plane masks. This gives 128 distinct rays across the same viewport. |

## Frame and traversal order

1. **Collect intersections.** At 0360 onward the driver resets the primary,
   secondary and side-record cursors and the minimum projected wall scale.
   The angle at 0862 selects one of four signed quadrants. For the first
   quadrant, 5430 onward derives fixed-point increments for the two sets of
   grid lines and writes them into the traversal instructions. EBX and ECX
   track the depth of the next crossings, using the camera basis (54B1–550F).
   At 5520–557E their comparison advances Y, X or both at a corner. This is
   grid DDA with a separate corner path. It marks visited cells in A7.
2. **Resolve the cell response.** Bit 0 of A6 selects crossing preprocessing,
   then A4 selects continuation (0), two direct-hit variants (1 and 3), or
   a subcell intersection (2). For one side, 563C–56DF tests quarter and
   three-quarter increments and an in-cell interval starting at 4000h.
   A ray can continue past a cell or hit an inset face at adjusted depth.
   The primary 16-byte record holds the cell, depth, inverse-distance
   scale, appearance pointer and colour-table base. Full record layout:
   [visible geometry and projection](../original/woe-rsc.md#basic-visible-geometry-in-the-normal-view).
3. **Draw floor and ceiling together.** After tracing the column set,
   0907–0919 calls the plane pass with the minimum wall scale when it is
   below 82. The pass samples horizontal rows outside the central band
   covered by every primary wall. A1 and A2 select the two surfaces;
   A7 gates sampling in the traversed region. Nonzero ceiling texels and
   floor samples use indexed colour translation.
4. **Composite each column.** Starting at 092F the driver consumes 16-byte
   secondary records in encounter order. It compares distances with the
   primary hit and uses the second depth to derive a clipping parameter.
   FFFFh ends that ray's list. The primary wall column is drawn afterwards
   at 0A0D–0A2F. Screen resolution, clipping, transparent samples and the
   order of writes all matter for reproduction.

## Extensions and open identifications

**Sky.** A zero sampled ceiling texel at 48D3 selects the backdrop even
when only part of a ceiling tile is transparent. Host 1042:5566–55B9
builds 82 rows of 512 source indices and appends the first 128 indices
of each row for horizontal wrapping. Driver 4735–4775 selects a row from
screen height and GS:16A5A, and a horizontal origin from
(4095 − heading) >> 3. This establishes a heading-dependent panoramic sky.

**Upper faces and A8.** On the +Y crossing with A6 bit 0 set, 599C
checks the previous cell's A2 byte. Zero allows a secondary record,
including depth, a saved boundary depth, face coordinate and side code.
The complementary path at 5A08 can update the saved boundary. A
diagonal crossing has its own neighbour test. At 09BB–09EF the recorded
cell's A8 selects an eight-byte group at GS:17A5E. The side offset
selects a word in that group for the appearance source. 09FB calls the
secondary column routine. Host 1042:660E generates writes proceeding
upward from the central boundary, with a clipping test. This is direct
evidence for textured upper vertical faces in addition to the base wall.
The A2 test here compares a whole cell selector; the sky test above
compares one sampled texel. In the initial level 000, 1571 positions
satisfy this +Y pair of attribute conditions, excluding row zero.
Actual visibility depends on the ray and clipping.

**Columns and floor structures.** The A4=2 inset intersections provide a
mechanism for pillar-like silhouettes. Assigning a specific observed
column to that path still needs a matched DOS view. The upper-face path
does not establish an equivalent lower-face primitive. The visual identity
of floor structures, arbitrary per-cell heights and stacked walkable spaces
remains unverified.

## Requirements for reproduction

A renderer needs the original camera projection and sample grid, subcell
and corner intersections, textured base planes and walls, a wrapped
ceiling backdrop, and more than one depth per view column for clipped
secondary faces. It must preserve per-side appearance, indexed sampling,
colour translation and coverage order. These are behavioural requirements;
the choice of modern rendering algorithm and Vortex capability assessment
remain open.

Run `python3 research/levels/verify_renderer.py` to reproduce the angular
table, viewport, quadrant dispatch and level-000 predicate checks from the
reference RSC. Inspect the annotated quadrant table, plane call and
secondary-record producer and consumer in the private Ghidra project.
No DOS screenshot or per-pixel comparison was made in RE-008.
