# Research Status

## Current milestone

Initial reverse engineering and technical environment preparation.

No playable reconstruction has been implemented.

## Research summary

| Area | Status | Reference |
|---|---|---|
| Original file inventory | Confirmed | original/file-inventory.md |
| DOS executable header | Confirmed | EXE-001 |
| RSC open, directory loading, sorting and lookup | Confirmed statically in WOE.EXE | [RE-001](original/woe-rsc.md#re-001--original-directory-loader) |
| RSC search, selected stream and first consumers | Confirmed statically, first five resource requests matched at runtime | [RE-002](original/woe-rsc.md#re-002--name-lookup-selected-stream-and-first-consumers) |
| DOS startup I/O | 309 directory entries and five payload ranges observed | [RE-003](original/woe-rsc.md#re-003--dos-startup-trace) |
| Other executable behaviour | Largely unresolved | original/executable.md |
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

## Next research objectives

1. Validate relocated breakpoints at the setup driver handoff and return. Capture the CFG caller, setup destination bytes, DOS transfer results and GS:[B27C] at dispatch.
2. Inspect the sorted directory in DOS memory and compare it with the RE-001 model.
3. Identify the purpose of the executable resource drivers.
4. Investigate resources 000 through 00B as possible level data.
5. Establish the actual organization of WOE.LIB.
6. Determine original world geometry and rendering requirements.
7. Evaluate verified requirements against Vortex Engine.

## Current limitations

- Exact DOS game revision has not been established.
- The initial Ghidra project had 126 recognized functions. RE-001 identifies the archive reader inside startup and its open, comparison, lookup/seek and bounded-read helpers. RE-003 correlates the file operations. Runtime register and memory captures remain pending.
- Resource payload formats remain largely unknown.
- The relationship between RSC and LIB is unresolved.
- No engine extensions are justified at this stage.

## Research rules

Read existing findings before beginning new investigations.

Do not repeat validated work without a concrete reason.

Update this document when a research milestone changes.


## Initial environment audit

All seven reference sizes and SHA-256 values matched the inventory. Codex CLI
0.173.0 and the session exposed all five project roles and skills. The
validation reviewer was exercised. The private files were excluded locally
through .git/info/exclude (341 checked, none indexed). The six technical
Markdown documents were untracked at audit time. Vortex Engine was available
at 9492fc83032d3ea43a4abebd19d123c9b9e9dcc9 with VORTEX-ARCH-001.
See EXE-003 for the persistent Ghidra baseline.
