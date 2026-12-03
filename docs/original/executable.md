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

RE-004 identifies the external DRV interface and its setup module. See the [host loader](driver-loader.md) and [driver payloads](driver-payloads.md).

## Initial investigation targets

- Program entry point.
- DOS memory allocation.
- File opening, seeking and reading.
- WOE.RSC directory loading.
- WOE.LIB access routines.
- Resource driver loading.
- Rendering initialization.
- Game update and scripting routines.

The host loader document records the identified driver functions and their callers.
