# Implementation roadmap

The historical RE-001 through RE-009 investigations remain indexed in the [research status](../research-status.md). The proposed IM sequence follows the fixed-pose level-000 design in [RE-009](vortex-rendering.md). Future engine changes follow VORTEX-ARCH-001 and require separate review.

| Milestone | Deliverable and check |
|---|---|
| IM-001 | Complete. Portable build, SDL window, Vortex framebuffer and CTest startup check. |
| IM-002 | Complete. Native C++17 RSC reader. All 309 reference entries and payload digests match the local manifest. |
| IM-003 | Complete. Native level reader and decompressor verified byte for byte against the RE-006 Python decoder for levels 000–00B. |
| IM-004 | Complete. Indexed LIB textures and the initial normal palette. IM-003 covers map layout and attributes. |
| IM-005 | Planned texture deliverable completed in IM-004. |
| IM-006 | Initial palette implemented in IM-004. Translation, panorama inputs and DOS frame comparisons remain pending. |
| IM-007 | Fixed-pose camera. Compare all column directions and projection endpoints. |
| IM-008 | Grid traversal. Compare cell visits, ties and inset hits. |
| IM-009 | Primary walls. Compare covered spans, texture coordinates and depths. |
| IM-010 | Paired planes and sky. Compare per-cell samples and transparent ceiling texels. |
| IM-011 | Secondary faces. Compare clipping depths, texture phase and draw order. |
| IM-012 | Integrated level-000 view. Compare matched frames and localize residual differences. |
| IM-013 | Parallel rendering and performance validation. Check serial parity and Extremis compatibility. |

## Building the reconstruction

Use CMake 3.21 or later, a C++17 compiler and an SDL3 development package discoverable by CMake. Set CMAKE_PREFIX_PATH to the SDL3 installation prefix if needed. The default configuration uses Git to fetch the Vortex repository at revision `9492fc83032d3ea43a4abebd19d123c9b9e9dcc9`. For offline development add `-DFETCHCONTENT_SOURCE_DIR_VORTEX=/absolute/path/to/VortexEngine` to configure and check that checkout's revision with `git rev-parse HEAD`.

From the repository root on macOS or Linux with a single-configuration generator:

```sh
cmake -S . -B build/Debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/Debug --parallel
ctest --test-dir build/Debug --output-on-failure
./build/Debug/WrathOfEarthRE
```

Replace Debug with Release throughout for the optimized build. With Visual Studio on Windows:

```powershell
cmake -S . -B build/vs
cmake --build build/vs --config Debug
ctest --test-dir build/vs -C Debug --output-on-failure
.\build\vs\Debug\WrathOfEarthRE.exe
```

## Source ownership and validation

- `src/app/` owns SDL video, window events, texture upload and presentation. The resizable window starts at 768 × 492 and letterboxes the logical viewport. Close the window to exit, or pass `--smoke-test` to present one frame and exit.
- `src/game/` defines the 256 × 164 logical scene size from RE-008. `src/resources/` owns the independent woe_resources library. Private data resides under `original/`.
- `src/integration/` links the public Vortex::CPU target. It owns the RGBA8888 pixel vector and initializes a black frame with Vortex's packOpaqueRgb and first_person::fillBackground. These interfaces are defined in vortex/core/graphics/color.h and vortex/render/first_person/scene_renderer.h.
- `tests/` checks frame dimensions, length and pixel contents. CTest also runs the application with SDL's dummy video driver and software renderer.

Verified locally on macOS with AppleClang 21 and the pinned local Vortex checkout. Both CTest cases passed in Debug and Release. The Debug executable presented one frame and exited successfully with the native video driver. Windows and Linux execution and DOS frame comparisons remain pending.

## IM-002 validation

The [reader API](../../src/resources/rsc_archive.h) preserves directory order and opaque metadata. Case-sensitive names and bounded reads follow the RE-001 through RE-003 findings linked from the research status. Callers supply a resource-relative position for each partial read.

CTest runs `rsc_archive` with synthetic fixtures, including an archive truncated after opening. When `original/WOE.RSC` and `research/extracted/rsc_extracted/manifest.json` exist at configure time, CTest also registers `rsc_manifest` using Python 3. It compares all 309 directory records in order and hashes every payload read by name. Both tests and the two IM-001 tests passed locally in Debug and Release on macOS.

## IM-003 validation

`woe::Level::load(archive, number, library_size)` reads through IM-002, decodes through the first end code and retains both the complete RSC entry and the decoded bytes. The two RE-006 blocks occupy the first 0x29C00 bytes. Additional bytes remain opaque. The reader checks cell and plane indices, and checks each present library reference for alignment and full 4096-byte coverage within the supplied LIB size. Native safety limits are 32-bit dictionary codes and 16 MiB of decoded output per level.

Run CTest as above. With the reference WOE.RSC and WOE.LIB under `original/` at configure time, `level_reference` compares the complete first stream against `tools/verify_re006.py`, checks its end position in decoded bytes, then checks every attribute and library slot. All twelve streams produced 201762 bytes each. `level_synthetic` exercises control codes, dictionary expansion, malformed inputs and accessor bounds. All six CTest cases passed locally in Debug and Release.

## IM-004 validation

`TextureLibrary::read(level, slot)` returns an optional 4096-byte indexed texture. Wall access takes a column and row. Plane access takes the original 16-bit SI and DI coordinates. `NormalPalette::load` uses IM-002 for H4.PCX and reads the default 45-component ramp at offset 0x117C3 of the reference WOE.EXE. It exposes the initial 6-bit DAC triples and rounded RGB8 values. Source evidence and file revisions are recorded in [LIB-004 and LIB-005](../original/woe-lib.md#lib-004--indexed-surface-textures-re-005-library-investigation).

CTest requires Python 3 for the synthetic graphics fixtures. With the three original files and the private RE-005/007 Python tool under `research/levels/`, `graphics_reference` also requires Pillow. It compares all 254 level-000 blocks in stored, wall and plane order, checks all 256 palette entries, and reads every active slot across all twelve levels. All eight CTest cases passed locally in Debug and Release.
