# Research Status

## Current milestone

RE-009 assessed Vortex rendering compatibility and established the [incremental level-000 roadmap](integration/vortex-rendering.md). IM-001 established the native application and build. IM-002 validated the native WOE.RSC reader against all 309 entries and their manifest digests. IM-003 verified the complete first compressed stream, ten map attributes and 256 library slots for each of the twelve levels against the RE-006 Python reference. IM-004 verified the 254 level-000 textures and initial normal palette against the RE-005/007 Python tool and checked active LIB references across all twelve levels. IM-005 reproduces the level-000 loader pose and all 256 normal-view column headings from original tables. IM-006 validated generic ordered grid queries in the local Vortex checkout. IM-007 renders the 256 primary walls of level 000, including four inset hits, with identical serial and pooled output. Four selected crossings have documented fixed-point depth differences. IM-008 renders the indexed A1/A2 planes at the initial pose using the Vortex CPU pool at revision 5ec4fe7d06e78a05b05fd9a14f340ce9d1ec51da. IM-009 loads the embedded level panorama and samples it through visible ceiling zeros. The resting-height projection includes three rows from the memory preceding the panorama. A matched DOS frame remains pending. See the [implementation roadmap](integration/implementation.md).

RE-008 established the normal-view world pipeline and its camera, panoramic sky and secondary upper faces. See the [normal-view renderer](systems/normal-renderer.md).

RE-006 identified the twelve level streams, their host loader and the layout of their 128 × 128 stored map with ten interleaved byte attributes. Plane 9 selects movement collision through its high nibble. Plane 4 selects the basic normal-view traversal response, including a within-cell hit variant. The base normal view projects floor and ceiling symmetrically and scales wall spans by horizontal hit distance.

RE-007 traced the initial normal-view DAC palette to H4.PCX and the executable ramp for entries 1–15, and identified index translation on walls, floors and ceilings. See [LIB-005](original/woe-lib.md#lib-005--normal-view-vga-palette-and-index-translation-re-007).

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
| Level resource identification | Confirmed | RSC-006 |
| SMP audio format | Unresolved | RSC-007 |
| SPC resource format | Unresolved | RSC-008 |
| LIB surface blocks | 64 × 64 indexed textures and level-slot mapping confirmed | [LIB-004](original/woe-lib.md#lib-004--indexed-surface-textures-re-005-library-investigation) |
| LIB initial padding | Confirmed | LIB-002 |
| World geometry | Dimensions, row stride and byte-plane layout confirmed | [RSC-006](original/woe-rsc.md#rsc-006--level-resources-and-spatial-data) |
| World rendering | Base pipeline and upper-face extension confirmed | [RE-008](systems/normal-renderer.md) |
| Game scripting | Unresolved | Not investigated |
| Gameplay systems | Unresolved | Not investigated |
| Vortex integration | Design assessed | [RE-009](integration/vortex-rendering.md) |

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

- RE-005 identified the infrared control and automatic conditions selecting the NORM overlays. See [DRV-003](original/driver-loader.md#drv-003--infrared-selection-re-005) for the five host writers and the static verification procedure.

IM-010 implements A6/A8 upper faces and ordered multi-depth CPU composition.
Two fixed poses have centre-ray source-index and primary occlusion checks.
See [integration and compatibility results](integration/vortex-rendering.md#im-010-cpu-column-composition).

## Next research objectives

1. Compare a plane-4 class-2 edge with the same location and viewing direction in the original game.
2. Match a visible upper or floor structure to its contributing cells and records before evaluating further geometry requirements.

Driver internals, controls and configuration research are deferred.

## Current limitations

- **SKY-001 — pending for IM-011.** Manual IM-009 verification showed colour artifacts in the upper panorama rows of the initial level-000 view. The rendering notes document the three reads before the panorama at resting height. Their DOS draw-time contents and the cause of the visible discrepancy remain unverified.

- Exact DOS game revision has not been established.
- Startup and the setup wrapper have been disassembled. The semantics of the NORM inner routines remain open.
- Resource payload formats remain largely unknown.
- Level-local LIB slots supply indexed floor, ceiling and wall textures. The colour sheet uses the verified initial palette; per-frame lighting remains open.
- RE-009 identifies gaps in ordered cell traversal, indexed plane sampling and clipped multi-face rendering. Exact DOS agreement and Extremis performance require runtime validation.

## Research rules

Read existing findings before beginning new investigations.

Do not repeat validated work without a concrete reason.

Update this document when a research milestone changes.
