# RE-004 — Executable driver resources

## Inventory and addressing

**Confirmed.** The private RE-001 extraction manifest lists three DRV resources. The extracted bytes, manifest SHA-256 and corresponding range of the reference WOE.RSC agree for all three. The archive, executable and configuration are identified in the [reference inventory](file-inventory.md).

| ID | Name | Archive offset | Bytes | First instructions at offset zero |
|---:|---|---:|---:|---|
| 183 | N_NORM.DRV | 0x705F17 | 28933 | PUSH DX, PUSH BX, PUSH DS |
| 184 | I_NORM.DRV | 0x70D01C | 27789 | PUSH DX, PUSH BX, PUSH DS |
| 308 | N_SETUP.DRV | 0x108534C | 63872 | PUSH BP, MOV BP,SP, PUSH DS |

The host loads at offset zero and calls offset zero in that segment. Treat the first bytes as instructions in 16-bit real mode with 386 operand/address overrides. No MZ header precedes the entry. All addresses below are hexadecimal offsets from the first byte of the named resource. Add its archive offset to locate the original bytes. See the [host loader](driver-loader.md) for segment selection and call sites.

Both NORM entries set DS=DX, write 1 to byte [BX], restore the incoming DS, set EAX=00135D1E and call 02B0. The near call at 0012 selects 0C7E in N_NORM and 093E in I_NORM. The wrapper recovers the saved pointer, clears its flag, restores DS and executes RETF at 001E. Host CS:1555 supplies DX:BX = CS:647A. The saved DX and BX on the stack are consumed by the wrapper. Their values on return are not a register-preservation guarantee. Both targets build and draw the object list after the world pass. See [IM-027A](../systems/normal-renderer.md#im-027a--infrared-rendering) for their different visibility and translation rules.

## N_SETUP.DRV entry and host interface

**Confirmed by static control flow.** The wrapper at 0000 establishes BP, saves DS, sets DS=CS, calls the near word at [SI+0011], restores DS and BP and executes RETF 000C. SI is a byte displacement. Two demonstrated values are 0 (startup at EFD1) and 2 (shutdown at F66A). The word entries at 0011 and 0013 contain those offsets in little-endian order. The second host call reloads the resource and reserves 12 stack bytes for the same return convention.

The [host call paths](driver-loader.md#drv-002--host-call-paths-and-communication) identify the six stack words, including host CS and four code offsets. Startup calls the pointer at GS:9860 from F50B on the mouse-present path. It installs a temporary far pointer over its own bytes at F017 on the error path. These runtime writes are internal to the payload.

## Startup responsibilities

| Operation | Static evidence |
|---|---|
| EMS-device and memory gate | EFD1 opens the NUL-terminated name at 442D, `emmxxxx0`, via INT 21h/AX=3D02. CF clear goes directly to failure at F000. On open failure, reads CMOS indices 17h and 18h through ports 70h/71h into BX and requires unsigned BX ≥ 2592 KiB. Both rejection paths set SI=6 and jump far to host CS:5020. This is a device-name probe and a separate extended-memory check. |
| Video startup | F01E–F021 requests BIOS mode 13h. F023 onward clears 768 DAC components, programs VGA registers and clears memory at A000:0000. Mode 13h is the starting mode for subsequent register programming. |
| Extended-memory access | F081 onward briefly enables CR0.PE, loads GS selector 8 and clears PE. Its descriptor at 5363 has base 00100000h. Port 64h/60h commands include D1h/DFh for the keyboard-controller A20 path. Later 32-bit GS-relative accesses reach beyond 64 KiB. GS:B27C here addresses linear 10B27Ch with this descriptor cache. |
| Shared defaults and input | F0ED–F0FF clears the first ten byte destinations from the dword table at ED62. The first is B27C. Startup also initializes key mappings, copies embedded data to GS-relative buffers, and resets and configures the mouse through INT 33h beginning at F4B1. |
| Configuration input | F5AA–F5B6 opens the string at EC75 (`woe.cfg`) read/write. F88C assembles lines using one-byte DOS reads into ECF9. F5D6 onward matches length-prefixed option names through the word table at EDEE, ending with FFFF. F91E accumulates decimal digits. A parallel dword table at ED62 supplies each shared destination. F640 stores AL, and F64B also stores AH at the next byte when AH is nonzero. Key bindings use a separate path at F60B. An unsuccessful open skips parsing and reaches F657. |

**Meaning of GS:B27C.** Entry zero pairs the name pointer EE36 (`music_device`) with destination 0000B27C. The reference CFG specifies decimal 1. Starting with the default 0, a successful parse of that line produces 1. On shutdown F79B–F7A4 independently pairs the same setting name with the byte read from GS:B27C. In the host, value 1 enables the SND.BIN lookup. RE-003 observed that lookup after the CFG reads. RE-004 directly measured 01 at linear 10B27Ch and ESI=1 after the host load. See the [debugger record](driver-debugger.md). Entry eight maps EFC4 (`music_active`) to GS:B276. [IM-029A](../systems/music.md#fuentes-y-dispositivos) confirms its volume range and the effect of zero on musical playback.

**Shutdown entry.** F66A conditionally restores the previous mouse callback, clears video memory, requests BIOS text mode 3 at F6A3, loads font data, reads BIOS time/date and attempts to set DOS time/date. F758 requests create/truncate of WOE.CFG and F850 formats and writes settings through DOS. This is a separate dispatch from startup. Archive traces ending during startup cannot validate shutdown effects.

## Persistent Ghidra references

The private WrathOfEarth project contains /WOE.EXE, /N_NORM.DRV and /N_SETUP.DRV. The setup driver was imported using the Raw Binary loader, x86:LE:16:Real Mode, origin 0000:0000 after establishing the EXE load contract. Its saved function labels are dispatchSetupOperation (0000), runStartupSetup (EFD1), runExitSetup (F66A), writeSetupTextFields (F850), readSetupTextLine (F88C) and parseSetupDecimal (F91E). The normalized segment is an analysis coordinate. The dynamic record gives the measured DOS segment.

## Reproduction and limits

Run `python3 tools/verify_re004.py` from the repository root to verify the inventory, extracted bytes, both NORM call targets, setup dispatch and the CFG mapping. To check the ranges manually, filter the existing manifest on names ending in .DRV. For each row seek to its offset in the reference archive and compare exactly its size in bytes with the extracted file and its manifest digest. In Ghidra use the load model above and follow the two dispatch targets. An alternative local decoder on macOS is LLVM objdump. From the project root the following wraps the unmodified payload as an instruction section for LLVM. The wrapper is solely an analysis artifact.

```sh
echo '.incbin "research/extracted/rsc_extracted/N_SETUP.DRV"' > research/dumps/re004.s
clang -target i386-unknown-linux -c research/dumps/re004.s -o research/dumps/re004.o
objdump -d --triple=i386-unknown-unknown-code16 --x86-asm-syntax=intel --start-address=0xefd1 research/dumps/re004.o
```

Private logs and payloads stay under research/. Decode from known entry points. A linear sweep across embedded tables yields spurious instructions. The static analysis establishes the reachable operations and pointer layouts. Their effect for a particular DOS run depends on the branches taken and interrupt results.

The annotated N_NORM.DRV uses the same zero-origin load model. Its cell traversal and hit records are documented in [RSC-006](woe-rsc.md#basic-visible-geometry-in-the-normal-view).
