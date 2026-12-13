# WOE.LIB — Original Library File

## LIB-001 — Possible fixed-size bank organization

Status: HYPOTHESIS

Reference file size:

    5570560 bytes
    0x550000 bytes
    85 * 65536 bytes

The exact multiple of 64 KiB suggests a possible bank-oriented
storage organization.

This is not sufficient evidence to establish actual bank semantics.

## LIB-002 — Initial zero-filled region

Status: CONFIRMED

The first nonzero byte occurs at offset 0x1000.

The initial 4096 bytes are zero-filled.

An initial analysis divided the entire file into 64 KiB ranges
and counted nonzero bytes.

Some ranges contained no zero bytes. Others contained substantial
zero-filled regions.

These observations establish byte distribution, not resource type
or compression format.

## LIB-003 — Level-supplied block references

**Confirmed (RE-006).** At 1042:55C0–55C4 the host opens the path
referenced by DS:[4AF5] (initialized to the WOE.LIB path, FS:4AEA).
Starting at 55C9 it examines 256 little-endian dwords at GS:1825E.
This is offset 1800h of the second decoded level block, or 29800h from
the start of the decoded stream. FFFFFFFFh skips a slot. For each
other value, 55E3–55F4 seeks to that absolute byte offset using DOS
AX=4200h and requests 1000h bytes. The copy loop places the result at
GS:135D1Eh + slot × 1000h. Across the twelve levels, 64–256 slots per
level reference aligned, in-range library blocks. LIB-004 identifies how the normal view samples them. Reproduce the reference checks
with `python3 tools/verify_re006.py`.

## Reproduction

    python3 - <<'PY'
    from pathlib import Path
    data = Path("original/WOE.LIB").read_bytes()
    print("Size:", len(data), hex(len(data)))
    print("First nonzero:", hex(next(i for i, b in enumerate(data) if b)))
    for offset in range(0, len(data), 65536):
        block = data[offset:offset + 65536]
        print(hex(offset), sum(b != 0 for b in block))
    PY

## LIB-004 — Indexed surface textures (RE-005, library investigation)

**Confirmed.** The reference library is 1360 aligned 4096-byte blocks.
The level loader copies the selected blocks verbatim. The normal-view
driver samples them as 64 × 64 one-byte indices, with no in-block header,
padding, palette or decompression. Slot numbers are local to the level.
For slot s, the file base is the dword at decoded level offset 29800h + 4s;
the runtime base is GS:135D1Eh + 1000h × s.

| Surface | Appearance to slot | Pixel address within the block |
|---|---|---|
| Floor / ceiling | N_NORM.DRV 4850–48A5 loads A1 / A2. With bit 7 clear the byte is the slot. With bit 7 set, the driver ORs the selector with the current patched operand (0319 onward patches it from GS:14632). The resulting slot shifted left 12 supplies the sampling base. | 48B0–48BA packs the high six bits of DI, then the high six bits of SI: 64 × (DI >> 10) + (SI >> 10), using the 16-bit registers. 48BA and 48CB read one byte at that offset for the lower and upper plane. 48C2 maps the lower sample through a lookup; upper sample zero selects a backdrop at 48D8. |
| Wall | A3 selects a word in a level appearance table, with entries depending on crossing side and A4 path. For example, 5876–5889 uses GS:[17264h + 8 × A3] for one side of the A4=3 path. 57CE–57EF instead uses GS:[16A64h + 8 × (4 × A3 + phase)] on the corresponding A4=1 path. The resulting word selects the slot. | 5889–58A0 adds a column offset (DI >> 4) & FC0h to the slot base; the opposite side can reverse the column at 5934 onward. The column routine emitted by WOE.EXE 1042:653E samples the 64 consecutive bytes on either side of the midpoint (source offsets 31−i and 32+i). Wall address = 64 × column + row, one byte per texel. |

**Level 000 check.** Cell (0,0) has A4=3 and A3=3. The word at
decoded offset 28000h + 806h + 8 × 3 is CEh for the side above.
Reference CEh points to LIB CC000h. Of the 256 slots, 254 have
references; 67h and C1h are absent. A reference records a loaded block.
It does not establish that every slot appears in one view.

**Reproduction.** Run `python3 research/levels/lib_samples.py 000`.
The private sheet `research/levels/level-000-lib-samples.png` is ordered
by slot and labelled with absolute file offsets. It shows wall-column
orientation, with increasing column to the right and row down. For a
floor/ceiling view with SI increasing right and DI down, the same raw
bytes form ordinary 64-byte rows. Grey intensity in the sheet equals the
stored byte. LIB-005 gives the normal-view palette. Hashes of both reference files are checked before drawing.

## LIB-005 — Normal-view VGA palette and index translation (RE-007)

**Confirmed by static analysis.** Level initialization at 1042:47BC
calls 56C0. This sets the name to H4.PCX and reads entry 177 of the
reference RSC (offset 65B976h). The PCX pixel stream ends at local
8B25h after 320 × 240 pixels. Marker 0Ch precedes 256 RGB triples
at RSC 66449Ch. At 57C1 the host forces entry 0 black, shifts each
component right twice and stores 768 DAC bytes at GS:36C06.

At 47BF–47C9 the host applies a second source for entries 1–15.
Routine 3594 selects a ramp through FS:[1DCE + selector], scales its
45 components and writes GS:36C09 onward. Fresh defaults are percentage
100 and byte displacement 2 (FS:1DCC–1DCD). The selected pointer is
1E03h (EXE 117C3h); GS:14636 has low seven bits zero on this path,
so the shift leaves the percentage intact. Entry 1 in the resulting
palette is DAC (63,63,0); reading the PCX alone would give (0,63,0).

After the normal-view far call at 1555, the pending fade at 1574–157D
passes this target to 3B78. It reads the current DAC at 3C6C, uploads
intermediate buffers at 3C44, and finishes at 3C54 by writing index zero
to port 3C8h followed by the 768 RGB components to 3C9h. The target
palette and an arbitrary frame can differ: the host also writes selected
DAC entries during play (e.g. 18BE and 2C9A).

**Shading.** In N_NORM.DRV, 4869–4878 selects a translation-table
base for a floor/ceiling sample using cell-related data and a row-dependent
operand. At 48BA–48C6 the floor texel supplies the low address byte;
the table byte becomes the displayed index. The ceiling follows this
path at 48E3 for nonzero samples; zero uses the backdrop. For a wall,
58D8–58EB combines a cell-related byte with a bucket indexed by projected
scale, then saves a translation base at hit +0Eh. 0A21 passes it in BX
to the generated column routine (host 653E), which translates nonzero
samples. Thus one RGB palette suffices for base texels; reproducing the
lit scene also requires the index tables and the current DAC state.

**IM-014B.1 — confirmed table source.** Startup in N_SETUP.DRV
(0000:F1DD–F1E9) calls 0000:F906 to copy 2000h bytes from DS:8623h
to GS:3000h byte by byte. The 32 rows of 256 output indices are embedded
at driver offsets 8623h–A622h (WOE.RSC offset 108D96Fh). To reproduce,
compare that slice with offsets 3000h–4FFFh in each private IM-011 dump
initial.gs, north79.gs and north25.gs. All 8192 bytes match. GS starts
at linear 100000h in these captures. IM-011 replaced only the first 16
rows with identity mappings. For example, input 20h maps to 20h, 21h
and 2Fh in rows 0, 1 and 15. The second bank at GS:4000h–4FFFh supplies the [infrared translations](../systems/normal-renderer.md#im-027a--infrared-rendering) confirmed in IM-027A.

**Reproduction.** Run `python3 research/levels/lib_samples.py 000 --normal-palette`.
The private `level-000-lib-samples-normal.png` beside the script shows all
254 referenced blocks at base indices. It expands each 6-bit channel to
PNG RGB8 by rounding 255 × component / 63. The resulting 768-byte RGB8
palette has SHA-256 `0971f79cb3ff44c20f76caca29a46f26682b4f5ccc6c0cacb1b68d6ead96d4db`.
