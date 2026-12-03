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

GEXTREMIS_ENHANCED_GORE=1 ./build/debug/EXTREMIS-RE "/Users/kurlos/Desktop/In_Extremis/GAME.LAB"E.SMP and GF.SMP both contain the internal identifier G0.SMP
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
