# RE-004 / RE-005 — WOE.EXE driver loader

## DRV-001 — Execution window and name table

**Confirmed by static analysis.** Addresses below use the reference WOE.EXE
(SHA-256 `bf7993043dc648024656950845a52249875bd91f72def9b8eb3fbc4c4171b3d8`).
Unless qualified, host code IPs are relative to Ghidra segment 1042.
Their EXE file offsets are `0x620 + IP`. Host FS data uses Ghidra segment
1F7C and file offset `0xF9C0 + offset` for initialized bytes.
The DOS segment varies with the module load paragraph L.

0054–0059 initializes DS and FS to L+0F7Ch. At 00C5–00CA the EXE
computes AX=SS+0300h modulo 65536 and writes it at DS:1C8E. DOS starts
SS at L+1506h with SP=2FFEh. The execution window thus starts at
(L+1806h):0000, immediately above the initial 3000h-byte stack region,
inside the MZ process allocation. This path makes no DOS allocation call.
At 00CD–00DD the ordinary path rejects an execution segment above 3DEFh
through the host error routine with SI=6. The test is bypassed when
FS:[4B70]=1. The offset word FS:[1C8C] is initially zero on disk.
The resulting pointer is a little-endian 16:16 far address.

FS:1CC8 (EXE 11688h) contains five 16-bit offsets to terminated ASCII
names in FS. Byte index SI is passed unchanged and the loader makes no
bounds check.

| SI | FS name offset | Name | Reference manifest |
|---:|---:|---|---|
| 0 | 1C9B | N_SETUP.DRV | Present |
| 2 | 1CA7 | N_ANIM.DRV | Absent |
| 4 | 1CB2 | N_NORM.DRV | Present |
| 6 | 1CBD | I_NORM.DRV | Present |
| 8 | 1C90 | N_LAND.DRV | Absent |

At 0BDC the loader reads DI=FS:[1CC8+SI] and sets AX to the relocated
host data segment. 0BE4 selects the archive entry by name (5846).
0BE7 has a carry-error branch to 5020 with SI=0. The previously documented
absent-name loop prevents that branch from serving as an ordinary
“name missing” return. 0BEF–0BFC requests at most FFFFh bytes at
FS:[1C8E]:0000 through 58A4, then returns directly. The EXE follows
neither a driver header nor a relocation directory, skips zero bytes of
header, applies no fixups and checks neither CF nor AX after reading.
For setup the expected loaded extent is 0000–F97F inclusive. A shorter
overlay overwrites only its own prefix in this common window.

## DRV-002 — Host call paths and communication

**Confirmed by static analysis.** Separate the name-table SI used to
load a file from the SI argument consumed by the loaded setup entry.

| Host path | Action |
|---|---|
| 0173–0180 | Loads table displacement 0, sets SI=0, calls far through FS:[1C8C] at 017B (file 079Bh). The return IP is 0180. |
| 0A42–0A5E | Reloads displacement 0, reserves 12 bytes with SUB SP,0Ch, sets SI=2 and calls far at 0A4E. It then closes the archive and requests DOS exit. |
| 14EF–1502, 571D–5738 | Compares desired GS:[98E6] with current GS:[98E4]. On change XCHG installs the new byte and passes the old one in AL to 571D. Old FFh skips the preliminary call at 572F. Otherwise that call receives AX=3231h when the new selector is 4, or 3730h otherwise. 5732 zero-extends the new selector to SI. **5738 tail-jumps to 0BDC**, returning directly to 1502 through the loader's RET. |
| 1547–155A | Saves SP−4 at CS:6478, supplies DX:BX=CS:647A, calls through the same FS far pointer at 1555 and continues at 155A. At 1A42/1C89 the EXE writes desired selector 4. At 281E/360D it toggles bit 1, which exchanges 4 and 6. This establishes host paths to both NORM names. |

Both NORM resources enter at their first byte. They save the supplied
segment and offset, set the byte at DX:BX to 1, invoke internal near
routines, clear the same byte and RETF at payload offset 001E.
At host 645E–6471 a matching set flag permits clearing it, restoring SP
from CS:6478 and executing RETF. The identity of the event that takes
this recovery path remains unresolved.

Setup instead uses a 16-bit BP frame, saves DS, sets DS=CS, and performs a
near call through DS:[SI+0011]. Its table contains EFD1h and F66Ah.
The common epilogue restores DS and BP and executes RETF 000Ch. At
0161–016E the host prepared the six stack words below. Offsets refer to
SS:BP after the setup prologue. Exit reserves the same space without
initializing these words.

| BP offset | Startup value | Verified consumer in N_SETUP.DRV |
|---:|---|---|
| +06 | Initial ES saved at host FS:1CDA (PSP segment) | F393 reads command tail via DS:0080. |
| +08 | Host CS | F000/F484 combine it with host function offsets. F4C8 loads ES for INT 33h. |
| +0A | 5DD3 | F4CB loads DX. INT 33h/AX=0014 at F4D4 exchanges mouse event handlers with ES:DX and CX=001Fh. |
| +0C | 5020 | F007 completes an error target, then F012 jumps far to it with SI=6. F48B–F492 also publish the far address at GS:985C. Host 5020 changes video mode, emits messages, closes the archive and exits through DOS. |
| +0E | 5E5C | F493–F49A publish a far pointer at GS:9860. Host 5DED uses it inside the mouse event handler. |
| +10 | 6081 | F49B–F4A2 publish a far pointer at GS:9864. Host 5DE8 uses it inside the same handler. |

The four code offsets share one explicitly supplied host CS.
This stack protocol and the shared GS addresses establish concrete host
services. No general symbol resolver or import table is involved in this
load path. The mouse-handler exchange saves the previous mask and address
in GS:[9922], [9924], [9926]. Setup's exit operation at F66A checks
GS:[9929] and conditionally re-registers the saved handler via INT 33h.

## DRV-003 — Infrared selection (RE-005)

**Confirmed by static analysis.** Normal operation uses displacement 4.
The infrared control toggles bit 1 of the requested byte, exchanging 4
and 6. The eligibility tests read the *active* selector at GS:98E4.
The five direct writers of GS:98E6 in CODE_1 are:

| IP (EXE offset) | Event and effect |
|---|---|
| 47ED (4E0D) | State initialization sets the request to 4. |
| 281E (2E3E) | Configured infrared key held (GS:9940 nonzero) and FS:0094 zero. Toggles the request if eligible, then sets the repeat counter to 10. The common path at 282A decrements a nonzero counter. |
| 360D (3C2D) | Screen-region callback 35F4 toggles the request if eligible. Table at FS:1D2B, record at EXE 11757h, covers inclusive x=308–319, y=40–112. Dispatcher 22EA–2344 checks coordinates and event bit 7 and calls word [DI+8]. |
| 1A42 (2062) | With active selector 6, subtracts 64 + 32 × (15 − (word GS:A61C >> 12)) from word GS:A61E. Unsigned borrow forces 4 and clamps the result to zero. Exact equality stores zero without taking this branch. |
| 1C89 (22A9) | Unsigned word GS:[EDI+0C] at or below 8000h forces 4. The path from 1BFF sets EDI=A610h, so the tested word is GS:A61C. |

Both input paths require word GS:A61E nonzero and unsigned word
GS:A61C above 8000h when the active selector is 4. With active 6,
both skip those checks. At the next execution of 14EF, a changed request
selects the corresponding archive name through 571D–5738. The far call
at 1555 uses the resulting execution window even on passes without a reload.

**Reproduction.** Search the CODE_1 bytes (EXE 0620h–F9BFh inclusive)
for little-endian E6 98 and decode the containing instructions. The sixth
match is the read at 14EF. In the reference N_SETUP.DRV, entry 22
(zero-based) of EDEE points to the length-prefixed key_infra_red at EEEB.
The matching dword at ED62 + 4 × 22 is 9989h. F60B maps the configured
scan code to action 0Dh (9989h − 997Ch). Host 5DB3–5DC6 subtracts one
and writes the press/release state at 9934h + 0Ch. WOE.CFG assigns scan
code 66 and HELP.EXE lists “F8 - Infra red” and describes battery drain.
Inspect 27F5, 35F4, 1A17, 1BFF, 1C80 and 47E1 in the reference host
to reproduce the guards and writes. The manual supports interpreting
A61E as charge. The gameplay name of A61C remains unresolved.
The switch has been traced statically; no DOS transition was captured.

## Verification and limits

Inspect the existing private Ghidra project. The WOE.EXE mapping and its
126-function baseline agree with EXE-003. Retrieve the baseline with `git show 186fcf5:docs/original/executable.md` and the established lookup failure behaviour with `git show 186fcf5:docs/original/woe-rsc.md`. The local RE-004 host logs
record both table consumers and indirect transfers. To reproduce the site
inventory from the original EXE, scan CODE_1 for E8 **and E9** with signed
rel16 destination `(IP + 3 + displacement) & 0xFFFF == 0x0BDC`.
Disassemble each candidate at an independently supported boundary. The
results are E8 at 0176 and 0A45 and E9 at 5738. Inspect the literal far
pointer accesses (`64 FF 1E 8C 1C`) at 017B, 0A4E and 1555. Compare
the word table at EXE 11688h and the first instructions of the three
manifest payloads with the call arguments. The private project stores
/N_SETUP.DRV as x86:LE:16:Real Mode at 0000:0000, preserving file offsets
as IPs. Segment zero is a model origin. Runtime CS is supplied by the
host. Analysis starts at the dispatcher and named reachable routines.

The table entries for the absent names have no demonstrated invocation
in the reference game. Timing, driver switches and error paths described
here are static findings unless independently observed at runtime.
