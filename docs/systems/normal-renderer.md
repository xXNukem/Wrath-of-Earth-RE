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

### Level 000 load-time pose

**Confirmed from the reference files.** The host loader descriptor at WOE.EXE
file offset 144BEh assigns the first three decoded blocks lengths 28000h,
1C00h and 7818h. The next destinations at file offsets 144D6h, 144DEh
and 144E6h are GS:98B2, GS:98B6 and GS:98AE. The first two receive four
bytes each. The heading descriptor runs through end of stream, two bytes
later. Decoding level 000 through offset 31421h gives little-endian X
00218200h, Y 007B8200h and heading 0EE8h. The camera occupies cell
(33, 123), with fractional word 8200h on both axes. This identifies the
pose supplied by the level loader. A first-frame DOS register capture
remains pending.

To reproduce, inspect the eleven eight-byte descriptors beginning at
144BEh and run `tools.verify_re006.decode_prefix` on entry 000 with
length 0x31422. Read its final ten bytes as two little-endian dwords
and one word. Reference hashes are in the [file inventory](../original/file-inventory.md).

For direction components, driver 0A4B–0B08 indexes the quarter-turn
dwords at GS:BB82 with the low ten bits and their complement (1023 minus
the index). With samples s and c respectively, quadrants 0–3 give
(X,Y) = (c,s), (−s,c), (−c,−s), (s,−c). The native interface evaluates
this camera basis at each sampled column heading. Original grid-crossing
increments are a separate lookup in the traversal routine.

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
(4095 − heading) >> 3. At the level-000 heading EE8h the origin is 34. In the 50E0h
quadrant, 52C8h reads origin + 2 × BP and 53D0h reads the following index.
The VGA masks duplicate each sample into a pair of screen columns. The
panorama uses the active DAC directly. Host 1042:4802 initializes GS:16A5A
to −48 and the idle update converges to −48 (EXE 3F1Bh onward). At rest
display row y addresses panorama row y − 3 at stride 640. The first three
rows read GS:7EDE–865D. At N_NORM:5130–515D the signed row offset leaves
FFFFh in the high word of EAX. Writing the heading offset to AX preserves
that word. The DOS trace at 515Dh shows EAX=FFFF0022h and EDX=8400h;
the operand at 52C8h confirms the fetch. All 1920 bytes match N_SETUP.DRV
at 3097h–3816h. At the initial pose, all 768 RGB pixels in logical rows
0–2 match exactly across the shaded DOS capture, the DOS capture with
identity shading tables and the RE framebuffer.

**HUD placement reference (SKY-001).** In the original 640 × 480 presentation,
logical pixel (x, y) of the 256 × 164 viewport starts at screen pixel
(64 + 2x, 14 + 2y) and occupies a 2 × 2 block (zero-based coordinates).
The helmet's upper frame covers logical rows 0–2 across their full width,
screen x = 64–575 and y = 14–19 inclusive. Private full-screen reference:
`research/validation/im011/presentation/captures/woe_007.raw1.png`.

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

### Primary face and generated row details (IM-007)

Confirmed by Ghidra on the RE-008 reference driver. For a face at the
cell's minimum X, maximum Y, maximum X or minimum Y respectively, the
appearance word lies at byte offset 0, 2, 4 or 6 within the eight-byte
entry. Minimum X and maximum Y reverse the 64-column coordinate.
Compare 5880/592C, 5FB0/6054, 66E4/6794 and 6E20/6EC8.
The signed 16-bit test at 565A–5662 accepts the local interval
[4000h,C000h) and doubles the offset from 4000h. The fallback at
567C–56DC tests the perpendicular inset face. The dedicated corner
handler at 5784 sets DI to zero and adds a quarter Y step. At (57.5,109.5), heading 512, the captured centre ray reaches both boundaries at depth 46306. Its Y increment is 92611, giving inset depth 46306 + (92611 >> 2) = 69458 (GS:E012, record 128 in the private IM-011 corner dump).

Host 1042:6480 initializes the base-wall dispatch pointer to GS:9274.
The loops at 64C9 and 6501 emit sizes starting at one. Thus dispatch
index k selects half-height H=k+1, clipped to 82 visible rows.
For outward row r starting at zero, the source displacement is
floor(32(r+1)/(H+1)) for H<32 and floor((32(r+1)−1)/H) otherwise.
The generated writes sample 31 minus and 32 plus that displacement.
Reproduce by stepping the two host row-generator loops and the
dispatch at N_NORM 0A1B–0A26.

### Horizontal plane row coordinates at the initial pose

**Confirmed by static analysis.** N_SETUP.DRV F510–F547 copies the projection
tables and divides each of the 82 GS:DB82 row distances by 176 to populate
GS:DECA. Read 82 little-endian dwords at file offset 82DBh for the distances,
starting at 005B0000h. N_NORM.DRV 0AE8–0B08 selects 50E0h for heading EE8h.
At 516B–5218 the signed 16.16 products retain bits 16–47. For row r out
from the horizon, D is the table entry and S is its integer quotient by 176.
The centre is the camera origin plus the separately rounded products of D
with forward X and Y. The horizontal step is (floor(S × forwardY / 65536),
−floor(S × forwardX / 65536)), with forward components in raw 16.16.
The left endpoint subtracts 128 steps. Masks 33h and CCh rasterize adjacent
pairs, first advancing four steps per VGA address and then returning across
the row. Pixel x samples at the left endpoint plus (x rounded down to even)
steps. Upper and lower rows use the same fractional coordinates. To verify,
follow the patched adds at 52DCh and the return adjustment at 5328h, then
compare the sampled LIB offset with LIB-004. The initial-pose outer left
sample has A1=7, A2=0 and offset 3190 in both slots.

**Plane shading (IM-014C, confirmed).** For logical viewport row y,
use r=y−82 on the floor and r=81−y on the ceiling (0..81).
At 46F2h–4702h the driver patches both lookup displacements with 2×r;
0200h in the on-disk instructions is replaced. With A7=1, A1 selects
the floor texture and A2 the ceiling texture. At 4862h–4878h and
496Ah–4980h, a is the sampled cell's working A0 byte at
GS:23FD22h+256×cellY+cellX. Both surfaces use the little-endian word
base=GS.word[256×a+2×r], selecting table (base−3000h)/256.
The floor writes GS.byte[base+texel] even for zero. The ceiling tests
the source texel first: zero copies the panorama index directly at
48D8h–48E7h, while other values use the same table as the paired floor.
The IM-011 sky comparison above corroborates the direct panorama path.

### Secondary upper-face sampling (IM-010)

**Wall shade selection (IM-014B.2, confirmed).** Both wall paths use the
live selector word `base = LE16(GS[256*a + 2*min(k,127)])`. The table
index is `(base-3000h)/256` ([LIB-005](../original/woe-lib.md#lib-005--normal-view-vga-palette-and-index-translation-re-007)).
N_NORM:04C9 onward copies A0 from GS:24FD22h into the working grid at
23FD22h (row stride 256). Use the working byte: the driver can write it
at 0754h. Primary boundary hits read the approach-side neighbour
(57A0h, 57F4h); inset paths can read the hit cell (5671h).
58A6h–58EBh uses unsigned integer k=5B0000h/max(depth,54B6h) and
stores the resulting base at hit+0Eh. Secondary faces save the preceding
cell's byte at record+2 (59CEh, 5A66h, 5AFAh, including the diagonal
neighbour). 093Ah–0969h reuses primary k at equal depth, otherwise divides
5B0000h by secondary depth. Only k=2..82 reaches 09DDh–09EAh.

To reproduce, read N_NORM:0B30h+k for the doubled, saturated scale
offset, then inspect the first 3000h bytes of the three IM-011 GS dumps as
48 rows of 128 little-endian words. All yield indices 0..15. Row 0
selects 0; rows 1..15 are scale-dependent; rows 16..31 select a−16.
Rows 32..47 initially select a−32, but rows 32..43 differ in the two
later dumps. For example, row 33 then selects 13. The live lookup is
confirmed; the update trigger for those rows remains unresolved.

**Confirmed by static analysis.** The normal driver clears the saved depth
at 0831h for each ray. At a crossing, A6 bit 0 selects the append path when
the previous cell's A2 is zero. Its complementary handler saves the crossing
depth when the previous A2 is nonzero. On a diagonal the neighbour is the
previous diagonal cell and the recorded side is the Y side. Compare
599Ch/5A08h, 5A30h/5AA0h and 5AC8h/5B34h in the first quadrant.
Quadrant 2's corner path at 694Fh onward complements AX but stores DI.

At 0961h–09FBh the secondary scale k is the primary scale for equal depths
or the integer quotient 5B0000h/depth. Scales outside 2–82 are skipped.
The A8 group word at GS:17A5E + 8×A8 + side addresses **1024 bytes**,
with 64 columns of 16 indices each. The four side offsets use the same
orientation as primary faces. Use the high six fractional bits for the
column, with the recorded side's reversal.

Host 1042:64A9h initializes the generated dispatch at 96D8h, two entries
past the driver's call base 96D0h. Thus H = k−1. For outward row r, the
generated routine at 660Eh samples 15 minus the primary row displacement
for H, stops when that displacement reaches 16, and writes display row
81−H−r. The clip byte starts at zero. When the saved depth reaches the
row-distance threshold indexed by CS:0020[k], the byte at CS:0138 indexed
by 5B0000h/savedDepth supplies the clip (82 minus the quotient, floored
at zero). The generated CMP/JA at 6666h–667Ah stops when clip exceeds
82−H−r. Encounter order precedes the final primary draw at 0A26h.

For level 000, centre rays from (79.5,3.5) and (25.5,19.5) at heading
1024 give near depth 98304, A8 values 1 and 6, material words 913 and
712, and source column 32. Entry scale 60 writes visible rows 0–22.
Both rays then emit a second record at the primary boundary. These vectors
test dispatch and clipping independently of the IM-007 off-axis depth
differences. IM-011 verified both poses against pre-sprite DOS frames with identity shading tables.
