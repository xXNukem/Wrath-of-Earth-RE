# Research Status

## Current milestone

RE-004 has identified the executable driver interface and measured the setup call in DOSBox-X.

No playable reconstruction has been implemented.

## Research summary

| Area | Status | Reference |
|---|---|---|
| Original file inventory | Confirmed | original/file-inventory.md |
| DOS executable header | Confirmed | EXE-001 |
| Driver selection and invocation | Confirmed paths | [Host loader](original/driver-loader.md) |
| N_SETUP dispatch and configuration | Confirmed | [Driver payloads](original/driver-payloads.md) |
| Setup call and return | Observed in DOSBox-X | [Debugger record](original/driver-debugger.md) |
| RSC container directory | Confirmed | RSC-001 |
| RSC resource boundaries | Confirmed | RSC-002 |
| RSC metadata field | Hypothesis | RSC-003 |
| Resource extraction | Completed locally | RSC-004 |
| PCX image identification | Confirmed | RSC-005 |
| Level resource identification | Hypothesis | RSC-006 |
| SMP audio format | Unresolved | RSC-007 |
| SPC resource format | Unresolved | RSC-008 |
| LIB file organization | Hypothesis | LIB-001 |
| LIB initial padding | Confirmed | LIB-002 |
| World geometry | Unresolved | Not investigated |
| Rendering algorithms | Unresolved | Not investigated |
| Game scripting | Unresolved | Not investigated |
| Gameplay systems | Unresolved | Not investigated |
| Vortex integration | Pending | Not implemented |

## Completed work

- Identified the local DOS reference files.
- Recorded reference SHA-256 hashes.
- Inspected the DOS executable header.
- Identified the RSC directory structure.
- Validated all 309 resource ranges.
- Extracted all resources locally with a SHA-256 manifest.
- Identified preliminary resource groups.
- RE-001 through RE-003 established the archive helpers, startup loader and DOS request order. The consolidated historical record is available with `git show 186fcf5:docs/original/woe-rsc.md`.
- RE-004 identified three manifest drivers, both N_SETUP dispatch entries, host callbacks and the configuration mapping for music_device. A DOSBox-X capture verified the complete setup buffer and measured the effective dispatch value.

## Next research objectives

1. Identify which gameplay events reach the known selector writers, and capture the switch between N_NORM and I_NORM.
2. Determine how the two NORM inner routines at 0C7E and 093E differ.
3. Exercise the shutdown selector in an isolated copy and compare the resulting CFG.
4. Investigate resources 000 through 00B as possible level data.
5. Establish the actual organization of WOE.LIB.
6. Determine original world geometry and rendering requirements.
7. Evaluate verified requirements against Vortex Engine.

## Current limitations

- Exact DOS game revision has not been established.
- Startup and the setup wrapper have been disassembled. The semantics of the NORM inner routines remain open.
- Resource payload formats remain largely unknown.
- The relationship between RSC and LIB is unresolved.
- No engine extensions are justified at this stage.

## Research rules

Read existing findings before beginning new investigations.

Do not repeat validated work without a concrete reason.

Update this document when a research milestone changes.
