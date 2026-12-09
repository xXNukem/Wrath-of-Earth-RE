"""Validate authored VGA samples and pass DOS colors and coverage to both compositors."""
from hashlib import sha256
from pathlib import Path
from PIL import Image
import struct
import subprocess
import sys
import tempfile

probe, runner, original, evidence, backend = sys.argv[1:]
cases = [
    ("module", "captures/woe_000", "39b882b4bec15cc2d1110a6bff150585bbd725317c1c04eecbd77402b58a8b80", 13672),
    ("empty-selection", "captures/woe_001", "c596d7914f9a174633eaae6fa425fb01d64c0067ef757b66c10600af0d2f6ef3", 13567),
    ("artifact", "use/captures/woe_000", "51a8b2f0e6acf24eb4b7047aa190f31d2991fcadc0776600608a7922900563ec", 13918),
    ("artifact-two", "use/captures/woe_001", "302ddcda0d57a556da2dd7b68d48a1df3df8b4327f09ac0bb3033dfd4f3f9e6b", 13918),
    ("artifact-one", "use/captures/woe_002", "191b300b3417ab053825514995230aeefdd9045080d8dbfd4ba0f4a7877f53b6", 13918),
    ("empty-inventory", "use/captures/woe_003", "06235fae75704a983a253a055e47f7e0e6263f7e482d49345be43de6ab21c7e3", 13510),
    ("dropped", "use/captures/woe_005", "07b75635b3d7123b62432313219d0e849ab99b48b07793482e4fb6284c65b738", 13986),
]

with tempfile.TemporaryDirectory() as tmp:
    indices = Path(tmp)/"indices"
    frames = Path(tmp)/"frames"
    with frames.open("wb") as stream:
        for name, capture, digest, count in cases:
            path = Path(evidence)/(capture + ".raw1.png")
            assert sha256(path.read_bytes()).hexdigest() == digest, capture
            with Image.open(path) as image:
                assert image.mode == "P" and image.size == (640, 480)
                dos = image.resize((320, 240), Image.Resampling.NEAREST)
                palette = dos.getpalette()
            subprocess.run([probe, original, name, indices], check=True)
            covered = 0
            for n, (ink,) in enumerate(struct.iter_unpack("<H", indices.read_bytes())):
                x, y = n%320, n//320
                panel = 24 <= y <= 166 and (27 <= x <= 156 or 183 <= x <= 280)
                hint = name == "dropped" and (17 <= y <= 21 or (272 <= x < 309 and 155 <= y < 179))
                if not (panel or hint):
                    stream.write(b'\xff\xff\xff\x00')  # outside the comparison
                elif ink == 256:
                    stream.write(bytes(4))  # underlying scene or helmet
                else:
                    assert dos.getpixel((x, y)) == ink, (name, x, y, ink, dos.getpixel((x, y)))
                    stream.write(bytes(palette[3*ink:3*ink+3])+b'\xff')
                    covered += 1
            assert covered == count, (name, covered)
    subprocess.run([runner, original, frames, backend], check=True)
