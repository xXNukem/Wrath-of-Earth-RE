import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys

probe, archive, manifest = sys.argv[1:]
reference = json.loads(Path(manifest).read_text())
if len(reference) != 309:
    sys.exit("Expected 309 manifest entries")
stream = io.BytesIO(subprocess.check_output([probe, archive]))
for index, entry in enumerate(reference):
    name, size, metadata, offset = stream.readline().decode("ascii").rstrip("\n").split("\t")
    if (index, name, int(size), int(metadata), int(offset)) != (
        entry["id"], entry["name"], entry["size"], int(entry["unknown"], 16), entry["offset"]
    ):
        sys.exit(f"Directory mismatch at entry {index}")
    payload = stream.read(entry["size"])
    if len(payload) != entry["size"] or hashlib.sha256(payload).hexdigest() != entry["sha256"]:
        sys.exit(f"Payload mismatch for {name}")
if stream.read(1):
    sys.exit("Unexpected trailing entry")
