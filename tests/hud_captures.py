"""Feed original VGA palette indices to the native resource comparisons."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
import tempfile

from PIL import Image

probe, original, directory = sys.argv[1:]
references = {
    "008": "3c497621b5e64f712a81412640f917b307c54cd94613b1bad3f6860503f30efb",
    "009": "a25f03d64e71a2f02525ee9be0670d77275dc13130b3842ab29512bc112e8c0a",
    "011": "23d2f7c661cf1fac6f40a851dc8d4ecef8fbdfc95cefbffe09e11bdaa3c66c2c",
}
with tempfile.TemporaryDirectory() as temp:
    samples = Path(temp) / "dos.indices"
    with samples.open("wb") as stream:
        for number, digest in references.items():
            path = Path(directory) / f"woe_{number}.raw1.png"
            if sha256(path.read_bytes()).hexdigest() != digest:
                raise ValueError(f"Unexpected DOS capture {number}")
            with Image.open(path) as image:
                if image.mode != "P" or image.size != (640, 480):
                    raise ValueError("Expected indexed VGA capture")
                stream.write(image.resize((320, 240), Image.Resampling.NEAREST).tobytes())
    subprocess.run([probe, original, samples], check=True)
