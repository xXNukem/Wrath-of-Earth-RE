"""Compare captures from the CPU path and the presented GPU scene target."""
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

def pixels(path, scale):
    data = path.read_bytes()
    offset = struct.unpack_from('<I', data, 10)[0]
    width, height, planes, bits = struct.unpack_from('<iiHH', data, 18)
    assert (width, abs(height), planes, bits) == (256*scale, 164*scale, 1, 32)
    pitch = width*4
    rows = [data[offset+y*pitch:offset+(y+1)*pitch] for y in range(abs(height))]
    assert len(rows[-1]) == pitch
    return b''.join(rows if height < 0 else reversed(rows))

with tempfile.TemporaryDirectory() as directory:
    from itertools import product
    for scale, pose, unshaded in product(range(1,6), ('initial', '79.5,3.5', '25.5,19.5'), (False, True)):
        path = Path(directory) / 'frame.bmp'
        args = [sys.argv[1], '--world-only', '--pose', pose, '--scale', str(scale), '--smoke-test', '--capture', str(path)]
        if unshaded:
            args.append('--unshaded')
        subprocess.run(args + ['--serial'], check=True,
                       env={**os.environ, 'SDL_VIDEO_DRIVER':'dummy', 'SDL_RENDER_DRIVER':'software'})
        cpu = pixels(path, scale)
        if scale > 1:
            # A nearest-neighbour enlargement would be uniform inside every block.
            assert any(cpu[i:i+4] != cpu[i+4:i+8]
                       for i in range(0,len(cpu)-4,4*scale)), (pose, scale)
        path.unlink()
        env = os.environ.copy()
        if sys.platform == 'darwin':
            env['SDL_GPU_DRIVER'] = 'metal'
        subprocess.run(args + ['--gpu'], check=True, env=env)
        gpu = pixels(path, scale)
        if gpu != cpu:
            bad = [i//4 for i in range(0,len(cpu),4) if cpu[i:i+4] != gpu[i:i+4]]
            raise AssertionError(f'{pose} {scale}x unshaded={unshaded}: {len(bad)} differing pixels; first at {bad[0]%(256*scale)},{bad[0]//(256*scale)}')
        print(f'{pose} {scale}x unshaded={unshaded}: {len(cpu)//4} RGBA pixels identical')
