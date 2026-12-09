"""Compare complete helmet captures, the unobstructed world and DOS static pixels."""
from io import BytesIO
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from PIL import Image, ImageChops

app, directory, backend, captures, probe = sys.argv[1:]
root = Path(directory)
archive = (root / "WOE.RSC").read_bytes()
for record in range(struct.unpack_from("<H", archive)[0]):
    size, _, offset, name = struct.unpack_from("<III13s", archive, 2 + 25 * record)
    if name.rstrip(b"\0") == b"H4.PCX":
        helmet = Image.open(BytesIO(archive[offset:offset+size]))
        break
else:
    raise ValueError("Missing H4.PCX")

# Decode the file palette independently, including the default DAC ramp.
dac = bytearray(c >> 2 for c in helmet.getpalette())
dac[:3] = bytes(3)
dac[3:48] = (root / "WOE.EXE").read_bytes()[0x117c3:0x117c3+45]
helmet.putpalette(bytes((c << 2) | (c >> 4) for c in dac))
visor = (32, 7, 288, 171)
opening = helmet.crop(visor).point([0]*255 + [255], "L")
nearest = Image.Resampling.NEAREST


def capture(path, scale, gpu=False, world_only=False, automap=False, pose="initial"):
    args = [app, "--scale", str(scale), "--smoke-test", "--capture", str(path)]
    args.extend(["--pose",pose])
    env = os.environ.copy()
    if gpu:
        args.append("--gpu")
        if sys.platform == "darwin":
            env["SDL_GPU_DRIVER"] = "metal"
    else:
        env.update(SDL_VIDEO_DRIVER="dummy", SDL_RENDER_DRIVER="software")
    if automap:
        args.append("--automap")
    if world_only:
        args.append("--world-only")
    subprocess.run(args, env=env, check=True)
    with Image.open(path) as image:
        return image.convert("RGB")


def check_dos(frame, captures, dynamic):
    for number, expected_count in [("009", 39643), ("011", 37222)]:
        with Image.open(captures / f"woe_{number}.raw1.png") as dos:
            logical = dos.resize(helmet.size, nearest)
            # Authored opaque pixels still visible at the same index in this DOS frame.
            stable = ImageChops.difference(Image.frombytes("L", helmet.size, helmet.tobytes()),
                                           Image.frombytes("L", logical.size, logical.tobytes())).point([255]+[0]*255)
            stable.paste(0, visor, opening)
            if stable.histogram()[255] != expected_count:
                raise AssertionError(f"DOS {number} static coverage changed")
            stable.paste(0, mask=dynamic)
            delta = ImageChops.difference(frame, dos.convert("RGB"))
            if Image.composite(delta, Image.new("RGB", frame.size), stable.resize(frame.size, nearest)).getbbox():
                raise AssertionError(f"DOS {number} static color mismatch")


with tempfile.TemporaryDirectory() as temp:
    path = Path(temp) / "frame.bmp"
    for mode,pose in (("search","initial"),("map","initial"),("search","79.5,3.5"),("map","79.5,3.5")):
        samples = Path(temp) / "instruments.bin"
        subprocess.run([probe, directory, mode+("-app" if pose=="initial" else "-north"), samples], check=True)
        indices = [p[0] for p in struct.iter_unpack("<H", samples.read_bytes())]
        ink = Image.frombytes("P", helmet.size, bytes(p & 255 for p in indices))
        ink.putpalette(helmet.getpalette())
        mask = Image.frombytes("L", helmet.size, bytes(255 if p != 256 else 0 for p in indices))
        for scale in range(1, 6):
            physical = max(2, scale)
            world = capture(path, scale, world_only=True, pose=pose)
            assert world.size == (256*scale, 164*scale)
            expected = helmet.convert("RGB").resize((320*physical, 240*physical), nearest)
            window_size = (256*physical, 164*physical)
            expected.paste(world.resize(window_size, nearest), (32*physical, 7*physical),
                           opening.resize(window_size, nearest))
            expected.paste(ink.convert("RGB").resize(expected.size, nearest), (0,0),
                           mask.resize(expected.size, nearest))
            actual = capture(path, scale, gpu=backend == "gpu", automap=mode=="map", pose=pose)
            if actual.size != expected.size or ImageChops.difference(actual, expected).getbbox():
                raise AssertionError(f"{backend} {mode} HUD or visible world differs at scale {scale}")
            if scale == 1 and mode=="search" and pose=="initial":
                check_dos(actual, Path(captures), mask)
