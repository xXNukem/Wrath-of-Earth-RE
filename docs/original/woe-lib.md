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

The [RE-003 startup capture](woe-rsc.md#re-003--dos-startup-trace) contains
no named WOE.LIB operation. Its first use in later gameplay remains unresolved.

## Unresolved questions

- Does the file use fixed-size banks?
- Does it contain textures, maps, graphics or executable data?
- Is there an internal or external directory?
- How does WOE.EXE address and load its contents?
- Are resources shared between WOE.LIB and WOE.RSC?
- Are payloads compressed or stored in a directly usable layout?

Executable access routines must guide further interpretation.

No definitive resource parser has been implemented.
