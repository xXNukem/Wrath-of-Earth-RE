# Wrath of Earth RE — Technical Knowledge Base

## Purpose

This documentation preserves technical knowledge of the original
1995 MS-DOS game Wrath of Earth.

It serves two purposes:

- Support the faithful native reconstruction of the original game.
- Preserve an understandable historical record of its internal design,
  algorithms, binary formats and behaviour.

The original game is the primary reference. Reconstruction-specific
decisions must be distinguished from original behaviour.

## Research index

| Document | Subject |
|---|---|
| [WOE-VDL-003](lighting/continuous.md) | [Lighting profiles](lighting/profiles.md), continuous indexed exposure, tests and editor exchange |
| [WOE-VDL-002](lighting/overview.md) | [Reuse matrix](lighting/reuse.md), [combat and receivers](lighting/combat.md), [Indexed RGB integration](lighting/architecture.md), [fixtures](lighting/emitter-catalog.md), [campaign](lighting/level-review.md), [performance](lighting/performance.md) and [validation](lighting/validation.md) |
| [WOE-FIX-001–004](integration/issues.md) | Distribution, diagnostics, aspect, GPU and live video settings |
| [WOE-MODERN-001G](integration/modern-001.md#woe-modern-001g) | [Cell animation](original/woe-rsc.md#cell-animation), level inventory, timed DOS comparisons and historical replay |
| [WOE-MODERN-001F](integration/modern-001.md#woe-modern-001f) | Instrument permissions, DOS trigger probes, transitions and replay rules |
| [WOE-MODERN-001E](integration/modern-001.md#woe-modern-001e) | Contextual interaction, seven HUD modes, bindings and replay compatibility |
| [WOE-MODERN-001C](integration/localization.md) | Spanish interface, game text, bitmap glyphs, speech captions, glossary and coverage |
| [WOE-MODERN-001, 001A and 001B](integration/modern-001.md) | Video, near-wall projection, helmet layers, first-person placement, input profiles, startup credit and validation |
| [WOE-BASE-FINAL-001](integration/base-final.md) | IM-030–034 scope, campaign evidence, benchmarks, regression results and remaining gaps |
| [Menus, demonstration and saves](systems/menus.md) | DOS entry points, title scanout, controls, 00.DAT and native journal |
| [Implementation roadmap and build](integration/implementation.md) | Implementation history, ARCH-001–003 module ownership and validation |
| [Shared C++17 guide](../../VortexEngine/docs/cpp17.md) | Source conventions, diagnostics and review workflow for the sibling checkouts |
| [Vortex rendering integration](integration/vortex-rendering.md) | RE-009 compatibility and incremental level-000 plan |
| [Research status](research-status.md) | Current findings, priorities and unresolved questions |
| [Original files](original/file-inventory.md) | Reference files, sizes and SHA-256 hashes |
| [DOS executable](original/executable.md) | Executable structure and entry point |
| [WOE.RSC](original/woe-rsc.md) | Resource container format and inventory |
| [Original audio](systems/audio.md) | IM-028A Sound Blaster voices, events, spatial attenuation, DOSBox-X references, [PCM inventory](reference/im028a-audio.csv), [IM-028B playback](integration/implementation.md#im-028b--audio-en-partida), [IM-028C sequence checks](integration/implementation.md#im-028c--revisión-funcional-del-audio) and [IM-028D real-time traces](integration/implementation.md#im-028d--reproducción-en-tiempo-real) |
| [Original music](systems/music.md) | IM-029A AdLib driver, FM instruments, scene transitions, [six score references](reference/im029a-music.csv) and [IM-029B native FM](integration/implementation.md#im-029b--reproducción-musical-nativa) |
| [Driver loader](original/driver-loader.md) | Host overlay selection, memory and invocation |
| [Driver payloads](original/driver-payloads.md) | DRV inventory, setup dispatch, shared state and CFG |
| [Player motion](systems/player-motion.md) | IM-013 motion, IM-020 player state, forced movement, terrain and suit power |
| [HUD and helmet](systems/hud.md) | IM-019 helmet, instruments, active areas and briefing. IM-020D suit faults, sonar and DOS comparisons |
| [Scenario interaction](systems/scenario-interaction.md) | Twelve-level opcode inventory, switches, field controls and restricted access |
| [Inventory and item use](systems/inventory.md) | IM-022A–F item descriptors, ground sprites, slots, consumables, HUD, access scripts, DOS evidence and final validation |
| [Combat, damage and death](systems/combat.md#cierre-de-im-025) | IM-025A–F damage, suit failures, loot, defeat, campaign victory, lighting, explosions and final validation |
| [Enemies and AI](systems/enemies.md#cierre-de-im-024) | IM-024 actor catalog, detection, navigation, doors, animation, attacks and final validation |
| [Weapons and projectiles](systems/weapons.md) | IM-023A–F weapon catalog, firing, projectile contacts, F2 targeting, F3 ammunition, DOS comparisons and final validation |
| [Level progression](systems/level-progression.md) | IM-021A–E exits, arrival poses, persistence, campaign endings, replay commands and phase two acceptance |
| [Normal-view renderer](systems/normal-renderer.md) | Camera, grid traversal, sky, secondary faces, [IM-027A infrared rendering](systems/normal-renderer.md#im-027a--infrared-rendering) and [IM-027B validation](integration/implementation.md#im-027b--native-infrared-vision) |
| [Driver debugger](original/driver-debugger.md) | DOSBox-X validation at the far-call boundary |
| [WOE.LIB](original/woe-lib.md) | Level-selected texture blocks, pixel layout and sample sheet |

## Knowledge organization

- original/: original executable and resource containers.
- formats/: internal binary formats.
- systems/: original game algorithms and behaviour.
- reference/: executable addresses and technical reference tables.
- integration/: reconstruction and Vortex Engine integration.

New documents are created only when sufficient knowledge exists.

## Evidence classification

- CONFIRMED: supported by reproducible evidence.
- HYPOTHESIS: plausible interpretation requiring validation.
- REJECTED: contradicted by available evidence.
- UNRESOLVED: insufficient evidence.

## Finding identifiers

Stable identifiers provide references across documents and tests.

Examples: EXE-001, RSC-001, LIB-001.

Each subject has one authoritative document. References should point
to that document instead of duplicating its contents.

Significant corrections and rejected hypotheses are preserved.

Git history provides chronological versioning of this knowledge base.

## Original assets

Original executables, resources, extracted assets and raw reverse
engineering databases are not distributed with this project.

See [temporary level sessions](integration/level-sessions.md) for the optional ARCH-022 provider hook, ownership and replay checks.

See [Image selection and portable sequences](integration/image-cycles.md) for panel state, ground items, decorative cycles and door import.
