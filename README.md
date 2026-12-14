<div align="center">

<img src="docs/images/wrath-of-earth-re-banner.png" alt="Wrath of Earth RE — powered by Vortex Engine" width="100%">

<br>

[![C++17](https://img.shields.io/badge/C%2B%2B-17-0b140d?style=for-the-badge&labelColor=173b26&color=48de78)](https://isocpp.org/)
[![SDL3](https://img.shields.io/badge/SDL-3-0b140d?style=for-the-badge&labelColor=173b26&color=48de78)](https://www.libsdl.org/)
[![Vortex Engine](https://img.shields.io/badge/POWERED%20BY-VORTEX%20ENGINE-0b140d?style=for-the-badge&labelColor=173b26&color=48de78)](https://github.com/xXNukem/Vortex-Engine)
![Status](https://img.shields.io/badge/STATUS-BETA-151515?style=for-the-badge&labelColor=501119&color=fe4457)

</div>

---

<div align="center">

## Support the project

If you'd like to support development:

<a href="https://ko-fi.com/xxnukem"><img src="https://ko-fi.com/img/githubbutton_sm.svg" alt="Support xXNukem on Ko-fi" height="48"></a>

**[ko-fi.com/xxnukem](https://ko-fi.com/xxnukem)**

</div>

---

## About Wrath of Earth RE

**Wrath of Earth RE** is an independent and unofficial reconstruction and modern-system port of *Wrath of Earth*, the 1995 MS-DOS science-fiction first-person shooter.

The original game combines combat, exploration and puzzle-solving on a remote colony threatened by hostile forces. Its distinctive futuristic setting, suit-based interface and unusual level design make it another overlooked piece of FPS history worth preserving.

Our goal is to recreate the experience faithfully, using the original DOS game as the reference for its graphics, level geometry, controls, sound, interface and gameplay. Preservation comes first, with optional modern conveniences that keep the original experience available.

See the [build and controls](#run-the-development-build) and [implementation history](docs/integration/implementation.md).

## About Vortex Engine

<div align="center">
  <a href="https://github.com/xXNukem/Vortex-Engine">
    <img src="https://raw.githubusercontent.com/xXNukem/Vortex-Engine/main/docs/images/vortex-engine-logo.png" alt="Vortex Engine" width="280">
  </a>
</div>

[**Vortex Engine**](https://github.com/xXNukem/Vortex-Engine) is the independent C++17 engine developed alongside [Extremis RE](https://github.com/xXNukem/Extremis-RE), our reconstruction of *In Extremis* (1993).

*Wrath of Earth RE* is the second game built using Vortex Engine. Its development has brought several new features to the engine, including support for more complex level geometry, multiple surfaces at different depths and hybrid CPU/GPU rendering.

Both projects are being developed together, with shared engine improvements kept compatible with *Extremis RE*.

## Run the development build

The native build starts with a 7.4-second source port credit, followed by the original presentation and title. It includes the campaign scripts for all twelve levels, a configurable visor, combat, digital effects, speech and [AdLib music](docs/systems/music.md). All eleven exits and the finale have controlled tests. The first public beta is [available now](https://github.com/xXNukem/Wrath-of-Earth-RE/releases/latest). A complete unassisted playthrough remains unverified. See the [validation report](docs/integration/base-final.md) before treating this build as a finished release.

1. Supply your own files from the [reference DOS edition](docs/original/file-inventory.md). Place `WOE.EXE`, `WOE.RSC` and `WOE.LIB` under `original/` in this project. Keep the uppercase names. The executable is read as data. The game leaves the original installation unchanged.
2. Install a C++17 compiler, CMake 3.21 or newer and SDL 3.4 or newer development files with their CMake package. Use the matching VortexEngine checkout beside this repository. The published FetchContent revision predates the local FM, GPU and projection changes. The first FM build fetches the pinned ymfm sources.
3. From this project root on the development Mac, run the following commands.

```sh
cmake -S . -B build/modern/release -DCMAKE_BUILD_TYPE=Release \
  -DFETCHCONTENT_SOURCE_DIR_VORTEX="$PWD/../VortexEngine" \
  -DVORTEX_ENABLE_GPU=ON -DVORTEX_ENABLE_FM=ON
cmake --build build/modern/release --parallel
SDL_GPU_DRIVER=metal SDL_AUDIO_DRIVER=coreaudio ./build/modern/release/WrathOfEarthRE --gpu --intro
```

For subsequent launches on macOS, double-click `WrathOfEarthRE.app` in the same build directory. Keep it inside the project tree with access to SDL3. It contains no game data. For CPU rendering omit `--gpu` and choose CPU in Game Options. A CPU-only build can use `-DVORTEX_ENABLE_GPU=OFF`. To omit synthesis use `-DVORTEX_ENABLE_FM=OFF`. The runtime switches `--no-effects` and `--no-music` disable the corresponding sources. Smoke tests, named poses, replay inputs and music auditions are separate diagnostic paths.

## Language and subtitles

Choose **Game Options → Language → Español** at the title or during play. A Spanish system language selects Spanish on first launch. A saved preference takes priority over the system language. The original English recordings remain unchanged.

En **Opciones → Idioma** puedes cambiar de idioma y activar o desactivar los subtítulos. Al elegir español se activan automáticamente. Sal de Opciones para guardar el ajuste. Las partidas se pueden cargar en cualquiera de los dos idiomas. Consulta el [inventario, glosario y condiciones de distribución](docs/integration/localization.md).

## Controls and saves

Use the arrows and Enter or Space, or point and click. A key or click skips the current presentation. The startup credit plays once. Use `--intro` to play the original opening on this launch even if it is disabled in settings. Choose **New Game**, a suit and a difficulty. Space advances a briefing. A voice can finish after the page changes, as in DOS. Idle time at the title starts the introduction and recorded demonstration.

| Action | CLASSIC defaults |
|---|---|
| Move and turn | Up/Down or W/S, Left/Right to turn, Shift to run, Alt + Left/Right or A/D to strafe |
| Interact | Space to use a door or panel, P to pick up, T to talk, Ctrl to fire in attack mode |
| Visor | Left mouse for visor movement, right mouse for active areas. Insert/Delete cycle modes and Page Up/Down change contrast |
| Modes | F1 search, F2 attack, F3 weapons, F4 inventory, F5 systems, F6 automap |
| Panel actions | Tab + arrows, numbered selections, U to use and D to drop in inventory |
| Map | Tab + arrows to pan, M to mark, C to clear, Home to centre, R + Up/Down for radius, S to scan |
| Suit | F7 power save, F8 infrared, F9 previous message |
| Menu and music | F10 or Escape for pause and menu, F11 for music level |
| Field guide after demo | Page Up advances, Page Down returns, Escape leaves after the text finishes |

**Game Options → Controls** switches between CLASSIC and MODERN. Each profile has its own assignments and defaults. Choose Assign Controls and press a key or mouse button. Base bindings swap on conflict. Instrument bindings may reuse keys from gameplay or other panels. Conflicts in the same context are rejected. Escape cancels the prompt. Mouse sensitivity is shared, with 10 as the standard setting.

**MODERN** uses W/S to move, A/D to strafe, Shift to run and relative mouse motion to turn. Select **F2 (Attack)** to fire with the left button or right Ctrl. Firing does not switch modes. Press **E** once to talk, open a door, operate a switch or terminal, or pick up an object. The prompt shows your actual binding. In **F4 (Inventory)**, Q uses the selected item and G drops it. P and T remain optional shortcuts.

**Tab** toggles HUD interaction. Hold the right button for temporary access. Use the left button in either case. With Tab active the right button also operates the instruments. The world keeps running while movement, turning and firing are suspended. F1–F7 still select the panel. K toggles compact view. In weapons, inventory and systems, use the arrows or number keys. In inventory, Enter and U also use the item and D also drops it. In automap, arrows pan, Home centres, M marks, C clears, X scans and plus/minus adjust the radius. See the [complete control table](docs/integration/modern-001.md#woe-modern-001e).

**Game Options → Video Options** offers 4:3, 16:9, 21:9 and Auto, original size, integer multiples that fit the display and MAX, Auto/CPU/GPU, VSync, field of view, Helmet Frame and fullscreen. Use left and right or Enter. FOV refers to the original visor width. Select ORIGINAL to restore its lens. For the DOS reference use 4:3, ORIGINAL size and FOV, CLASSIC controls and Helmet Frame ON. On wider screens ON extends the helmet artwork to both edges. OFF removes the surround and lower console, leaving the instruments over the full scene. Hands and weapons keep their proportions in both modes. Leave Game Options to apply changes, then resume. **Quit Game** returns to the title. **Quit to DOS** closes the application.

Choose **Save Game** from pause, select one of six slots, type up to 20 letters, digits or spaces and confirm with Enter. **Load Game** works from pause or the title. Escape can cancel reconstruction. Longer runs take longer to restore. The [native journal](docs/systems/menus.md) depends on the same simulation and original data. It does not import DOS saves. Settings and slots use the SDL preferences directory for WoE / WrathOfEarthRE, typically `~/Library/Application Support/WoE/WrathOfEarthRE/` on macOS.

## Development approach

AI tools have helped with reverse engineering and writing the technical documentation.

The project will follow the same preservation-oriented principles as *Extremis RE*:

- Research the original DOS executable and data formats before implementing behaviour.
- Keep confirmed original behaviour separate from adaptations and unresolved details.
- Reuse Vortex Engine for shared rendering, audio and input services while keeping *Wrath of Earth* gameplay and resource parsing in this repository.
- Extend Vortex only for demonstrated requirements, without breaking existing consumers.
- Use focused regression tests and comparisons with the original game throughout development.
- Distribute no original copyrighted game assets.

## Downloads

[Get Wrath of Earth RE from GitHub Releases](https://github.com/xXNukem/Wrath-of-Earth-RE/releases).

For a playable reconstruction already in public beta, visit [Extremis RE](https://github.com/xXNukem/Extremis-RE/releases).

## License

Original software and associated documentation developed for Wrath of Earth RE are released under the [Apache License, Version 2.0](LICENSE).

This license does not cover the original *Wrath of Earth* game, its copyrighted assets or the promotional banner. All rights to the original game remain with their respective owners.

## Credits and rights

**Reconstruction, reverse engineering and maintenance:** [xXNukem](https://github.com/xXNukem).

*Wrath of Earth* and its original intellectual property and assets belong to their respective rights holders. **Wrath of Earth RE** is an independent, unofficial, non-commercial preservation project and is not affiliated with or endorsed by the original developers or publishers.

No original game data, executable or copyrighted assets are included in this repository. The banner is newly created promotional artwork, not original game artwork.
