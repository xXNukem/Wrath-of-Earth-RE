"""Compare the displayed defeat frames and the upper edge of the sky with DOSBox-X."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from PIL import Image, ImageChops

region, backend, executable, validation, original = sys.argv[1:]
validation = Path(validation)


def compare(actual, expected, label):
    assert actual.size == expected.size, label
    bounds = ImageChops.difference(actual, expected).getbbox()
    if bounds:
        raise AssertionError(f"{label} differs within {bounds}")


def defeat(directory):
    reference = directory / "scanout.rgb"
    with reference.open("wb") as stream:
        for i in range(10):
            path = validation / "im021d2/captures" / f"woe_{i:03}.raw1.png"
            with Image.open(path) as dos:
                assert dos.size == (640, 480)
                stream.write(dos.convert("RGB").tobytes())
    subprocess.run([executable, original, f"--{backend}", reference], check=True)


def sky(directory):
    reference = validation / "im011"
    source = reference / "presentation/captures/woe_007.raw1.png"
    with Image.open(source) as dos:
        rim = dos.convert("RGB").crop((64, 14, 576, 38))
    env = os.environ.copy()
    if backend == "cpu":
        env.update(SDL_VIDEO_DRIVER="dummy", SDL_RENDER_DRIVER="software")

    def capture(pose, scale, world):
        filename = directory / "frame.bmp"
        args = [executable, "--smoke-test", "--capture", filename, "--pose", pose, "--scale", str(scale)]
        if backend == "metal":
            args.append("--gpu")
        if world:
            args.append("--world-only")
        subprocess.run(args, check=True, env=env)
        with Image.open(filename) as image:
            return image.convert("RGB")

    # The upper eight world rows include the three negative DOS rows and
    # five PCX rows. The north-facing poses also exercise foreground coverage.
    for pose, label in [("initial", "initial"), ("79.5,3.5", "north79"), ("25.5,19.5", "north25")]:
        with Image.open(reference / f"{label}-dos.png") as dos:
            band = dos.convert("RGB").crop((0, 0, 256, 8))
        for scale in (range(1, 6) if pose == "initial" else [1]):
            actual = capture(pose, scale, True).crop((0, 0, 256*scale, 8*scale))
            compare(actual, band.resize(actual.size, Image.Resampling.NEAREST), f"{pose} sky {scale}x")
    for scale in range(1, 6):
        physical = max(2, scale)
        band = capture("initial", scale, False).crop(tuple(n*physical for n in (32, 7, 288, 19)))
        compare(band, rim.resize(band.size, Image.Resampling.NEAREST), f"presented visor {scale}x")


with tempfile.TemporaryDirectory() as temp:
    {"sky": sky, "defeat": defeat}[region](Path(temp))
