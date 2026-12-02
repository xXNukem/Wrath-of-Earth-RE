# WOE.EXE — Original DOS Executable

## EXE-001 — MZ executable header

Status: CONFIRMED

The reference WOE.EXE contains a standard DOS MZ header.

All numeric header fields are little-endian.

| Offset | Field | Value |
|---|---|---|
| 0x00 | Signature | MZ |
| 0x02 | Bytes in last page | 96 |
| 0x04 | Number of pages | 170 |
| 0x06 | Relocation count | 17 |
| 0x08 | Header paragraphs | 32 |
| 0x0A | Minimum allocation paragraphs | 0x6211 |
| 0x0C | Maximum allocation paragraphs | 0xFFFF |
| 0x0E | Initial SS | 0x1506 |
| 0x10 | Initial SP | 0x2FFE |
| 0x12 | Checksum | 0x0000 |
| 0x14 | Initial IP | 0x0047 |
| 0x16 | Initial CS | 0x0042 |
| 0x18 | Relocation table offset | 0x001E |
| 0x1A | Overlay number | 0 |

Derived values:

- Header size: 512 bytes.
- Declared executable size: 86624 bytes.
- Minimum additional memory: 401680 bytes.
- Initial relative entry point: 0042:0047.
- Entry point file offset: 0x667.

The actual runtime segment addresses depend on the DOS load segment.

Entry point calculation:

    header_size + initial_cs * 16 + initial_ip
    = 0x200 + 0x420 + 0x47
    = 0x667

Evidence:

    xxd -l 256 original/WOE.EXE
    file original/WOE.EXE

See file-inventory.md for the reference executable hash.

## EXE-002 — Executable organization

Status: UNRESOLVED

The MZ header alone does not establish whether the executable
contains compressed, dynamically generated or self-modifying code.

The purpose of embedded and external executable modules remains
unknown.

## Initial investigation targets

- Program entry point.
- DOS memory allocation.
- File opening, seeking and reading.
- WOE.RSC directory loading.
- WOE.LIB access routines.
- Resource driver loading.
- Rendering initialization.
- Game update and scripting routines.



## EXE-003 — Persistent analysis baseline (confirmed)

Ghidra 12.2 with Homebrew OpenJDK 25.0.5.1 opened /WOE.EXE in the existing
WrathOfEarth project using run-headless.sh with -readOnly -noanalysis.
Imported SHA-256 matches the inventory. Loader: Old-style DOS Executable (MZ).
Language/compiler: x86:LE:16:Real Mode:default. Reported image base: 0000:0000.
The loader places module byte zero at 1000:0000. Entry: 1042:0047 (EXE-001).
For initialized module bytes, subtract linear 0x10000 and add the 0x200-byte
header to map a Ghidra linear address to a file offset. In-memory segment
words may include MZ relocations.

| Block | First | Last (inclusive) |
|---|---|---|
| CODE_0 | 1000:0000 | 1000:041f |
| CODE_1 | 1042:0000 | 1042:f39f |
| CODE_2 | 1f7c:0000 | 1f7c:589f |
| DATA | 1f7c:58a0 | 8000:716f |
| HEADER | HEADER::00000000 | HEADER::000001ff |

126 functions were recognized at audit time. The import log records decompiler
warnings including at the entry point. Query the program's memory blocks,
external entry points and function manager in read-only mode to reproduce.

## RE-001 — Startup archive access

The entry routine opens WOE.RSC at 1042:00E0, then loads and sorts its
directory inline. See [RE-001 in the RSC reference](woe-rsc.md#re-001--original-directory-loader)
for the function and address table, path selection, DOS services, memory
layouts, validation procedure and open questions.
