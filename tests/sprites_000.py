import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile

expected = [
    "c2cbd8bcc8439cdccf1c226e4c9a3d05b3fee19d8b212617efedfed00f2357df",
    "4fcad03fdc5d08e6331dec546c71a34c1307ef5811b16941e080635d14cd1e7d",
    "199726cf0fc69a0b5fdd185c228c2c8df0a16a11c758e61788481c3bcecb1310",
]
with tempfile.TemporaryDirectory() as directory:
    output = Path(directory) / "samples"
    subprocess.run([*sys.argv[1:], output], check=True)
    data = output.read_bytes()
    actual = [hashlib.sha256(data[i:i + 4096]).hexdigest()
              for i in range(0, len(data), 4096)]
    if actual != expected:
        raise SystemExit(f"Unexpected sprite digests: {actual}")
