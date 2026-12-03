# RE-004 — DOSBox-X driver call capture

**Confirmed dynamically.** With EMS disabled, the reference executable entered the setup resource at its first byte, then returned to the instruction immediately after the far call. All seven files in the isolated game copy matched the [reference hashes](file-inventory.md). The installed Homebrew DOSBox-X 2026.12.01 (5ca87b1, ARM SDL2) provided an interactive curses debugger through a pseudo-terminal with dummy SDL video and audio.

## Call boundary

The debugger stopped at the MZ entry point, runtime `0866:0047` (Ghidra `1042:0047`). The far call at runtime `0866:017B` addressed `FS:[1C8C]`. Those four bytes were `00 00 2A 20`, giving `202A:0000`. A separate breakpoint hit that exact destination. Its stack at `1D2A:2FEE` held `80 01 66 08`, the offset and segment of the observed return. The following values are hexadecimal.

| Register | Before CALL, 0866:017B | After return, 0866:0180 |
|---|---:|---:|
| EAX | F980 | FA |
| EBX | 5 | 6 |
| ECX | F980 | 50 |
| EDX | 0 | EC19 |
| ESI | 0 | ECF9 |
| EDI | 1C9B | B277 |
| EBP | 91C | 91C |
| ESP | 2FF2 | 2FFE |
| DS / ES | 17A0 / 17A0 | 17A0 / 6362 |
| FS / GS | 17A0 / 0000 | 17A0 / 0008 |
| SS | 1D2A | 1D2A |
| EFLAGS (second run) | 7246 | 7206 |

The driver buffer contained exactly the 63,872 manifest bytes at the call, SHA-256 `5c4a6b512b46d921fee2b1d9ce6672a192844e05590399955462ed17513b35d8`. A full comparison with the extracted N_SETUP.DRV passed. At return, 19 bytes differed in the same range, first at offset 5357h and last at ED28h, SHA-256 `9d97552f401ca580e7cefdbc332f8b7311fdbc721ded83c3d595554e024e4999`.

Between entry and return, DOSBox-X recorded the EMMXXXX0 open request, BIOS video mode 13h, and the WOE.CFG open, reads and close. The call boundary establishes their execution within this invocation. The I/O log alone does not identify individual guest instructions.

## GS and the host branch

At the return, debugger command `GDT` reported descriptor 0008 with base 00100000h and effective limit 02000FFFh, and `CPU` showed CR0.PE clear. Physical data view `DP 10B27C` displayed 01 at address 0010B27Ch. At `0866:03AD` the guest executed `movzx esi,byte gs:[B27C]`. The breakpoint on its successor `0866:03B4` reported ESI=1. The physical-address alias `FFFF:B28C` also yielded 01 in a binary memory dump. This confirms the branch input independently of the debugger's operand display.

**Rejected measurement.** The segmented debugger displayed 03 as the low byte at GS:B27C and dumped 03 when given `MEMDUMPBIN GS:B27C 1`. Its general segmented dump also returned 2C for `0:10B27C`, matching the low 16-bit offset in segment zero. Use the physical viewer and the register written by the guest instruction for this cached descriptor. At call entry GS was zero, so a pre-call dump via that selector measures a different address.

## Reproduction and evidence

1. Run `python3 research/dosbox/launch.py --prepare-only` from the repository root. In the new run's private trace.conf replace the autoexec command `WOE.EXE` with `DEBUGBOX WOE.EXE`. Keep the mount pointing to the isolated game copy and EMS disabled.
2. In that run directory use a terminal with `env TERM=xterm SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy dosbox-x -conf trace.conf -debug`. Read the entry CS from the debugger. Set `BP 0866:017B` and `BP 0866:0180` using the observed segment for the current run. Enter `RUN`.
3. At each halt record `EV EAX EBX ECX EDX ESI EDI EBP ESP` and `EV CS EIP DS ES FS GS SS EFLAGS`. At the call, use `MEMDUMPBIN FS:1C8C 4 PTR.BIN`. Decode two little-endian words, then dump the measured target with `MEMDUMPBIN 202A:0 F980 BEFORE.BIN`. Break at the target, run, and issue `MEMDUMPBIN SS:ESP 4 RETURN.BIN`. Run to the return and dump the same range to AFTER.BIN. Compare with `cmp BEFORE.BIN ../../../extracted/rsc_extracted/N_SETUP.DRV`.
4. At return inspect `CPU`, `GDT` and `DP 10B27C`. Set breakpoints on 03AD and 03B4 within the relocated host CS. Run to each and record ESI after the load. At 03B4 use `MEMDUMPBIN FFFF:B28C 1 EFFECTIVE.BIN` to reproduce the physical byte in this configuration.

The private evidence is in research/dosbox/traces/. In run-nxq7k7bo/startup.log (SHA-256 `7d45d6e6586850415737eae1a6e7eb0dfbd03cb7d6f4ff0cd6bd8c0f1614263b`), lines 5218–5227 record registers and entry, 5229–5230 the EMS/video operations, 5262 the configuration open and 8626–8633 the close and return. The .BIN files beside the log retain the byte comparisons. In run-x2ev6pxt/startup.log (SHA-256 `6dc2070f5e8e0f6c3ec240a0bd3bb9406f891092e06677450f7f0659cc6fce73`), lines 5218–5219 and 8620–8632 record flags and descriptor state. Lines 8640–8644 record both sides of the MOVZX. EFFECTIVE.BIN contains 01. The observations concern the reference CFG and this DOSBox-X configuration.
