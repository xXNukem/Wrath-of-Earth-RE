"""Verify the distribution and preserve dependency license notices."""
from pathlib import Path
import ctypes
import re
import shutil
import sys
import plistlib

root, build, platform, sdl = Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3], Path(sys.argv[4])
for f in root.rglob('*'):
    low = [p.lower() for p in f.relative_to(root).parts]
    assert not any(p in {'original','research','.agents','.codex','agents.md','woe.exe','woe.rsc','woe.lib','woe.cfg','help.exe','setup.com','snd.bin'} for p in low), f
assert (root/'README.md').is_file()
cache = (build/'CMakeCache.txt').read_text(errors='replace')
for flag in ('VORTEX_ENABLE_GPU', 'WOE_RELEASE_DISTRIBUTION'):
    assert f'{flag}:BOOL=ON' in cache, f'{flag} disabled'

if platform == 'macos':
    app = root/'WrathOfEarthRE.app'/'Contents'
    assert (app/'MacOS'/'WrathOfEarthRE').is_file()
    assert not list(app.rglob('*.app')), 'Nested development bundle'
    assert (app/'Resources'/'WrathOfEarthRE.icns').is_file()
    with (app/'Info.plist').open('rb') as f:
        info=plistlib.load(f)
    assert info.get('CFBundleIconFile') in {'WrathOfEarthRE.icns','WrathOfEarthRE'}, 'Wrong bundle icon'
    assert any('sdl3' in p.name.lower() for p in app.rglob('*')), 'SDL3 not bundled'
else:
    assert (root/'WrathOfEarthRE.exe').is_file()
    assert (root/'SDL3.dll').is_file()
    assert (root/'Diagnostico-GPU.cmd').is_file()
    # SDL enumerates compiled backends without opening a device on the build host.
    if sys.platform == 'win32':
        dll = ctypes.CDLL(str((root/'SDL3.dll').resolve()))
        dll.SDL_GetGPUDriver.argtypes = [ctypes.c_int]
        dll.SDL_GetGPUDriver.restype = ctypes.c_char_p
        drivers = {dll.SDL_GetGPUDriver(i) for i in range(dll.SDL_GetNumGPUDrivers())}
        assert {b'direct3d12', b'vulkan'} <= drivers, f'Incomplete SDL_GPU drivers: {drivers}'
        print('Packaged SDL_GPU drivers:', sorted(drivers))
    else:
        print('Cross build: verify SDL_GetGPUDriver on Windows separately')
    # Check what actually reached the installed PE. The shader programs are
    # embedded by Vortex, so a separate shader directory is unnecessary.
    executable = (root/'WrathOfEarthRE.exe').read_bytes()
    gpu = build/'_deps'/'vortex-build'/'src'/'vortex'/'gpu'
    for name in ('horizontal', 'prepared', 'overlay'):
        generated = gpu/f'vortex_gpu_{name}_shaders.h.generated'
        for stage in ('vs', 'fs'):
            for suffix, magic in [('dxil', b'DXBC'), ('spv', bytes.fromhex('03022307'))]:
                program = generated/f'{name}_{stage}.{suffix}'
                code = program.read_bytes()
                assert code.startswith(magic) and code in executable, f'Missing or invalid shader {program}'
licenses = root/'licenses'
licenses.mkdir(exist_ok=True)
vortex = build/'_deps'/'vortex-src'
assert (vortex/'LICENSE').is_file(), 'Missing pinned Vortex license'
shutil.copyfile(vortex/'LICENSE', licenses/'Vortex-Engine.txt')
# ymfm may be vendored in Vortex or populated by FetchContent.
fm = [p for p in (build/'_deps').rglob('LICENSE') if 'ymfm' in str(p).lower() and p.is_file()]
if not fm:
    fm = [p for p in (build/'_deps').rglob('LICENSE*') if 'ymfm' in str(p).lower() and p.is_file()]
assert fm, 'Missing ymfm license; cannot distribute without it'
selected = next((p for p in fm if 'BSD' in p.read_text(errors='replace') and 'Aaron Giles' in p.read_text(errors='replace')), None)
assert selected, 'Could not verify ymfm license'
shutil.copyfile(selected, licenses/'ymfm.txt')
sdl_license = sdl/'share'/'sdl3'/'copyright'
if sdl_license.is_file():
    shutil.copyfile(sdl_license, licenses/'SDL3.txt')
else:
    matches = [p for p in sdl.rglob('LICENSE*') if p.is_file() and p.stat().st_size < 200000]
    for p in matches:
        txt = p.read_text(errors='replace')
        if 'Simple DirectMedia Layer' in txt or ('Sam Lantinga' in txt and 'altered source versions' in txt.lower()):
            shutil.copyfile(p, licenses/'SDL3.txt')
            break
    else:
        header = (sdl/'include'/'SDL3'/'SDL.h').read_text(errors='replace')
        notice = re.search(r'/\*.*?\*/', header, re.S)
        assert notice and 'Sam Lantinga' in notice.group(0), 'SDL3 license missing'
        (licenses/'SDL3.txt').write_text(notice.group(0)+'\n')
print('Distribution verified:', root, platform)
