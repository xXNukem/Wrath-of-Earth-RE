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

**IM-021D.2.** Fresh DOSBox-X plane reads at N_NORM:0A48h reproduced the upper eight rows of the IM-011 level-000 references at all three poses. At the initial pose, CPU and Metal also match the complete upper visor band (screen x=64–575, y=14–37), including the first visible PCX row, at scales 1×–5×. The isolated world view exposes the signed fetches described above. At the level-008 drift pose, all 2048 pixels in the upper eight world rows matched the DOS DAC values on both backends. [Sky regression](../../tests/dos_scanout.py) · [Original helmet presentation](../../research/validation/im011/presentation/captures/woe_007.raw1.png)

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
later dumps. For example, row 33 then selects 13. IM-025E traced the PIT updates to the twelve programs at FS:1F96h. [Combat lighting](combat.md#im-025e--luz-paleta-y-explosiones)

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

## IM-015D — World-sprite projection

**Confirmed by static analysis.** Addresses below are both offsets in
N_NORM.DRV and Ghidra addresses in segment 0000. Reference SHA-256
`cbb38b0a4de31f31f57456c964d10f9201f13dca3d3a542bf0a51bded3490998`.

| Quantity | Driver rule and evidence |
|---|---|
| Camera coordinates | At 0F1B–0F58 and 0F5E–0F8F, subtract camera X,Y (GS:98B2,98B6) from the sprite's signed 16.16 X,Y. With C = GS:98CE, S = GS:98CA and M(a,b) = floor(a × b / 65536), forward depth D = M(dx,C) + M(dy,S), and lateral L = M(dx,S) − M(dy,C). Each product is shifted separately. The signed near test rejects D < 54B6h and stores accepted D at record +2. |
| Horizontal position | At 0F92–0FA8, q = trunc_toward_zero(L × B00000h / D). The word at record +0Ah is 128 plus the high word of q, computed modulo 65536. B00000h is 176 in 16.16. At 29F1–2A01 and 2E5E–2E6E the first left and right destination columns are x and x+1. |
| Size and vertical anchor | At 2A3D–2A73 and 2ED8–2F0C, k = floor(5B0000h / D), or 91 pixels of half-size at one cell. Zero skips the draw. The paired column loops consume k positions on each side (2A97–2BC7). For the ordinary column draw, 391E and 3956 add the horizon address 5A08h. GS:9274[4 × k] selects the generated column routine described in IM-015B. It samples the 64-row canvas about its midpoint. In viewport coordinates the canvas spans rows 82−min(k+1,82) through 81+min(k+1,82) (dispatch entry zero has half-height one, as documented above), before source transparency. |
| Orientation | The direct lookup at 2A11–2A33 adds two selectors. The second path dispatches through the word table at 319Fh (2EAB–2EC2). Entries 8, 9 and 10 select 3266h or 328Dh. Both compute sector = (((heading + 256) >> 9) − byte[+12h]) & 7, with heading from GS:98AE. The bank index is word[+0Dh] + ((8 × group + sector) & 255). Group is byte[+11h] at 3266h, or byte[+11h] + byte[+0Bh] at 328Dh. These selectors use camera heading directly. |

**Verification.** Check the driver hash, then inspect the listed ranges
with Re008Renderer.java in the read-only Ghidra project. For a point
with L=0 and D=10000h, the arithmetic gives columns 128 and 129 as
the first pair and k=91. For stored orientation zero, headings 255
and 256 select sectors 0 and 1. These are arithmetic checks. A DOS
frame comparison of sprite placement remains open.

## IM-015E — Sprite occlusion and shading

**Confirmed by static analysis** for the IM-015A/D bank-drawing paths at
29DFh and 2E46h. Addresses are raw offsets in the IM-015D reference driver.

| Rule | Evidence |
|---|---|
| Draw order | The wrapper calls the world pass before the sprite pass at 0012h. Secondary faces and primary walls have already been drawn (092Fh–0A2Fh). The ordinary depth insertion at 3746h–379Fh walks the list until the new signed depth exceeds the current depth, inserting after existing equal-depth records. Dispatch starts at the head GS:1462Eh (29B5h) and follows record +6 (2BC7h, 3182h). Ordinary sprites therefore paint far to near, in insertion order on ties. The separate type-2 insertion uses a distinct key against another type-2 record (37C3h–37E4h). |
| Horizontal and depth clipping | The drawing paths patch their depth from record +2 into the comparison operands at 390Eh and 394Bh (29DFh–29F0h, 2E46h–2E5Dh). Both packed and literal columns require CH=0, hence unsigned screen x in 0..255. CMP/JBE at 3905h/3912h and 3942h/394Fh rejects the entire column when unsigned primary depth GS:[E014h + 16×x] ≤ sprite depth. Equality goes to the wall. The test is per destination column, even when two columns sample the same sprite. |
| Secondary faces and vertical coverage | The column paths read only primary depth before jumping to the generated sampler at 3926h or 395Eh. Secondary encounter depths and their upper-face clip byte do not participate. An accepted opaque sprite sample can therefore overwrite a secondary-face pixel. Transparent source samples preserve the existing pixel. IM-015D gives the vertical viewport cap. |
| Shade selection | At 2A07h–2A1Bh and 2E7Bh–2E87h, BH receives the sprite cell's working light byte a from GS:23FD22h + cellX + 256×cellY. At 2A56h–2A61h and 2EF1h–2EFCh, BL receives CS:[0B30h+k] and BX receives GS:[BX]. Thus the translation base is LE16(GS[256×a + 2×min(k,127)]), using sprite scale k from IM-015D. The ordinary generated sampler translates each nonzero source index through this base (host 1042:653Eh, IM-015B). |
| Alternate column output | The 2E46h path also patches operand 41FEh. At 41E6h–4202h the alternate drawer applies the same x and unsigned primary-depth tests. It calls 3820h on a scratch column at 469Ch. At 46BDh–46E7h, x parity selects alternating rows and nonzero scratch samples write the fixed display index FFh. |

**Reproduction.** Inspect the listed offsets with Re008Renderer.java in
the read-only Ghidra project. Read the patched immediates from their
writers. The on-disk value 12345678h is a placeholder. For a primary
depth P, the two unsigned branches accept P−1 as sprite depth and reject
P and P+1 for any interior P. This is an instruction-level check.

## IM-015H — DOS sprite frame

Confirmed for four level-000 type-4 records in one normal-driver frame.
In DOSBox-X stop at host 0866:1555, set camera X=4F8000h, Y=038000h,
heading=0400h, and run N_NORM.DRV (hash under IM-015D). Break at 2ECEh
for the selected image in ESI, 2EFCh for k and shade base, and 3182h for
the completed sprite. Capture the four VGA read planes before the first
sprite at 2ECEh and after the fourth at 3182h. Relative to the active
segment GS:[16A58h], read plane x mod 4 at 808h + 256y + floor(x/4).
This isolates the bank-drawing pass within the DOS frame.

| World X,Y (raw decimal) | Image | Depth | First left x | k | Shade base (hex) | Blocked / on-screen columns | Changed pixels |
|---|---:|---:|---:|---:|---:|---:|---:|
| 5341184, 1079616 | 246 | 850240 | 155 | 7 | 3000 | 0/14 | 47 |
| 5080768, 1079616 | 245 | 850240 | 101 | 7 | 3000 | 14/14 | 0 |
| 4883008, 884160 | 13 | 654784 | 40 | 9 | 3300 | 5/18 | 143 |
| 5668288, 884160 | 15 | 654784 | 251 | 9 | 3300 | 7/13 | 76 |

Read the list head at GS:1462Eh, follow record +6, and read X,Y at
GS:5EFCEh + dword[record+0Ch]. Reproduce the indexed comparison with the
private IM-015H replay: initialize the frame with the first capture,
load the 256 primary depths from GS:E014h at stride 16 and use the native
draw_sprites with the four observed image indices, working light bytes
0,0,19,19 and identity index-to-output colors. All 41,984 indices matched
after 266 changed. Disabling primary occlusion produced 115 mismatches.
SHA-256 of the row-major 256×164 index buffers:

- Before: `fe698e6bdcfd8f1e9a78747df8227072679bab5a06b39ab7468f933cd2f4c6cb`.
- After: `a64bb8fdf54864a5aacebd1932b621e576b964f031ca3368bed052ca2890e5a8`.

The frame exercises reduced-scale projection, sampling, transparency and
full and partial primary occlusion. Its four footprints are disjoint.
DOS comparisons for magnification, overlapping sprites, equal primary
depth, alternate parity and independent image selection remain open.

## IM-016F.1 — Type-2 textured panels

**Confirmed origin and function.** N_NORM.DRV (IM-015D revision, IP equals
file offset) reads the first instance-list descriptor at 0FC9h–0FDAh.
Level 000 has 225 nine-byte records starting at GS:5EFCEh. At 0FE0h–1000h
the driver tests the record's cell against the visible grid and skips
records with bit 5 of +08h set. At 1005h it saves the record offset in
node +22h. The projection branches on record +02h at 1018h. For example,
1025h–10CBh transforms an endpoint at integer X and cell-centred Y.
At 2848h–2854h it assigns type 2 and inserts the 2Ah-byte node.
2858h advances the source by nine bytes. Dispatch word 29D5h selects
2BE4h, which recovers the source offset and uses record word +04h
to select a 64×64 surface texture at GS:135D1Eh + slot × 1000h (through
2C04h). These nodes draw oriented textured panels in the world.

**DOS cross-check.** In IM-016D complete.gs follow GS:1462Eh and node
link +06h. For type 2, read the dword at +22h relative to GS:5EFCEh.
The initial offsets in draw order are 3BAh, 3A8h and 3E7h, selecting
slots 95h, 19h and 95h. The corresponding textures show window panels.
The north capture gives 573h, 64Bh, 627h, 5E8h and 5FAh in the same list.
Compare initial-after planes against isolated/initial-after using the
IM-015H viewport addressing and initial DAC. The per-plane RGB difference
counts are 56, 53, 54 and 41, totalling 204.

**Gameplay attribution.** The host has a state-changing path for this
list. WOE.EXE 1042:2F14–2F48 searches by cell for records with the low
nibble of +03h below six. At 2FB1h–2FBFh it can set +08h to four.
All three initial panel records have +03h = 88h and fall outside that
search. The static-sprite pass therefore does not account for the 204
pixels. A door interaction for the captured panels remains unverified.

### IM-017 — Initial textured panel rendering

At 1018h–1B8Ah a record spans one cell along X at Y+½ or along Y at
X+½. Bit 6 of +03h selects a corner-to-corner segment (1B8Bh–2854h).
The second diagonal starts at X+1,Y. Both sides retain the record's
endpoint order. GS:98CA/98CE supply the fixed camera basis. Each signed
product is floored before addition. The clipped endpoints carry projected
X, integer half-height and texture phase. The middle screen ray supplies
the third phase sample. Native coverage starts at the integer first X
and walks 1+floor(abs(delta X)) columns toward the second endpoint.

The dispatch at 2BE4h–2E23h steps height by integer error and advances
texture phase by first and second differences; the selected column is
reversed. Depth starts at the *unclipped* first endpoint and advances
linearly by the endpoint depth difference over that column count.
3966h–39EEh rejects primary depth less than or equal to this signed
column depth. The ordinary initial texture dispatch uses the generated
paired vertical sampler, cell A0 and the column's integer scale.
Source index zero preserves the underlying pixel before translation.
The +03h low-six-bit selector 6 instead paints the slot byte on
alternating rows/columns (4062h–41E3h, initial display phase).

After secondary and primary walls, the driver inserts type 1, then type 2,
then type 4 into the same draw list. At 37A0h a new panel precedes another
panel when its two clipped endpoint heights have a smaller sum. Against
a sprite it precedes a smaller first depth. At 3746h a new sprite uses
strictly greater depth against either kind. Equal comparisons retain
insertion order. This pair-dependent insertion cannot be replaced with
a single depth sort. The initial GS list interleaves all three windows
among the 14 type-1 nodes.

The four IM-016D initial-after planes, sampled at 256y+floor(x/4)
in plane x mod 4, give 41,984 pre-HUD indices. The complete and
type-2-disabled frames differ at 206 indices and 204 initial-DAC RGB
pixels. The complete initial port frame matches both the original indices
(FNV-1a 64 `b564b7318b394c95`) and RGB bytes (`cc22c48c6eb20dfa`).
The family-isolated index fingerprint is `de911448ef0f5d3c`.

### IM-017B — Puertas del nivel 000

Registro `GS:5EFCEh+9i`. +00/+01 dan X/Y, +02 orienta el segmento, +04 selecciona textura. Según `+03&0Fh`, hay ocho puertas dobles verticales (0), 98 simples laterales (2), un panel tramado (6) y 110 paneles (8), incluidas las tres ventanas iniciales. Bit 6 indica diagonal.

WOE.EXE 1042:2DC8–2EF9 acepta uso sobre un panel centrado, profundidad ≤1,5 celdas, selector ≤4 y +08=0. Bit 7 de +03 bloquea apertura directa. 2EFC–300F busca por celda y selector <6. Ambas rutas retroceden por +07 y propagan por +06 (FFh termina).

DA39–DB41 actualiza +08 cuando GS:14634h acumula ≥30 ticks PIT y se reinicia (2D7A,D9E1). Apertura 04h…20h, paso 4. N_NORM.DRV 39B8–4059 separa las mitades desde el centro, verticalmente (0) u horizontalmente (2), `+08&1Fh` texeles por mitad sobre segmento fijo. 20h oculta el panel (0FF7) y resta 30h a A9. Cuando todas las hojas quedan a distancia Chebyshev >1 celda, restaura A9, inicia 9Ch y reduce la fase hasta cero.

DOSBox-X, registros 50–51, (18,56)/(19,56): Espacio abrió ambas. A9 recorrió 80h→50h→80h (bloqueo→paso→bloqueo). El cierre comenzó al recolocar al jugador de (18,57) a (18,59) con el depurador.

VORTEX-ARCH-001 permite reutilizar `projectTexturedSegment`, `segmentPoint` y `dynamicSurfaces`. WoE conserva activación, enlaces, reloj, textura y colisión A9.

### IM-017D — Phase references

At 3A10h–3FDAh, the vertical sampler places the remaining source rows at the two ends of a 64-byte column and clears its middle. At 4004h–4059h, a lateral column below 32 samples U+travel through column 32 inclusive. The opposite half samples U−travel down to column 32 inclusive. The full-open test at 0FF7h takes precedence over both.

DOSBox-X level 000 captures use the IM-017B phase bytes. The vertical view is (18.5,55.5), heading 0400h, records 50–51. The lateral view is (18.5,65.5), heading 0C00h, record 78. At 0866:1555h set the pose. At N_NORM:0015h set +08h on the selected records and replay from 0009h on the same host frame. Read the four VGA planes at 0015h with the IM-016D addressing. This holds the background fixed through the opening and closing sequence.

SHA-256 of the concatenated 17 pre-HUD index frames, including both closed endpoints, is `3225a019f22db8ce8b320312c0c3a6e0d17a302bf3c0e69c5041bd3de0ec353a` (vertical) and `15e0c101c3c2d25de30cd16cc83682b67eae12c1fc892762d68b7fdd1b913bff` (lateral). All 41,984 indices match per frame in both views. The private IM-017D debugger log has SHA-256 `137c0654ab7afc65215f776a2cd2a730331b025a82578ca069757dc6e7ea7a10`, with driver replays from line 5204 (lateral) and 5359 (vertical). In the additional IM-017B view at (18.5,57.5), full scene backgrounds differed. Composing the door spans over the captured open-door background matched all phases there.

## IM-027A — Infrared rendering

**Confirmed.** I_NORM selects indices before VGA palette resolution.
A palette swap on the completed frame would miss cell, actor and coverage
differences. See [DRV-003](../original/driver-loader.md#drv-003--infrared-selection-re-005)
for switching and battery timing. N and I below denote raw 16-bit driver
offsets. Add 705F17h or 70D01Ch respectively for the reference WOE.RSC
file offset. H denotes host 1042:IP (EXE 0620h + IP).

| Resource | SHA-256 verified against the archive |
|---|---|
| 183 N_NORM.DRV | `cbb38b0a4de31f31f57456c964d10f9201f13dca3d3a542bf0a51bded3490998` |
| 184 I_NORM.DRV | `a870479769edd7afba938a91bc534621a3993e23a28052af5c16898e1fe76f6e` |

### Index selection

Both enter at 0000, call 02B0 for world geometry and dispatch the object
pass at 0012 (N:0C7E, I:093E). The second call clears the draw-list head
GS:1462E, builds the list at 1311E and dispatches by node type (I:2650,
word table 2674). Both use the [same 32 index translations](../original/woe-lib.md#lib-005--normal-view-vga-palette-and-index-translation-re-007).
For an ordinary translated source index s, infrared reads
`GS.byte[4000h + 256*t + s]`, global table number `16+t`.
The spatial selector is `t = GS.byte[25FDA2h + 256*y + x] >> 4`,
the temperature nibble of A5. The low radiation nibble and distance do
not select the infrared row. Scale still controls projection and clipping.

| Draw path | Normal | Infrared |
|---|---|---|
| Light field | N:04C9–0811 copies A0 to GS:23FD22 and applies projectile lights. GS selector words normally combine working A0 with scale or plane row. | I:04C9 proceeds directly to player visibility and heading. No working A0 copy or projectile light pass. |
| Primary walls | N:58A6–58EB stores the translation base at hit+0Eh. | I:5191–52CB uses hit-cell A5 for insets. Boundary hits read the approach side (52D4, 532C). 5417/54BD form 4000h + (t << 8) at hit+0Eh. 06D9 loads BX for the shared generated sampler at GS:9274. Equivalent base additions at 5B69/5C0D, 62BF/6361 and 6A0B/6AAF. |
| Secondary upper faces | N:093A–09FB resolves the preceding cell with k. | I:54FE, 559A and 5632 save the preceding Y, X or diagonal cell's t at record+2. 05E6–06B3 retains scale limits 2–82, saved-depth clip and A8 material. 0694–06A0 forms BX, then calls through GS:96D0. |
| Floor and ceiling | N:4862–48E7 shares a selected row. Source ceiling zero shows the panorama. | I:4380, 4670, 4960, 4C60 retain paired sampling. At 4490–4522, A1/A2 select slots with the animation operand patched at 0319–035C. Adding A5 into BH of EBX=40000h and shifting right four leaves BH=40h+t. BL is overwritten with each texel. Floor zero is translated. Ceiling zero bypasses translation and writes **C0h**, including the return sweep (461A). The other six writes are 480A, 490D, 4AFA, 4C00, 4DFA and 4EFD. Unvisited fill stays FFh (4542/4548). |
| [Cell sprites (1)](../original/woe-rsc.md#cell-animation), textured panels (2), ground items (5) | N:2A1B, 3994, 3361 use working light. | I:26BE–2702, 362B–3641 and 2FFA–304B use the corresponding placement cell's t. Mode 6 panels still write the fixed stipple index directly (2895, 3CFA–3E7B). |
| Projectile or impact (3) | N:35C9 fixes BX to 3000h. | I:31EE–3266 selects the flight or impact image and sets BX to **4F00h** for both. |
| Actors (4) | N:2878–2891 skips records with (+10h & 2) and (+0Fh & 7) < 3. N:2E87 uses the current cell. | I:2521–2592 proceeds to the neighbourhood test without that veto. At 2B28 the **whole byte +0Ch** replaces BH. 2B8F–2B95 sets BL=0 and adds 4000h. The [placement inventory](../reference/im024a-actores.csv) contains decimal 0,1,3,4,5,6,8,10,11. There is no shift or mask on this field. |
| First-person pieces | H:BA58 selects the player's source A0 with scale slot 127. BA14 uses 3000h for flash. | H:BA83–BA8F selects **4800h** for hands/body and BA3F–BA4B selects **4F00h** for flash. BAD4–BADE translates the opaque runs. |

I:35C2–35FA still clips ordinary sprite columns against primary depth.
Actor +13h in 80h–FEh selects the alternate path (2B2D–2B43, 2BE7).
3E7E–437F tests the translated scratch column and writes FFh on alternating
positions with nonzero samples. Visibility of the image alone establishes
neither targeting eligibility nor a new rule for AI.

H:182A calls 2BD4. Active 6 branches directly from 2BDD to RET at 2D43,
freezing both the selector programs at FS:1F96 and the DAC programs at
FS:20E4, including their random draws. Existing colors persist. The
independent DAC[0] writes at 18BE–18D5 and the pending fade at 1561–1580
have no such guard. Neither overlay supplies a separate full RGB palette.

### DOS oracles and limits

Run `python3 tools/verify_re004.py`. Decode from the entries as 16-bit
x86 with 386 overrides, following patched operands and dispatch tables.
Use the [IM-027A setup and trace hash](../original/driver-loader.md#im-027a--dos-reproduction).
The following references are from the private
[trace](../../research/validation/im027a/observations.txt). At H:155A,
before H:8C3C, read little-endian segment V from GS:16A58. For each
VGA read plane p=0..3 (3CEh index 4, 3CFh data p), take the byte at
`V:0808h + 256*y + floor(x/4)` for x mod 4 = p. Hash 256×164 bytes in
row order. Restore the read plane. Compare indices separately from DAC.

| Lines | Reproduction and result |
|---|---|
| 1–20 | Level 000, X=218200h, Y=7B8200h, heading EE8h, full detail. F8 changed 41,977 of 41,984 indices. All 256 primary records at GS:E012 (stride 16) matched in bytes 0–13. All infrared +0Eh words were 4800h. Normal and returned normal SHA-256 `abff244d37510ef9600fc234e67715e436240d553e463ddd1bdae6f2a62e740f`. Infrared `e9919f53e43954ba96f94d29635a1ef97ad0256eea8641470ae2508eee464d06`. At x=0 the top sample was C0h and the bottom was 5Bh (slot 7, offset 3190, source 7Ah). |
| 40–50 | Replay 14EF→155A at that pose with requests 4,6,4. H:3C6C into ES:DI scratch returned identical 768-byte DAC data, SHA-256 `6faf44c7d319813810b90a3b6d1cdaeb8c6feac0e01ab0da2108983f72ff9500`. In this capture DAC[C0h]=(63,12,0). Isolate 2BD4 with CX=32. Infrared preserved FS:1F96–22F9, GS:0000–2FFF and RNG cursor 615. Normal changed 47 and 896 bytes respectively and advanced to 616. |
| 51–74 | Mentor 0 in 000, GS:5F7B7, state 0. (86,13) facing east was occluded. Use (88,11), fractions 8200h, heading 0400h. Repeat 14EF→155A with (+10h,+0Ch) = (4Dh,06h), (4Fh,06h), (4Fh,0Bh). Setting bit 1 removed the node at relative offset 07E9h in normal and changed 3,233 pixels. Infrared retained the node and identical pixels. Changing +0Ch then changed 3,233 infrared pixels within x=88–169, y=39–127. The earlier [IM-025 damage control](../reference/im025a-dos.csv) tested vitality and occupancy, leaving the rendering question open. |
| 82–88 | Keep the last Mentor case and change only A5 at GS:260AFA (88,13) from 80h to 8Fh then 2Fh. The first change left the frame identical. The second changed 10,735 pixels. The central primary wall base changed from 4800h to 4200h. |

The initial world, actor and cell comparisons are dynamic. Individual
secondary, panel, projectile, hand, flash and alternate-column paths above
are static findings awaiting isolated pixel comparisons. Reduced detail,
every level transition and values of +0Ch outside the stored range have
no infrared oracle here. No physical temperature scale is inferred.
