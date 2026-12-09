"""Compare complete script-driven presentations, including the split portrait and VGA DAC."""
from hashlib import sha256
from pathlib import Path
import os
import subprocess
import sys
import tempfile
from PIL import Image, ImageChops

app, probe, original, validation, backend = sys.argv[1:]
root = Path(validation)
references = [
    (root/"im019e/references/briefing-1.png", "2ef402ccefb7e6fbd62ee87eb9d452560b7b02a9de76210939e104f3654a0754"),
    (root/"im019e/references/briefing-2.png", "8f662b77cfeb1c07f69e88c1fc5134f845bb547748d7584834f44e7de9518d11"),
    (root/"im019a/captures/woe_008.raw1.png", "3c497621b5e64f712a81412640f917b307c54cd94613b1bad3f6860503f30efb"),
]
env = os.environ.copy()
if backend == "cpu":
    env.update(SDL_VIDEO_DRIVER="dummy", SDL_RENDER_DRIVER="software")

with tempfile.TemporaryDirectory() as temp:
    prefix = Path(temp)/"frame"
    subprocess.run([probe, original, prefix], check=True)
    with Image.open(root/"im019a/captures/woe_011.raw1.png") as dos:
        locked = dos.convert("RGB").resize((320,240),Image.Resampling.NEAREST)
    mine = Image.frombytes("RGB",locked.size,Path(str(prefix)+"4").read_bytes())
    region = (28,2,111,7)
    assert not ImageChops.difference(mine.crop(region),locked.crop(region)).getbbox(), "Mine entrance message"
    for page, (path, digest) in enumerate(references, 1):
        if sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f"Different DOS reference {path}")
        with Image.open(path) as dos:
            logical = dos.convert("RGB").resize((320, 240), Image.Resampling.NEAREST)
        raw = Path(str(prefix)+str(page)).read_bytes()
        diff = ImageChops.difference(Image.frombytes("RGB", logical.size, raw), logical)
        assert not diff.getbbox(), (page, diff.getbbox())
        if page == 3:
            continue
        for scale in range(1, 6):
            bmp = Path(temp)/"shot.bmp"
            cmd = [app, "--smoke-test", "--briefing-page", str(page), "--scale", str(scale), "--capture", bmp]
            if backend == "gpu":
                cmd.append("--gpu")
            subprocess.run(cmd, check=True, env=env)
            with Image.open(bmp) as image:
                expected = logical.resize((320*max(2,scale), 240*max(2,scale)), Image.Resampling.NEAREST)
                diff = ImageChops.difference(expected, image.convert("RGB"))
                assert not diff.getbbox(), (backend, page, scale, diff.getbbox())
