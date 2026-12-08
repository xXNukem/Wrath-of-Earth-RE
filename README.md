<div align="center">

<img src="docs/images/wrath-of-earth-re-banner.png" alt="Wrath of Earth RE — powered by Vortex Engine" width="100%">

<br>

[![C++17](https://img.shields.io/badge/C%2B%2B-17-0b140d?style=for-the-badge&labelColor=173b26&color=48de78)](https://isocpp.org/)
[![SDL3](https://img.shields.io/badge/SDL-3-0b140d?style=for-the-badge&labelColor=173b26&color=48de78)](https://www.libsdl.org/)
[![Vortex Engine](https://img.shields.io/badge/POWERED%20BY-VORTEX%20ENGINE-0b140d?style=for-the-badge&labelColor=173b26&color=48de78)](https://github.com/xXNukem/Vortex-Engine)
![Status](https://img.shields.io/badge/STATUS-IN%20DEVELOPMENT-151515?style=for-the-badge&labelColor=501119&color=fe4457)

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

Our goal is to recreate the experience faithfully, using the original DOS game as the reference for its graphics, level geometry, controls, sound, interface and gameplay. The intention is preservation rather than a remake or redesign.

The current build allows players to explore the first level using the original game data, with support for both CPU and GPU rendering. See the [build instructions and implementation roadmap](docs/integration/implementation.md).

## About Vortex Engine

<div align="center">
  <a href="https://github.com/xXNukem/Vortex-Engine">
    <img src="https://raw.githubusercontent.com/xXNukem/Vortex-Engine/main/docs/images/vortex-engine-logo.png" alt="Vortex Engine" width="280">
  </a>
</div>

[**Vortex Engine**](https://github.com/xXNukem/Vortex-Engine) is the independent C++17 engine developed alongside [Extremis RE](https://github.com/xXNukem/Extremis-RE), our reconstruction of *In Extremis* (1993).

*Wrath of Earth RE* is the second game built using Vortex Engine. Its development has brought several new features to the engine, including support for more complex level geometry, multiple surfaces at different depths and hybrid CPU/GPU rendering.

Both projects are being developed together, with shared engine improvements kept compatible with *Extremis RE*.

## Project status

The project is currently in development. The first level can already be explored using keyboard and mouse controls, with movement and static collision detection based on the original DOS game.

The renderer supports textured walls, floors and ceilings, panoramic skies, secondary geometry and the original static lighting. Both software and GPU rendering are available, with internal resolutions ranging from the original 256 × 164 to 1280 × 820.

All twelve levels can be decoded from the original game files. Rendering has been compared against the DOS version, with pixel-perfect results in the reference views tested so far.

Work on the sprite system is underway. The original sprite format has been decoded, and the next step is to render sprites within the game world.

In level 000, Space opens doors and operates scripted wall controls, including remote locks and linked force fields. Enemies, weapons, the original HUD and audio are still to be implemented.

There are no public builds available yet.

Further technical details can be found in the [research documentation](docs/research-status.md) and the [implementation roadmap](docs/integration/implementation.md).

## Development approach

The project will follow the same preservation-oriented principles as *Extremis RE*:

- Research the original DOS executable and data formats before implementing behaviour.
- Keep confirmed original behaviour separate from adaptations and unresolved details.
- Reuse Vortex Engine for shared rendering, audio and input services while keeping *Wrath of Earth* gameplay and resource parsing in this repository.
- Extend Vortex only for demonstrated requirements, without breaking existing consumers.
- Use focused regression tests and comparisons with the original game throughout development.
- Distribute no original copyrighted game assets.

## Downloads

No downloadable builds are available at the moment. The current development version can be built from source.

For a playable reconstruction already in public beta, visit [Extremis RE](https://github.com/xXNukem/Extremis-RE/releases).

## License

Original software and associated documentation developed for Wrath of Earth RE are released under the [Apache License, Version 2.0](LICENSE).

This license does not cover the original *Wrath of Earth* game, its copyrighted assets or the promotional banner. All rights to the original game remain with their respective owners.

## Credits and rights

**Reconstruction, reverse engineering and maintenance:** [xXNukem](https://github.com/xXNukem).

*Wrath of Earth* and its original intellectual property and assets belong to their respective rights holders. **Wrath of Earth RE** is an independent, unofficial, non-commercial preservation project and is not affiliated with or endorsed by the original developers or publishers.

No original game data, executable or copyrighted assets are included in this repository. The banner is newly created promotional artwork, not original game artwork.
