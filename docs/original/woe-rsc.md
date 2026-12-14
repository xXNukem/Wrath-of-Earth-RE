# WOE.RSC — Resource Container

## RSC-001 — Directory structure

Status: CONFIRMED

WOE.RSC is an indexed binary resource container.

Reference file size: 17386700 bytes.

All directory integers are little-endian.

### Container header

| Offset | Size | Description |
|---|---:|---|
| 0x00 | 2 | Unsigned resource count |
| 0x02 | count * 25 | Resource directory |
| Variable | Variable | Resource payloads |

The reference archive contains 309 entries.

### Directory entry

Each entry occupies exactly 25 bytes.

Offsets below are relative to the beginning of an entry.

| Offset | Size | Type | Description |
|---|---:|---|---|
| 0x00 | 4 | uint32 | Resource byte length |
| 0x04 | 4 | uint32 | Unresolved metadata field |
| 0x08 | 4 | uint32 | Absolute file offset |
| 0x0C | 13 | char[13] | Resource name field |

Observed names are ASCII and null-terminated.

Python representation:

    struct.unpack_from("<III13s", data, 2 + index * 25)

Directory end:

    2 + 309 * 25 = 7727 = 0x1E2F

### Rejected interpretation

An initial 27-byte entry hypothesis was tested and rejected.

It correctly decoded the first resource but caused subsequent
entries to become progressively misaligned.

The corrected 25-byte structure successfully decoded all entries.

## RSC-002 — Resource boundaries

Status: CONFIRMED

All 309 resource ranges were validated.

| Check | Result |
|---|---|
| Directory end | 0x1E2F |
| First payload offset | 0x1E2F |
| Last payload end | 0x1094CCC |
| File end | 0x1094CCC |
| Range errors | 0 |
| Continuity errors | 0 |

All resources in the reference archive are contiguous.

The first entries demonstrate the layout:

| Name | Size | Offset |
|---|---:|---|
| B0 | 8229 | 0x1E2F |
| B1 | 8278 | 0x3E54 |
| B2 | 8222 | 0x5EAA |
| WC | 7635 | 0x7EC8 |
| WO | 14036 | 0x9C9B |
| C0 | 36864 | 0xD36F |

Continuity has been established for this dataset, not necessarily
for every possible archive revision.

## RSC-003 — Directory metadata

Status: HYPOTHESIS

The second uint32 field may contain packed DOS date/time metadata.

Its value distribution and repeated values are consistent with
this interpretation.

Examples:

| Resource | Raw metadata |
|---|---|
| B0 | 0x1D0F7701 |
| B1 | 0x1D0F7F57 |
| 000 | 0x1E33A034 |
| 001 | 0x1E33A03D |
| N_SETUP.DRV | 0x1EF3702B |

The field must not be assigned a definitive semantic meaning until
its encoding and executable usage have been investigated.

## RSC-004 — Resource extraction

Status: CONFIRMED

A local Python extraction procedure successfully extracted all
309 resources and generated a SHA-256 manifest.

Local output:

    research/extracted/rsc_extracted/

The directory contains 309 payload files and manifest.json.

The extraction procedure checked resource boundaries, continuity,
unique names and safe output paths.

The original archive remained unchanged.

The reusable extractor has not yet been added to tools/.

### Resource inventory

| Extension | Count |
|---|---:|
| SMP | 124 |
| SPC | 100 |
| No extension | 41 |
| FST | 21 |
| SND | 9 |
| PCX | 7 |
| DRV | 3 |
| BIN | 3 |
| DAT | 1 |
| Total | 309 |

Extensions alone do not establish the internal payload formats.

## RSC-005 — PCX images

Status: CONFIRMED

HZ.PCX and HX.PCX contain recognizable PCX headers.

Observed header fields:

- Manufacturer: 0x0A.
- Version: 5.
- Encoding: 1.
- Bits per pixel per plane: 8.
- Minimum coordinates: 0, 0.
- Maximum coordinates: 319, 239.
- Derived dimensions: 320 x 240.

Full image decoding has not yet been validated.

The remaining PCX resources require inspection.

## RSC-006 — Level resources and spatial data

Status: CONFIRMED (RE-006, reference hashes in [file inventory](file-inventory.md)).

Twelve consecutive resources use hexadecimal numeric names.

| Name | Size | Offset |
|---|---:|---|
| 000 | 288065 | 0x794830 |
| 001 | 245055 | 0x7DAD71 |
| 002 | 268454 | 0x816AB0 |
| 003 | 248342 | 0x858356 |
| 004 | 240366 | 0x894D6C |
| 005 | 273516 | 0x8CF85A |
| 006 | 327116 | 0x9124C6 |
| 007 | 197945 | 0x962292 |
| 008 | 325661 | 0x9927CB |
| 009 | 208258 | 0x9E1FE8 |
| 00A | 277037 | 0xA14D6A |
| 00B | 129979 | 0xA58797 |

### Host loader and spatial block

Host IPs below use Ghidra segment 1042 (EXE offset = IP + 0620h).
At 5533–554C the host formats the low three hexadecimal digits of
GS:[98C6] into the name at FS:4AD6. At 5555 it selects that RSC entry
through 5846. At 5560–5563 it passes FS:4AFE to routine 53FA.
The first two little-endian (GS destination, decoded length) dword
pairs at EXE 144BEh are (24FD22h, 28000h) and (16A5Eh, 1C00h).
At 5479 the decoder at 1000:0321 receives input callback 1042:50F4
(RSC refill via 5120 → 58A4) and output callback 1042:516A.
The latter writes successive bytes and advances the descriptor when its
length is exhausted.

**Location.** The first 28000h bytes of decoded output, offsets
00000h–27FFFh, contain spatially indexed level data. The RSC offsets
in the table locate the compressed streams. Examples of host consumers:

| Host IP | Decoded base offset | Evidence |
|---|---:|---|
| 1BC5–1BDB | 00000h | Packs bytes GS:98B4 and GS:98B8 into BL and BH, reads GS:[24FD22h+EBX] and uses the byte to index a word table. |
| 1A4C–1A60 | 10080h | Packs the same coordinates into DL and DH and reads GS:[25FDA2h+EDX]. |
| CE96–CEC6 | 20080h | Tests each coordinate modulo 128 against the two boundaries 0 and 127. The interior path packs the original coordinate bytes into AL and AH and tests the low nibble at GS:[26FDA2h+EAX] against 9. |

### Embedded level panorama

**Confirmed.** Each entry 000–00B contains a 512 × 82 single-plane indexed
PCX in its fourth MSB-first dictionary stream. After end code 256 round to
the next byte. Host 1042:5232–524A consumes up to nine zero bytes and an FFh
separator before the next stream. The destination descriptor at EXE 144FEh
supplies GS:135D1E. Host 1042:5566 skips the 128-byte header. Its row decoder
treats C0h as literal and C1h–FFh as a run followed by an index, then copies
128 wrap bytes after each 512-index row. It stops after 82 rows.

For the reference 000 entry, the four stream starts are 0h, 837Eh, 427B6h
and 42D63h relative to the entry. Expanding the fourth gives 28298 bytes.
Decode that PCX independently and hash the 41984 row-major index bytes.
The SHA-256 is `fef4916a2ac58003e0e281c578fe67f358686c0b72e04d9203a59526a9f2f041`.
See [sky sampling](../systems/normal-renderer.md#extensions-and-open-identifications)
for heading, vertical offset and use of the normal DAC.

### Spatial layout of the first 160 KiB

**Confirmed for the stored map.** Host 1042:299E–29D4 (EXE 2FBEh
onward) clears EDI and loads CH=CL=128. The inner loop visits 128
successive bytes. The outer loop restores the row start, advances it by
256 and repeats for 128 rows. At 8C8E–8CDD another traversal starts
at zero, advances 128 positions, then skips 128 bytes before the next
row. Together with the coordinate packing above, this establishes a
128 × 128 domain, x and y from 0 to 127. At CE96 the boundary test
masks each coordinate with 7Fh; the lookup at CEB7 uses the original
bytes. Applying that mask to every host lookup would change its semantics.

Five consecutive 8000h-byte regions each hold two byte attributes per
position. In each 256-byte row the first 128 bytes belong to one
attribute and the next 128 to its partner. For logical plane k (0–9),
the offset from the start of the decoded level is:

    (k // 2) * 0x8000 + (k % 2) * 0x80 + y * 0x100 + x

Each logical plane accounts for 4000h bytes. The ten planes cover the
entire 28000h-byte block. Plane numbers describe physical order.

| Planes | First-byte offsets | Host evidence or remaining uncertainty |
|---|---|---|
| 0, 1 | 00000h, 00080h | 1BD2 reads a byte used as a table index. A byte store to the partner base is visible at 6CF1. |
| 2, 3 | 08000h, 08080h | Separate byte reads at 8309 and 80CF. Their geometric meanings remain open. |
| 4, 5 | 10000h, 10080h | 299E–29D4 uses plane 4 to update plane 6 at the same coordinate. At 1A58–1A65 the low nibble of plane 5 selects a table entry. |
| 6, 7 | 18000h, 18080h | 29AE–29BF preserves bit 0 of plane 6 and replaces the other bits with twice (plane 4 + 1), truncated to a byte. At 8C95 a zero byte in plane 7 skips a conditional update. |
| 8, 9 | 20000h, 20080h | Plane 8 occupies the first half of each row and has 23 distinct values in level 000. The [normal-view secondary face path](../systems/normal-renderer.md#extensions-and-open-identifications) uses it to select appearance by side. On the interior path at CEB7–CEC6, low nibble 9 in plane 9 yields the same carry-set result as the boundary test. |

Level 000 has respectively 34, 32, 40, 180, 4, 8, 6, 3, 23 and 18
distinct byte values in these planes. The other eleven levels admit
the same partition with the shared host loader. Geometric meanings
such as wall type, height or material remain unresolved. The dimensions
above refer to stored positions; world units and compass orientation
remain unresolved.

**Local top-down view.** Run `python3 research/levels/spatial_atlas.py 000`
with Pillow to generate `research/levels/level-000-spatial.png`.
Each panel uses the same discrete byte palette, with x increasing right
and y increasing down. All panels show the decoded state before host updates.

**Verification.** Run `python3 tools/verify_re006.py` from the repository.
It verifies the archive hash and independently expands only the first
29C00h bytes of each entry. All twelve first blocks have distinct SHA-256
digests. The end of the second block contains the offsets consumed by
the [library reader](woe-lib.md#lib-003--level-supplied-block-references).
The verification is static and uses the reference files.

### Basic movement collision (RE-006)

**Confirmed by static control flow.** At 1042:39D5 the host adds the Y
delta to the candidate coordinate. At 39E8 it calls C988. Carry set
skips the write to GS:98B6 at 39F6. The X path at 3A26 calls CA58 and
conditionally commits EDI to GS:98B2 at 3A30. Both paths apply a
separate veto after the spatial test. IM-017E measured the signed leading
offset at ±6800h and the transverse endpoints at ±6400h in 16.16 coordinates. One blocking sample
suffices to veto that axis.

When GS:9945 is zero, CB28 (Y) and CC08 (X) dispatch on the high nibble
of plane 9. Inspect the eleven little-endian word entries at CS:CB50 and
CS:CC30 (EXE D170h and D250h), indexed by twice the nibble. The normal
wrappers install CB91 and CC71 for entry 1. The outcomes below apply
to the sampled cell in this path.

| High nibble | Terrain test | Level 000 cells at load |
|---|---|---:|
| 0, 5, 6, 7 | Always clears carry for the sample (CB7C / CC5C). | 11262 |
| 2, 8 | Always sets carry for the sample (CB7E / CC5E). | 4429 |
| 1 | Compares fractional coordinates and the signed probe parameter with axis-dependent thresholds. | 660 |
| 3, 9 | Compares one fractional coordinate against the other and a signed probe extent. | 16 |
| 4, A | Corresponding diagonal test with one fractional coordinate reflected about 63 after scaling to 0–63. | 17 |

The low nibble is unused in this dispatch. The low-nibble test at CEB7
belongs to a different caller. With GS:9945 nonzero, CB28/CC08 bypass
the table and test coordinate borders instead. Alternate wrappers C9F0
and CAC0 install CB80 / CC60 for class 1: a plane 4 byte unequal to 2
clears carry immediately, otherwise the fractional test runs. Thus the
normal terrain probe needs only one stored attribute. Final movement
also depends on where the footprint falls and the caller's separate veto.

**IM-013E.1 — exact interior tests, confirmed by static analysis.** Let
`u` be the unsigned 16-bit fractional part of the sampled coordinate
along the moving axis and `v` the transverse fraction (Y probe uses
`u=y, v=x`. X probe swaps them). Let `d` be signed CX at dispatch,
`U=u>>10` and `V=v>>10`. The table gives the complete carry-set
condition. Every other sample clears carry.

| Class | Carry set (inclusive endpoints unless shown) | Y / X handler in segment 1042 |
|---|---|---|
| 1 | `4000h ≤ u < C000h` and either (`d ≥ 0` and `v ≤ C000h`) or (`d < 0` and `v ≥ 4000h`) | CB91 / CC71 |
| 3, 9 | `U` lies between `V` and `V+d`, in either order | CBAE / CC8E |
| 4, A | `63−U` lies between `V` and `V+d`, in either order | CBD6 / CCB6 |

IM-017E corrects the single-cell path. With V measured at the transverse
coordinate minus 6400h, a split (64−V < 51) tests that endpoint with
extent 64−V and then the positive endpoint with the remaining extent
negated. A single-cell probe jumps directly to the positive endpoint at
plus 6400h with CX = −51 (C988–C9EC / CA58–CABC). The diagonal handlers
use signed byte comparisons. Both endpoints fit in a signed byte for
these extents. Class 1 tests the sign of the 16-bit subtraction
`u−4000h`, which excludes exactly the upper endpoint C000h.

These are static predicates on the sampled terrain and footprint.
GS:9945 selects the previously described border bypass. The independent
runtime veto at C8F0, called at 39EF / 3A2B, scans a 3×3 neighborhood.
For each non-FFFFh reference it tests the referenced X/Y pair against
the candidate. Both differences within ±6800h inclusive veto that axis.
IM-016E.1 below identifies the records used by this veto.

To reproduce, inspect the RE-006 dispatch words and disassemble the
paired handlers above through their jumps to CLC or STC in the
reference WOE.EXE (SHA-256
`bf7993043dc648024656950845a52249875bd91f72def9b8eb3fbc4c4171b3d8`).
Add 0620h to each segment-1042 offset for its EXE file position.

Run `python3 research/levels/passage_000.py` for the private
`research/levels/level-000-passage.png`. It classifies the original bytes
at load time and preserves conditional cells as a third category.

### Basic visible geometry in the normal view

**Confirmed by static analysis.** Plane 4 selects how the normal-view
traversal handles an encountered cell. Plane 9 high nibble independently
selects the movement test. The two selectors suffice for the following
comparison of the initial level 000. Counts come from the decoded bytes.

| Movement test | Plane 4 = 0 | 1 | 2 | 3 |
|---|---:|---:|---:|---:|
| Pass | 11262 | 0 | 0 | 0 |
| Block | 172 | 21 | 8 | 4228 |
| Conditional | 548 | 0 | 145 | 0 |

Offsets below are relative to the beginning of N_NORM.DRV (RSC offset
705F17h, SHA-256 cbb38b0a4de31f31f57456c964d10f9201f13dca3d3a542bf0a51bded3490998).
The host invokes the normal driver at 1042:1555. In that driver,
0846–086B selects a view quadrant. For quadrant zero, the packed cell
advances along X, Y or both after the comparison at 5520. The three
plane-4 tables at 558A, 5592 and 559A correspond to the crossing
direction. For the Y crossing at 5A1C–5A24 the four targets are:

| Plane 4 | Target | Demonstrated operation |
|---|---|---|
| 0 | 55B0 | Advance the traversal and sample another cell. |
| 1 | 57A0 | Record a hit at the crossing. Use plane 3 and the byte at GS:14632 to select the appearance-table entry. |
| 2 | 563C | Compare a quarter-step distance with the next crossing. A subsequent within-cell test uses 4000h. A hit can use an adjusted distance at 5664–5679; another branch continues traversal. |
| 3 | 5848 | Record a hit at the same crossing distance as class 1. Select the appearance entry through a different table using plane 3. |

The hit paths write the packed cell at record +0, distance at +2, an
inverse-distance scale at +6 and an appearance source pointer at +Ah
(586B–58C1). The differing lookup for 1 and 3 establishes an appearance
variant; these two paths alone do not demonstrate different wall shapes.
Plane 6 bit 0 selects preprocessing before plane 4: for the Y crossing,
table 55A2 selects 5A08 or 599C. The latter can append an additional
16-byte record depending on a neighbouring plane-2 sample. Thus the
two selectors in the matrix describe base classes; extra visual records
can depend on other data. The quarter-step test concerns horizontal
placement. A per-cell vertical height has not been identified.

Reproduce with `python3 research/levels/visible_000.py`; the private
output `research/levels/level-000-visible.png` aligns movement and visual
classes at the same scale. The table counts and map describe initial cell
data. Exact perceived appearance has not been compared with a DOS frame.

### Vertical projection of the base world

**Confirmed by static data flow in the normal view.** The base floor
and ceiling share a fixed, symmetric projection about the boundary
between two screen rows. Base-wall hits span that interval at the hit
distance. These paths get their vertical dimensions from program
constants and projection tables. The level supplies horizontal hit
locations and surface selectors. Addresses below are payload offsets
unless explicitly prefixed with the host segment.

| Component | Source of vertical coordinates | Evidence |
|---|---|---|
| Floor and ceiling | For row index r, the lower destination is 5A08h + 100h × r and the upper is 5A08h − 100h × (r + 1), plus the same horizontal offset. The plane pass ends before r = 82. | N_NORM 46F0–472C patches the destination operands, used at 48C6 and 48E6. The row loop ends at 4A2A–4A32. |
| Distance along the plane | Both rows use the same horizontal sampling position. The row-distance table contains 82 dwords equal to 5B0000h / (r + 1), rounded to nearest. | N_SETUP F510–F51E copies embedded bytes to GS:BB82, placing source 82DB at GS:DB82. F51F–F547 derives a second table at GS:DECA by signed division by 176. N_NORM 4781 onward indexes by row before 4850 and 4883 read planes 1 and 2 at the resulting cell. These feed lower and upper source selection respectively. |
| Base walls | All eight hit endings store unsigned floor(5B0000h / max(distance, 54B6h)) at hit +6. A4 can change the horizontal intersection, and hence the distance used here. | N_NORM 58A6–58C1 and seven counterparts. At 0A1B–0A26 this scale selects a generated drawing routine via GS:9274. Host 1042:6480–653D builds the size table; 1042:653E emits matching upper and lower writes, pitch 100h, capped at 82 rows per half. |

This establishes constant base-plane separation in projection and a
centered viewpoint for these surfaces. An absolute world Z, a physical
height in world units, and the silhouettes of separately composited
elements remain undetermined. In particular, different apparent wall
heights at different distances do not establish stored per-cell heights.
Level 000 has 32 distinct A1 and 40 distinct A2 values; their traced
uses select surface appearance after row placement.

Run `python3 research/levels/verify_vertical.py` to check all eight
wall formulas, all 82 row-distance constants and the two level-000
inventories against the reference archive. The private Ghidra project
retains annotations on the plane pass, scale calculation, draw dispatch
and host column generator.

## RSC-007 — SMP resources

**CONFIRMADO · IM-028A.** El manifiesto y los 309 registros de [WOE.RSC](#rsc-001--directory-structure) coinciden en nombre, posición, tamaño, metadatos y SHA-256 del contenido. [Inventario de las 245 muestras](../reference/im028a-audio.csv) en orden de directorio. Las posiciones son absolutas y decimales. La duración es nominal, en milisegundos antes de completar el último bloque. [Reproducción y evidencias DOS](../systems/audio.md).

| Familia | Entradas / contenidos distintos | Bytes totales | Bytes por entrada | Duración a 12 658 Hz | Prefijos SCRS |
|---|---:|---:|---:|---:|---:|
| SMP | 124 / 104 | 1 783 779 | 142–63 862 | 0,011–5,045 s | 25 |
| FST | 21 / 20 | 63 085 | 1 508–6 556 | 0,119–0,518 s | 0 |
| SPC | 100 / 100 | 5 732 567 | 11 499–183 808 | 0,908–14,521 s | 1 |

Sound Blaster consume **todo** el recurso como PCM mono de 8 bits sin signo, silencio 80h. Un byte equivale a una muestra. Para N bytes, duración nominal en DOSBox-X = N / 12 658 segundos y bloques con datos = ⌈N / 400⌉. El host toma N de los bytes leídos. Lee desde el primer byte sin descompresión, cambio de frecuencia ni bucles por muestra. En 99 SMP, 99 SPC y los 21 FST no aparece la estructura siguiente.

### Prefijo de 80 bytes

Campos observados, offsets hexadecimales relativos y enteros little-endian. Las columnas `scrs_name` y `scrs_field_20` del inventario quedan vacías cuando falta el prefijo.

| Offset | Tipo | Contenido en las 26 entradas |
|---|---|---|
| 00 | u8 | 01 |
| 01–0D | 13 bytes | Nombre ASCII hasta el primer NUL. Puede quedar texto detrás, por ejemplo en GX, RD y 08.SPC. |
| 0E | u16 | 5 |
| 10 | u32 | N − 80 |
| 14 / 18 / 1C | tres u32 | (180,0,64) en GW y GZ, (34,0,64) en R1, RA, RB, RF, RG, RH, RJ, RK y ceros en los demás |
| 20 | u32 | 8 000 en E2, GE, GF. 12 000 en los diez con +14 distinto de cero. 13 000 en E6–E8, EA–EE, GG, GX, R3, RD y 08.SPC |
| 24–4B | 40 bytes | Ceros |
| 4C–4F | 4 bytes | ASCII `SCRS` |

**INFERIDO.** +20 parece una frecuencia de origen. **DESCARTADO** como selector de frecuencia de reproducción DOS. La procedencia exacta del prefijo queda **PENDIENTE**.

Los registros 18 y 19 son `GE.SMP` y `GF.SMP`, en 377356 y 381529. Ambos tienen 4 173 bytes idénticos y nombre interno `G0.SMP`. El recurso independiente `G0.SMP` mide 5 792 bytes. `GX.SMP` indica `GW.SMP`. La línea anterior de RSC-007 contenía un comando de otro proyecto insertado en el nombre GE. Se corrigió con los dos registros de directorio y sus extracciones. La identidad de reproducción procede del nombre externo y la familia, incluso cuando coinciden los bytes.

## RSC-008 — SPC and other proprietary resources

**CONFIRMADO · IM-028A.** Las 100 SPC son PCM de la vía exclusiva de avisos y diálogos. Las claves son 00–27 en decimal, AA–AN, BA–BV, CA–CD, DA–DK, EA–EC, FA–FD, GA–GE, HA–HD y KA–KE. Solo `08.SPC` (registro 233, 23 258 bytes) tiene prefijo SCRS. Las FST son pasos 00–14 en hexadecimal. Véanse [selección de efectos y música](../systems/audio.md) y [pruebas de integración](../integration/implementation.md#im-028a--audio-original).

`A0.SND`–`A6.SND`, `A8.SND` y `A9.SND` suman 3 255 bytes. Son 1 085 registros de presentación de tres bytes, sin cabecera. En 4BFEh–4C17h se lee AX (clave de dos caracteres en orden de archivo), DL (etiqueta) y se avanza tres bytes. AX=0 omite la llamada. Solo `A3.SND`, registro 7 desde cero (+15h), contiene una clave distinta de cero, `SH` con FFh. El controlador de música `SND.BIN` es otro recurso, registro 189, 9 548 bytes.

**CONFIRMADO en [IM-029A](../systems/music.md).** SND.BIN comienza en 745DB3h y contiene código AdLib, banco FM y seis composiciones. La tabla de cabeceras está en el offset local 1235h.

**PENDIENTE.** La semántica individual de las claves sin llamador identificado. Se conservan las observaciones independientes de otros recursos.


- C0 through C3 each contain 36864 bytes.
- F0 through F5 each contain 16128 bytes.
- C0 through C3 begin with zero bytes.
- F0 through F5 begin with repeated 0xBF values.
- B0 through B2 have similar initial byte patterns.
- Three DRV resources are present.
- ENDGAME.BIN and CREDITS.BIN are present.

These observations do not establish resource semantics.

## Reproduction

Parse the header and directory using the documented layout.

Validate every range against the archive size.

Verify consecutive payload boundaries and the final payload end.

Compare the results with the reference archive hash.

Original resource payloads must not be committed to Git.

## IM-015A — World sprites in numbered level resources

**Confirmed by static analysis.** The numbered level family (000–00B,
manifest IDs 194–205) supplies an indexed bank of world sprites to the
normal-view driver. For level 000 (RSC offset 794830h), the second
compressed stream at entry offset 837Eh supplies graphics at GS:9FD1E.
The third at 427B6h supplies the offset table at GS:9ED1E. The loader
and stream boundaries are documented in RSC-006. The corresponding
destination descriptors are at WOE.EXE file offsets 144EEh and 144F6h.

In N_NORM.DRV, 0000:2A11–2A33 adds a byte selector to a word selector
and reads the resulting indexed dword from GS:9ED1E. At 2A43 it adds
GS-relative base 9FD1Eh. The routine scales by depth at 2A4A and
passes the selected graphics to the drawing routine at 3820h via the
calls at 2AC2h and 2AD6h. A second drawing path repeats the same
table and base lookup at 2ECEh–2EE5h.

**Reproduction.** Compare SHA-256 of extracted 000 and N_NORM.DRV
with their manifest rows, inspect the two little-endian descriptors
with `xxd -s 0x144ee -l 16 original/WOE.EXE`, and inspect the driver
addresses above in Ghidra. Individual decorative objects in 000 have
yet to be matched to bank indices or DOS screen positions.

## IM-015B — Level 000 sprite encoding

**Confirmed for level 000.** Expand the two IM-015A streams through
dictionary end code 256. Stream 2 yields 500,998 bytes. Stream 3 is
exactly 395 little-endian uint32 offsets, measured in bytes from the
start of expanded stream 2. Entry 0 is zero, entry 394 is 500,509.
Each record ends at the next offset, or at bank end for the last.
There is no count, end sentinel, per-sprite header or dimension field.

Every sprite occupies a logical 64 × 64 canvas. Its 64 column records
alternate outwards from the centre in x order 31, 32, 30, 33, …, 0, 63.
N_NORM.DRV 29F1h–2A01h sets up adjacent destination columns. At
2AB1h–2AD8h it draws the first on the left and the second on the right,
decrementing and incrementing the respective cursors. The next-record
stride is computed at 2A79h–2A90h and repeated at 2AF4h onward.

| Column header (hex) | Following bytes | Decoded rows, top to bottom | Columns in 000 |
|---|---|---|---:|
| 40 | 64 literal indices | Rows 0–63 | 439 |
| 80–BF | One-byte count N, then N literal indices | Start at header minus 80h. All observed counts are positive and fit the remaining height. | 14,793 |
| C0 | 00 | Entire column transparent | 10,048 |

N_NORM.DRV 3820h–3830h branches by header. The full-column path
at 392Bh advances past the header. The partial-column path clears
64 scratch bytes, masks the start row with 7Fh at 38CBh and copies
the counted bytes at 38D7h–38EBh. C0h returns at 3963h. Omitted
rows and literal index zero are transparent. The column routine
selected at 2A61h is generated by WOE.EXE 1042:653Eh. It samples
rows above and below the midpoint and emits JCXZ to skip the
translation and framebuffer write for a zero sample. Other bytes
are palette indices, including values equal to column header bytes.

**Verification.** Walk 64 columns from each offset using the lengths
above. All 395 walks ended exactly at their record boundary. Fill a
zeroed canvas using the documented x order and hash its 4,096 row-major
index bytes before applying the LIB-005 palette. The private 64 × 64
indexed PNGs in research/validation/im015b use index zero as PNG
transparency. Reopening them preserved every index and the transparency key.

| Decimal index | SHA-256 of row-major indices |
|---:|---|
| 0 | c2cbd8bcc8439cdccf1c226e4c9a3d05b3fee19d8b212617efedfed00f2357df |
| 184 | 4fcad03fdc5d08e6331dec546c71a34c1307ef5811b16941e080635d14cd1e7d |
| 394 | 199726cf0fc69a0b5fdd185c228c2c8df0a16a11c758e61788481c3bcecb1310 |

## IM-015H — Sprite banks across all twelve levels

Confirmed for WOE.RSC SHA-256 `3bbf4ebd7abfe4b58e253a05ebee29ea3fcad8f8f9cf0c3291f24e53c6fdc876`.
Stream 3 contains one little-endian 32-bit offset per sprite. Its expanded
length determines the count. The loader destinations bound the table to
1000h bytes (9ED1Eh to 9FD1Eh) and the bank to 96000h bytes (9FD1Eh to
135D1Eh). The level-000 column encoding consumed every record exactly in
all twelve banks.

| Resource | 000 | 001 | 002 | 003 | 004 | 005 | 006 | 007 | 008 | 009 | 00A | 00B |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Sprites | 395 | 366 | 443 | 373 | 299 | 347 | 474 | 412 | 349 | 320 | 401 | 159 |

Reproduce with CTest `sprites_000`. The probe opens resources 000–00B through
Level::sprites and checks all counts. Three level-000 images have independent
index hashes. The other records have structural validation.

## IM-016A — Level 000 decoration instances

**Confirmed for the four IM-015H draws.** The first compressed stream of
entry 000 starts at WOE.RSC offset 794830h. After 28000h spatial bytes
and a 1C00h-byte block, its third destination descriptor (WOE.EXE file
offset 144CEh) places 7818h decoded bytes at GS:5EFB6h. The instance
references in the DOS frame use a base 18h bytes into this block.
Host 1042:5560–5563 passes the descriptor list to the level loader.
The decoder output callback stores AL at GS:[ESI] at 1042:5179,
advances the destination and, on exhausting the length, loads the next
destination and length at 1042:5193–51B7 (EXE offset = IP + 620h).

| IM-015H image | Frame list node (GS offset) | Dword at node +0Ch | Instance (GS offset) | First-stream decoded offset |
|---:|---:|---:|---:|---:|
| 246 | 13210h | E05h | 5FDD3h | 2AA1Dh |
| 245 | 13220h | E27h | 5FDF5h | 2AA3Fh |
| 13 | 131F0h | 871h | 5F83Fh | 2A489h |
| 15 | 13200h | 893h | 5F861h | 2A4ABh |

**Reproduction.** Expand the first 31418h bytes with
`tools/verify_re006.py`'s `decode_prefix`. In the private IM-015H
`after.gs` snapshot, follow GS:1462Eh and the first three +6 links.
Add each node's +0Ch dword to 5EFCEh for memory or 29C18h for decoded
data. All four 22h-byte windows match byte for byte and each occurs once
in the decoded prefix. Image numbers follow the DOS draw order. The
window size is the observed spacing within each pair. The complete
record layout and the construction of the frame list remain unresolved.

## IM-016B — Level 000 instance records

**Confirmed boundaries.** In the first decoded stream the second list
occupies [2A401h, 2C8EDh), mapped to GS:[5F7B7h, 61CA3h).
N_NORM.DRV 0000:2861–2874 reads the count (u16 at GS:5EFC0h, 278)
and start (u32 at GS:5EFBCh, 7E9h relative to GS:5EFCEh).
At 29A3–29A8 the loop advances 22h bytes and decrements CX.
7E9h + 278 × 22h = 2CD5h, the next list's offset at GS:5EFC2h.
The preceding list uses a separate nine-byte stride (2858h).
At 28EFh the renderer assigns frame-node type 4 to accepted instances
of this second list and at 2993h saves their relative offset.

| Record offset (hex) | Bytes | Renderer use in N_NORM.DRV unless qualified (segment 0000, IP equals file offset) |
|---|---:|---|
| 00, 04 | 4 each | Little-endian world X and Y in signed 16.16. 28F5–292C projects them relative to the camera. 2895–289F reads the integer cell bytes at +02 and +06. |
| 08 | 1 | Image-selection family, multiplied by eight at 2EAB–2EB2. |
| 09–0A | 2 | Unknown. |
| 0B | 1 | Additional group offset for directional selector 328Dh. |
| 0C | 1 | Unsigned infrared translation selector. I_NORM.DRV 2B28h loads the entire byte into BH. [IM-027A evidence](../systems/normal-renderer.md#im-027a--infrared-rendering) |
| 0D | 2 | Little-endian base sprite index (3282h, 32AEh). |
| 0F | 1 | Selector within family when bit 3 is clear (2EB6–2EC2). Otherwise the family alone selects the routine. |
| 10 | 1 | Bit 1 enables the draw-list filter on the low three bits of +0F (2878–2891). I_NORM.DRV omits this filter at 2521–2538. |
| 11 | 1 | Image offset for selector 31BCh, group for directional selectors 3266h and 328Dh. |
| 12 | 1 | Facing offset subtracted from the rounded camera sector, modulo eight (3270–327E, 329C–32AA). |
| 13 | 1 | Values 80h–FEh set renderer byte CS:31BBh (2E8F–2EA5). Broader meaning unresolved. |
| 14–21 | 14 | Unknown. Field boundaries within unknown spans are unresolved. |

**Reproduction and classification.** Slice the IM-016A decoded prefix
at the bounds above. At stride 22h, +08 is zero for 17 entries and one
for 261. All 278 have +0F zero on disk. Via the table at 319Fh these
select 31BCh (base plus +11, independent of heading) and 3266h
(directional) respectively. This distinguishes drawing modes. A field
classifying static world objects independently of rendering is unconfirmed.

For the actual IM-015H draw, use the private **sample.gs** captured at
2ECEh. The IM-016A byte comparisons used **after.gs**, whose four records
retain their stored values. In sample.gs the zero-based ordinals
46, 47, 4 and 5 all have +08=1, +0F=2, selecting 328Dh. Their live
X,Y match the four IM-015H coordinates in draw order. At heading 0400h,
+0B=1 and +11=0 select group one. The base indices are 232, 232, 0, 0
and live facing offsets are 4, 5, 5, 3. Adding eight and
((2 − facing) & 7) gives **246, 245, 13, 15**, exactly the DOS draws.

## IM-016E.1 — Player collision with level instances

**Confirmed registration rule.** WOE.EXE 1042:57FC–5845 walks the
IM-016B list in file order at stride 22h. It registers a record when
(byte[+0Fh] & 7) < 4. At 581F–5837 the integer cell bytes at +02h
and +06h form the index x + 256y. The low and high bytes of the
record offset relative to GS:5EFCEh go to GS:2EB6Ah and GS:2EBEAh
at that index. Each cell holds one offset, so a later eligible record
in the same cell overwrites the earlier one. This loop only traverses
the 22h-byte list. The seven-byte IM-016B.1 placements acquire no
occupancy entry through it.

**Confirmed movement rule.** At 1042:39EF and 3A2B each axis probe
calls C8F0. The active condition at probe time is a current grid
reference other than FFFFh in the candidate's 3×3 neighbourhood.
C916–C95E reads live 16.16 X/Y at record +00h/+04h and vetoes the
axis when both centre differences are within ±6800h inclusive.
This gives an effective axis-aligned exclusion square of side
D000h (13/16 cell), identical for all referenced records. The probe
reads no sprite dimensions or state byte. Separate physical widths
for player and object cannot be derived from this comparison.

**DOS capture check (level 000).** Rebuild the grid using the rule above
and compare every cell of the 128×128 grid against the split bytes in
IM-015H after.gs and sample.gs. Both contain exactly 278 occupied cells
and every offset matches. In after.gs all 278 low-three-bit states are
zero. In sample.gs 248 are zero and 30 are two. This verifies occupancy
in both snapshots. Player contact trajectories remain unverified.
The reference EXE hash and file offset mapping are given under IM-013E.1.

## IM-016B.1 — Cell-centred object sprites

**Confirmed selection rule for the normal renderer.** List membership
selects a dedicated cell-centred sprite path. At N_NORM.DRV 0000:0C91
and 0C99 the driver reads GS:5EFC6h (u16 count, 721) and GS:5EFC2h
(u32 start, 2CD5h relative to GS:5EFCEh). The seven-byte records
occupy decoded offsets [2C8EDh, 2DCA4h). The driver projects the centre
of cell (byte +0, byte +1) at 0CC6–0CFA and advances by seven at 0D90.
It tests the visible-cell byte at 0CB2 and depth at 0D0E. Accepted
entries receive frame-node type 1 at 0CC0. The dispatch word at 29D3h
selects 29DFh, which draws bank image u16[+4] + u8[+6] at 2A11–2A33.
Thus 721 counts placements before frame visibility tests. The evidence
establishes their rendering class. A decorative-only subdivision by
gameplay purpose remains unresolved.

The adjacent 278 records all traverse 2861–29A8 and produce type 4
when visible, including the 17 with +08 zero and the four IM-015H
references. The 17/261 split selects image routines within type 4.
Reproduce the two list counts by reading consecutive little-endian
(u32 offset, u16 count) pairs at decoded 29C06h and 29C0Ch. For the
cell-centred list, 2CD5h + 721 × 7 equals the following offset 408Ch.

### Cell animation

Confirmed on WOE.EXE SHA-256
`bf7993043dc648024656950845a52249875bd91f72def9b8eb3fbc4c4171b3d8`.
Addresses below use CS 0866h in the probe, 1042h in Ghidra and file
offset IP + 0620h. Driver addresses are relative to the loaded driver.

| Byte | Meaning in the cell pass |
|---|---|
| +0, +1 | Unsigned cell X, Y. Draw at the centre. |
| +2 | For animated entries, 0 or 1 selects cyclic advance, 2 or 3 selects random frames. Other distinctions between these values remain unresolved. |
| +3 | 0 or 1 disables advance. Otherwise cycle length or number of high random bits. |
| +4, +5 | Little-endian local image base. The [006 script](../systems/scenario-interaction.md) can write this word at 7DBFh without resetting the phase. |
| +6 | Unsigned image offset. Use the stored value on load, including nonzero offsets in fixed entries. |

The N_NORM reader at 0C91h/0C99h and the D888h update use the same
descriptor. GS:5EFC2 holds an offset relative to GS:5EFCE, GS:5EFC6
the word count. In 000 the decoded list starts at 2C8EDh. Normal
2A11–2A33 and infrared 26B4–26D9 both add +6 to +4. The
[translation row](../systems/normal-renderer.md) differs.

1585h calls D860h before the live/demo split at 1588h. 2D6Bh adds CL
to the byte at GS:14633, also in demo playback via 16DDh. A later
D860h with at least 3Ch advances GS:14632 modulo four and clears
GS:14633, discarding excess. At the [nominal PIT rate](../systems/player-motion.md)
60 ticks take 60 × 4659 / 1193182 seconds, approximately 234.28 ms.
The pass samples a threshold, so the interval can exceed 60 ticks.

D888–D8DC visits **every** seven-byte record in file order before
items (D8DE) and actors (D903). D8A4 skips +3 ≤ 1. D8B4 increments
+6 and resets it to zero on reaching +3. The other branch, D8C6,
calls 2D44h once and stores AL shifted right by 8 − byte[+3].
The gameplay cursor at GS:2575E advances modulo 1024 before reading
GS:2535E + cursor. Repeated results are valid. The clock is shared,
each placement retains its own phase. No visibility, distance or
event test occurs in this loop. Fixed offsets do not imply fixed bases.

To reproduce in DOSBox-X, stop at 14B9h after loading 000 with cursor
zero. Read count × 7 bytes. Call 2D6Bh with CL = 59, 1, then ten
increments of 60, sampling D860h and the same table after each call.
Load 002 via 1453h preserving cursor 66 and repeat with twenty increments
of 60. The 36 snapshots end at cursor 738. For the separate display
probe use 14EFh to 155Ah and read the four VGA planes at offset 808h
of the segment in GS:16A58 (256 bytes per row per plane, 64 used).
The [native comparison](../integration/modern-001.md#woe-modern-001g)
specifies the poses, initial random position and limits of this test.
