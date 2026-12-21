<div align="center">

<img src="docs/images/wrath-of-earth-re-banner.png" alt="Wrath of Earth RE — powered by Vortex Engine" width="100%">

<br>

[![C++17](https://img.shields.io/badge/C%2B%2B-17-0b140d?style=for-the-badge&labelColor=173b26&color=48de78)](https://isocpp.org/)
[![SDL3](https://img.shields.io/badge/SDL-3-0b140d?style=for-the-badge&labelColor=173b26&color=48de78)](https://www.libsdl.org/)
[![Vortex Engine](https://img.shields.io/badge/POWERED%20BY-VORTEX%20ENGINE-0b140d?style=for-the-badge&labelColor=173b26&color=48de78)](https://github.com/xXNukem/Vortex-Engine)
![Status](https://img.shields.io/badge/STATUS-BETA-FFD700?style=for-the-badge&labelColor=333333)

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

## Install from a package

Extract the entire ZIP into a writable folder. Keep the included libraries with the application. Supply your own **WOE.EXE**, **WOE.RSC** and **WOE.LIB** from the same DOS installation. Keep the uppercase names. The port reads the DOS executable as data.

| Platform | Where to put the three files |
|---|---|
| macOS | Beside `WrathOfEarthRE.app` in Finder, outside the bundle |
| Windows | Beside `WrathOfEarthRE.exe` and `SDL3.dll` |

This checkout also supports an `original/` subfolder in the same location. The first complete, readable set wins. Files from different folders are never mixed. The already published **v0.1.0-beta.1** still needs the `original/` subfolder.

En macOS coloca los tres archivos junto a `WrathOfEarthRE.app`, fuera del paquete. En Windows colócalos junto a `WrathOfEarthRE.exe`. También puedes guardar los tres juntos en la subcarpeta `original/`, obligatoria en la beta publicada v0.1.0-beta.1.

### Startup problems

If files are missing, the dialog lists them and gives the full destination path. Keep the three files together and check read access. If Windows reports a missing DLL before the program starts, extract the full ZIP again. The port can only show a dialog once the operating system loads it.

Each launch appends the checked paths, version, platform and video diagnostics to `diagnostics.log` in the SDL preferences folder. Typical locations are `~/Library/Application Support/WoE/WrathOfEarthRE/` on macOS and `%APPDATA%\WoE\WrathOfEarthRE\` on Windows. If that location is unwritable, check `WrathOfEarthRE.log` in the system temporary directory. Review personal paths before sharing excerpts. For slow rendering, look at the latest `Video level` line. The `scene` field identifies CPU or GPU rendering, while `api` identifies the presentation driver. A CPU scene can still use an accelerated display.

### Windows GPU diagnostics

The Windows diagnostic ZIP includes **Diagnostico-GPU.cmd**. Run it after installing your DOS files. It checks Direct3D 12, Vulkan and Auto in separate processes, using the saved resolution. It does not change your settings. The published v0.1.0-beta.1 DLL only includes Direct3D 12 for SDL_GPU. Keep the new DLL with the diagnostic executable.

En Windows, descomprime el ZIP de diagnóstico en una carpeta nueva. Coloca los tres originales junto a `WrathOfEarthRE.exe` o en `original\`. Cierra el juego y ejecuta **Diagnostico-GPU.cmd**. Cada prueba abre el nivel inicial, dibuja un fotograma y sale. Consulta `%APPDATA%\WoE\WrathOfEarthRE\diagnostics.log`. Las tres ejecuciones se añaden al final del archivo.

Para comprobar cada API por separado, abre PowerShell en la carpeta del port y ejecuta el bloque correspondiente. Para jugar con esa API, quita `--diagnose-gpu` y conserva `--gpu`.

**Direct3D 12**

```powershell
$env:SDL_GPU_DRIVER = 'direct3d12'
.\WrathOfEarthRE.exe --diagnose-gpu --gpu
```

**Vulkan**

```powershell
$env:SDL_GPU_DRIVER = 'vulkan'
.\WrathOfEarthRE.exe --diagnose-gpu --gpu
```

**Auto y consulta del registro**

```powershell
Remove-Item Env:SDL_GPU_DRIVER -ErrorAction SilentlyContinue
.\WrathOfEarthRE.exe --diagnose-gpu
Get-Content "$env:APPDATA\WoE\WrathOfEarthRE\diagnostics.log" -Tail 90
```

Comprueba `Video requested`, `SDL_GPU initialized`, `shaders=ready`, `Video level` y `Video frame`. El resultado `GPU diagnostic result=ok` requiere escena GPU, presentación y lectura de la textura del mundo con sus dimensiones esperadas. El código de salida del EXE es 0 al completarlo, 2 si se usa CPU o falla la verificación y 1 ante un error de arranque o ejecución. El CMD devuelve 1 si alguna prueba falla. Revisa `device` y `driver` para identificar adaptadores de software. Un resultado positivo acredita la ruta GPU de Vortex y por sí solo no mide la velocidad del hardware.

Para contrastarlo con el menú, inicia el juego con `SDL_GPU_DRIVER` borrado. En una partida abre **Game Options → Video Options** y cambia entre CPU, GPU y Auto. Tras cada cambio reanuda el juego y compara la fila del menú con `Video frame scene=CPU` o `scene=GPU`. La línea `scene=pending` corresponde a una pantalla sin nivel asociado. Revisa las rutas personales antes de compartir el registro.

## Run the development build

The native build starts with a 7.4-second source port credit, followed by the original presentation and title. It includes the campaign scripts for all twelve levels, a configurable visor, combat, digital effects, speech and [AdLib music](docs/systems/music.md). All eleven exits and the finale have controlled tests. Version 0.5.0 is [available here](https://github.com/xXNukem/Wrath-of-Earth-RE/releases/latest). A complete unassisted playthrough remains unverified. See the [validation report](docs/integration/base-final.md) before treating this build as a finished release.

1. Supply your own files from the [reference DOS edition](docs/original/file-inventory.md). Place the three files under `original/` in this project before configuring CMake to enable the data-dependent tests. Development builds also search this folder after both locations above, from any working directory.
2. Install a C++17 compiler, CMake 3.21 or newer and SDL 3.4 or newer development files with their CMake package. The local ARCH-022 build requires a matching VortexEngine checkout. CMake looks for `../VortexEngine` or uses `FETCHCONTENT_SOURCE_DIR_VORTEX`. For 0.5.0 use Vortex Engine commit `a84b1a3226d55921e0c0d722ff9718138e2528cb`. The first FM build fetches the pinned ymfm sources.
3. From this project root on the development Mac, run the following commands.

```sh
cmake -S . -B build/modern/release -DCMAKE_BUILD_TYPE=Release \
  -DFETCHCONTENT_SOURCE_DIR_VORTEX="$PWD/../VortexEngine" \
  -DVORTEX_ENABLE_GPU=ON -DVORTEX_ENABLE_FM=ON
cmake --build build/modern/release --parallel
SDL_GPU_DRIVER=metal SDL_AUDIO_DRIVER=coreaudio ./build/modern/release/WrathOfEarthRE --gpu --intro
```

For a read-only level report, run `build/modern/release/woe_levels "$PWD/original" all`. See [the adapter and shared services](docs/integration/implementation.md#arch-022).

For subsequent launches on macOS, double-click `WrathOfEarthRE.app` in the same build directory. Keep SDL3 available to the development application. It contains no game data. For CPU rendering omit `--gpu` and choose CPU in Game Options. A CPU-only build can use `-DVORTEX_ENABLE_GPU=OFF`. To omit synthesis use `-DVORTEX_ENABLE_FM=OFF`. The runtime switches `--no-effects` and `--no-music` disable the corresponding sources. Smoke tests, named poses, replay inputs and music auditions are separate diagnostic paths.

### Video diagnostics

Press F12 during normal gameplay to toggle timing and device information. The
pose tour retains its F12 shortcut. Use `--profile-video` to append per-frame
measurements to `performance.csv` in the preference directory. The log grows
until you exit. Development builds support `WOE_PREF_PATH` for isolated tests.

For this local performance revision configure CMake with
`-DFETCHCONTENT_SOURCE_DIR_VORTEX=F:/Proyectos/VortexEngine` pointing to the
companion Vortex changes, including `StepClock::tickFraction()`. The published
dependency pin predates these changes. See the [Windows measurements and
reproduction instructions](docs/integration/windows-performance.md).

## Vortex Dynamic Lighting

**Wrath of Earth RE 0.5.0** · [Vortex Engine revision](https://github.com/xXNukem/Vortex-Engine/tree/a84b1a3226d55921e0c0d722ff9718138e2528cb)

Fire into a dark passage in Thermadax. The flash catches your gloves and the walls, then the light follows the shot. Cool light spills through openings and working lamps pick out the machinery. **Vortex Dynamic Lighting** adds local RGB light to all twelve levels while keeping the original pixels, visor and infrared view. Choose **Game Options → Video Options → Lighting → Vortex** during play. **Original** is the default.

Dispara en un pasillo oscuro de Thermadax. El fogonazo revela los guantes y las paredes, y la luz acompaña al proyectil. La claridad del exterior entra por las aberturas y los fluorescentes dibujan la maquinaria. **Vortex Dynamic Lighting** añade luz RGB a los doce niveles y conserva el pixel art, el casco y la visión infrarroja. Actívala durante la partida en **Opciones → Opciones de vídeo → Iluminación → Vortex**. **Original** sigue siendo la opción predeterminada.

For a one-session comparison, use `--lighting vortex` or `--lighting original`. Estos parámetros permiten comparar ambos modos sin guardar el cambio. See the [technical notes and local inspection tools](docs/lighting/overview.md).

Light follows the surface across tile boundaries while texture pixels stay sharp. Load optional lighting edits with `--lighting vortex --lighting-profile path/to/scene.vlight`. The editor is only needed for authoring.

La luz recorre las superficies entre baldosas y conserva los píxeles de las texturas. Puedes [editar las luces y exportar un perfil](docs/lighting/profiles.md) en Vortex Editor. Para jugar basta con el port y tus archivos originales.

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

**Game Options → Video Options** offers 4:3, 16:9, 21:9 and Auto, original size, integer multiples that fit the display and MAX, Auto/CPU/GPU, VSync, field of view, Helmet Frame and fullscreen. Use left and right or Enter. FOV refers to the original visor width. Select ORIGINAL to restore its lens. For the DOS reference use 4:3, ORIGINAL size and FOV, CLASSIC controls and Helmet Frame ON. On wider screens ON extends the helmet artwork to both edges. OFF removes the surround and lower console, leaving the instruments over the full scene. Hands and weapons keep their proportions in both modes. Changes apply and save from the current row. A failed change restores the previous settings. Resume to see changes to the world and instruments. Auto aspect follows the window or fullscreen pixel area within the supported 4:3 to 4:1 range. Fixed ratios can leave borders. Menus and original full-screen pages retain their 4:3 artwork. MAX uses the largest display mode and can render more pixels than the window shows. Try a smaller internal size to reduce that workload. **Quit Game** returns to the title. **Quit to DOS** closes the application.

Choose **Save Game** from pause, select one of six slots, type up to 20 letters, digits or spaces and confirm with Enter. **Load Game** works from pause or the title. Escape can cancel reconstruction. Longer runs take longer to restore. The [native journal](docs/systems/menus.md) depends on the same simulation and original data. It does not import DOS saves. Settings and slots use the SDL preferences directory for WoE / WrathOfEarthRE, typically `~/Library/Application Support/WoE/WrathOfEarthRE/` on macOS.

## Level tool integration

The optional World source exposes driven panels as grouped doors in the
original cell frame, including diagonals, opening direction, permissions,
sound keys and links. Animated panels publish their available slot sequence.
A short bank retains the initial slot and available count. The game keeps
its sampled counter, script links, passage changes and indexed panel path.
Rebuild the source binding against the host's Vortex SDK.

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
