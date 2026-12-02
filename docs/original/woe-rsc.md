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

## RSC-006 — Candidate level resources

Status: HYPOTHESIS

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

These are candidates for the original level data.

Neither their purpose nor internal geometry has been confirmed.

Verify through payload analysis and executable loading routines.

## RSC-007 — SMP resources

Status: UNRESOLVED

The archive contains 124 SMP entries.

They are candidates for digital audio samples.

GE.SMP and GF.SMP both contain the internal identifier G0.SMP
near the beginning of their payloads.

The header layout, sample encoding, frequency and playback
semantics remain unknown.

## RSC-008 — SPC and other proprietary resources

Status: UNRESOLVED

The archive contains 100 SPC entries.

Their purpose and encoding remain unverified.

Additional observations:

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

## RE-001 — Original directory loader

**Confirmed by static analysis of the reference WOE.EXE and comparison with
the reference WOE.RSC** (SHA-256 values in [the inventory](file-inventory.md)).
The normal startup path reads the directory inline inside the entry function.
It builds a smaller, name-sorted index for later lookup. References below
use the persistent Ghidra project and the mapping documented in
[EXE-003](executable.md#exe-003--persistent-analysis-baseline-confirmed).

### Code locations and calling conventions

All rows use Ghidra segment `1042`, DOS module-relative segment `0042`
and the same IP in both. The EXE file offset is `0x620 + IP`. Registers
below describe observed inputs and outputs, without implying a compiler ABI.

| IP | EXE offset | Role and evidence |
|---|---|---|
| 0047 | 00667 | Program entry. Initializes DS and FS from a relocated segment word. |
| 00E0 | 00700 | Inline startup block. Loads DX from DS:[1DCA] and calls 5070. |
| 5070 | 05690 | Open existing file. DS:DX is the ASCIIZ path. INT 21h with AX=3D02h requests read/write access. On success transfers AX to BX and returns. On carry restores the path into ES:DI and jumps to the error path at 5020 with SI=0. |
| 00E7–0120 | 00707–00740 | Stores BX, reads the count, then reads each entry through inline DOS calls. |
| 0121–0160 | 00741–00780 | Sorts compact records in place. Calls 58DC and swaps adjacent records when AL=2. |
| 58DC | 05EFC | Compares unsigned bytes from ES:DI and FS:SI through a difference or NUL. Returns AL=0 for equal, 1 for the first string greater, 2 for the first smaller. Uses BX as byte index. |
| 5846 | 05E66 | Searches the sorted index by name (AX:DI). Uses the word displacement table, calls 58DC, and, on match, saves the record pointer and seeks the archive handle to its absolute offset with INT 21h AX=4200h, CX:DX=high:low. |
| 58A4 | 05EC4 | Reads from the selected resource into AX:DX (segment:offset), with requested length in CX. Subtracts the software cursor from the record length, limits the request to the remaining bytes, advances the cursor by the requested DOS transfer, and issues INT 21h AH=3Fh. Returns AX=0 on the already-exhausted path. |

The persistent program uses the function symbols `dosOpenReadWriteOrError`
(5070), `rscFindAndSeek` (5846), `rscReadLimited` (58A4) and
`compareNamesEsDiFsSi` (58DC). Startup labels `rscOpenAndLoadDirectory`,
`rscReadDirectoryRecord` and `rscSortDirectory` mark blocks within
`entry`. The data type `/WrathOfEarth/RscDirectoryRecord` describes the
21-byte memory layout. Comments at the DOS calls record the overwritten field.

### Path and working memory

DS and FS initially address DOS module-relative segment `0F7C` (Ghidra
`1F7C`). For the locations below, add the listed offset to EXE file offset
`0xF9C0` to locate the initial bytes. Memory modified at runtime can differ.

| Offset | Initial file offset | Meaning |
|---|---|---|
| 004C | 0FA0C | Initial zero byte. When nonzero at entry, startup replaces the first character at 1DBF and selects the full path. The source of such an override remains unresolved. |
| 1DBF / 1DC2 | 1177F / 11782 | ASCIIZ literal `d:\woe.rsc` and its substring `woe.rsc`. |
| 1DCA | 1178A | Near pointer initialized to 1DC2. The normal open uses the relative filename. The conditional assignment at 1042:0067 selects 1DBF. |
| 2DFC | 127BC | 320 consecutive little-endian words equal to 21 times the zero-based index. The lookup converts a word-table displacement into a compact-record displacement. |
| 307C | 12A3C | Start of writable directory records. For the reference count of 309 the exclusive end is 49D5, occupying 6489 bytes. |
| 4B5A / 4B5C | 1451A / 1451C | Resource count and DOS archive handle, one word each. |
| 4B5E / 4B62 | 1451E / 14522 | Software read cursor (dword relative to the selected resource) and near pointer to the selected compact record (word). |

### From disk to the searchable index

1. After open, BX remains the handle. DOS reads two bytes into DS:4B5A.
   The CPU loads that little-endian word into CX as the iteration count
   (309, bytes `35 01` in the reference archive).
2. At 1042:00FE the loop saves CX and DX. The three AH=3Fh calls read
   sequentially from the same file handle. DOS advances the file position.
   Only the destination changes, as shown below.
3. The loop restores DX and CX, adds 21 to DX, and uses the 16-bit LOOP
   instruction. The zero-count case would enter the body and underflow CX. For this archive it consumes 7725 entry bytes after the
   count, ending at RSC offset 0x1E2F, the first payload.
4. The sort compares the names at offsets +8 in adjacent compact records.
   An unsigned comparison in ascending order determines whether to swap
   all 21 bytes. Lookup subsequently reads the offset and length from
   the same selected record.

| DOS read site (Ghidra) | Entry bytes on disk | Destination in record | Result |
|---|---|---|---|
| 1042:0105 | +0..3 (4 bytes) | +0..3 | Length retained as a little-endian dword. |
| 1042:010F | +4..7 (4 bytes) | +4..7 | Temporary copy of the metadata field. |
| 1042:0116 | +8..24 (17 bytes) | +4..20 | Absolute offset replaces the temporary dword. The 13-byte name follows at +8. |

**Rejected for this loader:** a persistent 25-byte in-memory copy, or
retention of the second dword in the compact index. The possible packed
date/time interpretation in RSC-003 remains a hypothesis. This code consumes
its bytes without testing them. The 320 displacement words establish an
observed table length. The loader shows no comparison against a maximum count. For a count of one the sort starts with CX=0 after DEC
and still enters its first pass.

### Reproduction and limits

Open the existing project read-only, navigate to the IPs above, and follow
the conditional path assignment, CALL, four INT instructions (including
the count read), pointer increment, LOOP, and compare/swap. At 1042:587E
follow the selected record into the DOS seek. At 1042:58A4 follow its
length into the transfer limit. Check the original file arithmetic independently
from the repository root:

```python
from pathlib import Path
import struct

exe = Path("original/WOE.EXE").read_bytes()
rsc = Path("original/WOE.RSC").read_bytes()
count, = struct.unpack_from("<H", rsc)
assert count == 309
assert struct.unpack_from("<320H", exe, 0x127BC) == tuple(21*i for i in range(320))
records = []
for i in range(count):
    start = 2 + i * 25
    record = rsc[start:start+4] + rsc[start+8:start+25]
    length, offset, name = struct.unpack("<II13s", record)
    records.append((name.split(b"\0")[0], length, offset))
assert records[0] == (b"B0", 8229, 0x1E2F)
assert sorted(records)[0][0] == b"00.DAT"
assert sorted(records)[-1][0] == b"ZZ.SMP"
```

Independent review checked the instruction bytes, directory against the local
manifest, and the sort for all 309 records. RE-003 below correlates the open mode and directory requests with a DOS run.
The DOS return values and post-sort memory still require a debugger capture.
The inline reads do not branch on carry or compare AX with CX. On a
lookup match, the seek at 1042:5896 is followed by cursor reset and CLC
without first testing DOS carry. The bounded reader advances the cursor
before DOS reports the actual byte count. Small or
malformed counts and short reads are outside the verified reference case.

## RE-002 — Name lookup, selected stream and first consumers

### Static evidence and register contract

Use the RE-001 executable, segment conventions and memory map above. Code IPs
in this section use Ghidra CS 1042, DOS module-relative CS 0042, and EXE
offset `0x620 + IP`. FS is the program data segment. Both resource routines
use near CALL/RET and register arguments.

**Search (5846, EXE 05E66).** AX:DI supplies a NUL-terminated key. The entry
copies AX to ES. At 584F–585F an even byte displacement indexes the word
table at FS:2DFC. The resulting displacement plus 3084 points to the
candidate name. Comparison at 58DC is unsigned, bytewise, case-sensitive
and terminates at the first difference or equal NUL. The comparison destroys
AX and BX. AL returns 0 (equal), 1 (key greater), or 2 (key smaller).

```text
low = 0                          ; DX
high = word FS:[4B5A]            ; CX, initially the resource count
repeat:
    sum = (low + high) modulo 65536
    mid = sum >> 1
    SI = 3084h + word FS:[2DFCh + (sum AND FFFEh)]
    compare ES:DI with FS:SI
    equal: break
    greater: low = mid
    smaller: high = mid
```

At 5870 and 587A both branches jump back to 584F. Neither advances past
the midpoint or tests for unchanged bounds. **Rejected:** an unsuccessful
comparison eventually reaches the STC/RET at 587C. For the reference sorted
index, an absent key repeats the same bounds; the routine does not return
to the caller's carry test. No global selection change takes place in that
loop. The reference manifest reproduces 309 hits in 1–9 comparisons and
repeated bounds for 310 absent keys covering the gaps and both extremes.

On a hit, 587E subtracts eight from SI, stores the near record pointer at
FS:4B62, and issues AX=4200h with BX=archive handle and CX:DX=absolute offset.
5898 clears the dword cursor FS:4B5E, then 58A2 clears carry regardless of
the seek result. DI and DS are preserved, ES is the input segment and SI
points at the selected record. AX/BX/CX/DX are working or DOS result
registers. AX is not a Boolean return value. The caller can observe CF=0
even if DOS failed to position the handle.

**Read (58A4, EXE 05EC4).** AX:DX is the destination and CX the maximum
byte count. DS is saved, set to AX for DOS, and restored on both returns.
SI becomes FS:[4B62]. EAX receives `(record.length - cursor) modulo 2³²`;
there is no independently stored remaining-length field.

| Path | State and register effects |
|---|---|
| Remaining = 0, 58D8 | Returns AX=0, CF=0 without DOS. Cursor, BX and ECX stay unchanged. |
| Remaining > 0, 58B8–58D7 | Zero-extends the low 16 bits of ECX, clamps ECX to the unsigned remaining length, and increments the dword cursor by ECX **before** INT 21h/AH=3Fh. BX receives the shared archive handle. Returns DOS AX and CF unchanged by POP DS/RET. |
| Short transfer or DOS error | The cursor retains the clamped request, even when AX reports fewer bytes or CF indicates error. Software position and physical file position can diverge. |

A zero-byte request with positive remaining length still reaches DOS.
Reselecting any matching name resets the single shared cursor. ES and DI
are untouched by the reader's instructions. EAX, ECX, BX, SI and flags are
path-dependent working/results; DX supplies the buffer offset.

### Startup requests and cross-references

**First selection on the normal startup path.** At 0173 SI=0; 0176 calls
0BDC (EXE 011FC, Ghidra symbol `loadDriverByNameTableOffset`). This helper takes a *byte displacement* in SI, loads DI
from FS:[1CC8+SI] and sets AX to the relocated data segment. Entry zero
contains 1C9B, pointing to `N_SETUP.DRV`. 0BE4 calls 5846. 0BF9 calls 58A4
with CX=FFFFh and destination FS:[1C8E]:0000 (segment value loaded into AX).
The expected DOS request is 63872 bytes. At 0179 SI is cleared and 017B
makes a far call through FS:[1C8C], initially offset zero in that same
destination segment (SS + 0300h modulo 65536, set at EXE 006E5). This establishes transfer of control to the loaded
bytes. Activity inside the driver and its return are outside the verified
call sequence. 0A45 is another call to 0BDC on a later path, not evidence
for a second immediate selection.

**After the far call returns**, 03AD–03C5 dispatches on the byte GS:[B27C].
Value 1 reaches the SND.BIN lookup; zero jumps to 0428, and values above
one reach 0422 and fall through to 0428. The 042F lookup uses the name
buffer initialized to `999`. That consumer at 043D calls 53FA with BX
inherited from the lookup and SI=27BC. It does not immediately call 58A4.
At 0440–0448 GS:[9928] controls entry to the optional 0C00 chain; the first
pair below follows its direct calls in the EXE. The resource names describe
static call paths. RE-003 below records the order observed in one DOS session.

| Manifest name | ID | RSC offset | Size | Consumer and request when reached |
|---|---:|---:|---:|---|
| N_SETUP.DRV | 308 | 0x108534C | 63872 | 0BE4 / 0BF9, maximum 65535, clamped to 63872. |
| SND.BIN | 189 | 0x745DB3 | 9548 | 03CD / 03E2, maximum 0x4200, clamped to 9548, destination GS:[B25C]:0000. |
| 999 | 185 | 0x713CA9 | 153530 | 042F / 043D, separate handle consumer as above. |
| A0.SND | 128 | 0x5A54C0 | 540 | 0C00 passes AX=3041h; 4AFC stores it at FS:0053 before the existing .SND suffix; 4B0E selects, 4B25 calls B9BA, B9CC requests 0xC000. |
| A0 | 307 | 0xFF166D | 605407 | Same prefix stored at FS:4D32; 4B3E calls B9A0, B9AB selects and B9CC reads in chunks up to 0xC000. |
| WO | 4 | 0x9C9B | 14036 | 049E / 04B2, maximum 0x4000 to 9A00:0000. |
| WC | 3 | 0x7EC8 | 7635 | 04C3 / 04D7, maximum 0x4000 to 9600:0000. |

**Near-call cross-reference inventory in the main code segment** (IPs).
Scanning CODE_1 for E8 rel16 found 23 candidates for 5846 and 20 for 58A4.
The persistent Ghidra listing already recognizes 16 and 13 as CALL
instructions respectively. Other byte matches require a separate
instruction-boundary and reachability check before assigning a caller.
The unlisted candidates are 03CD, 7134, 71EE, 7A70, 8697, 8AF5, 8B09
for lookup and 03E2, 7149, 7203, 722D, 7257, 7A84, 8B30 for read. Of
these, the 03CD/03E2 pair is independently supported by the branch table
and disassembly from its target 03C6. Reproduce with the signed rel16 target
`(site + 3 + displacement) & 0xFFFF` at E8 instructions. Indirect calls
and code executed from resources are outside this inventory.

| Target | CALL IPs |
|---|---|
| 5846 | 03CD, 042F, 049E, 04C3, 06B8, 06DD, 07BF, 096A, 098F, 0BE4, 0CBB, 0DC3, 4B0E, 4D4E, 5555, 56CF, 7134, 71EE, 7A70, 8697, 8AF5, 8B09, B9AB |
| 58A4 | 03E2, 04B2, 04D7, 06CC, 06F1, 07D3, 097E, 09A3, 0BF9, 0CD0, 0D21, 0DD7, 56E4, 7149, 7203, 722D, 7257, 7A84, 8B30, B9CC |

Run `python3 tools/verify_re002.py` from the repository root to reproduce
the model and compare the seven selected byte ranges directly with the
existing private manifest SHA-256 values. The model stops when a bound pair
repeats so the reproduction terminates. The executable contains no such
guard. In the physical name field for 999, nonzero bytes follow the first
NUL. The comparison uses only the terminated name. Independent review used the original instructions and manifest.

## RE-003 — DOS startup trace

**Confirmed for this capture.** DOSBox-X 2026.12.01 logged 9,624 lines in
`research/dosbox/traces/startup.log` (SHA-256
`104df9156d09c7f69ef626efc6818ae3ce6647c06d5cf430a91bdbe42ff22480`).
The reference executable and archive are identified in the [file inventory](file-inventory.md).
Line numbers below refer to this capture. The prepared configuration starts
the isolated game with EMS disabled. In this environment the startup test
with EMS enabled failed, and detailed INT 21h/file logging required `-debug`.

Lines 3308–3311 show AH=3Dh/AL=2, an open request for `woe.rsc`, and
a two-byte read request. Lines 3313–5165 contain exactly 309 consecutive
4/4/17-byte triplets in the archive read stream. Together these requests
cover the 7,727-byte header and directory predicted by RE-001. The triplet
count is measured independently of the count word on disk.

Each subsequent archive seek used origin 0. Joining its offset against the
private extraction manifest gives the following order. Requested byte counts
between seeks sum to the manifest size in all five cases.

| Seek–last read lines | Manifest ID and name | Absolute offset | Read requests (bytes) | Total requested |
|---|---|---:|---|---:|
| 5167–5169 | 308 · N_SETUP.DRV | 0x108534C | 63872 | 63872 |
| 8575–8577 | 189 · SND.BIN | 0x745DB3 | 9548 | 9548 |
| 8579–8797 | 185 · 999 | 0x713CA9 | 4 × 32768 + 22458 | 153530 |
| 8913–8915 | 128 · A0.SND | 0x5A54C0 | 540 | 540 |
| 8917–8961 | 307 · A0 | 0xFF166D | 12 × 49152 + 15583 | 605407 |

The first payload request confirms RE-002's predicted setup-driver offset
and clamped length. The conditional sound request and the chunked A0 path
also occurred in this run. The separate 999 consumer issued 32 KiB requests
followed by its remainder. WO and WC were outside this capture's observed
archive selections.

Between the setup read and the SND.BIN seek, the log records an open request
for `emmxxxx0` (5171), video mode 13h (5172), and
[WOE.CFG activity](file-inventory.md#configuration-observations). No further
archive seek or read appears in that interval.
Attribution of these operations to the driver is an inference from RE-002's
far call at CS:017B. The trace lacks instruction addresses at those events,
driver entry/return, DOS return AX/CF, the handle in BX, buffer contents,
and sorted directory memory. It establishes I/O order and request lengths.
The runtime branch byte GS:[B27C] remains unobserved.

**Reproduction.** From the repository root, run
`python3 research/dosbox/analyze.py` against the saved trace and
`python3 tools/verify_re002.py` for the static lookup and byte-range checks.
Use `python3 research/dosbox/launch.py` for a fresh isolated capture.
The archival trace must retain the hash above.

**Next investigation.** Validate interactive breakpoints using the relocated
code segment. Capture the far target at CS:017B and its return, the caller
of the CFG open, and GS:[B27C] at dispatch. Record BX and AX/CF around
INT 21h and compare the setup destination bytes with the manifest.
