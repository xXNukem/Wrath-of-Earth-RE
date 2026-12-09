"""Replay DOS instrument inputs and compare native palette indices before RGB expansion."""
from hashlib import sha256
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from PIL import Image

probe, original, validation = sys.argv[1:]
root = Path(validation)
a, d = root/"im019a/captures", root/"im019d"
cases = (
    ("portrait", a/"woe_008.raw1.png", None, 2304),
    ("dos009", a/"woe_009.raw1.png", d/"map.gs", 4301),
    ("dos011", a/"woe_011.raw1.png", d/"entrance/entrance.gs", 3672),
    ("map", d/"captures/woe_003.raw1.png", d/"map.gs", 14975),
)
if sha256(cases[-1][1].read_bytes()).hexdigest() != "1ad7eb6a7570d10d2d7be88aa88aa0c43cf36e8c2346d9c4f638ebc3d6edaa2a":
    raise ValueError("Unexpected DOS automap reference")

with tempfile.TemporaryDirectory() as temp:
    output = Path(temp)/"hud.indices"
    for case, capture, dump, expected_coverage in cases:
        args = [probe, original, case, output]
        if dump:
            args.append(dump)
        subprocess.run(args, check=True)
        with Image.open(capture) as image:
            assert image.mode == "P" and image.size == (640, 480)
            dos = image.resize((320, 240), Image.Resampling.NEAREST).tobytes()
        indices = list(struct.iter_unpack("<H", output.read_bytes()))
        assert len(indices) == len(dos)
        covered = 0
        for i, (n,) in enumerate(indices):
            if n == 256:
                continue
            if case == "portrait" and not (248 <= i%320 < 296 and 184 <= i//320 < 232):
                continue
            if n != dos[i]:
                raise AssertionError(f"{case} at ({i%320},{i//320}): native {n}, DOS {dos[i]}")
            covered += 1
        assert covered == expected_coverage, (case, covered)
