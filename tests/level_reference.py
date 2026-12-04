"""Compare the native reader with the unmodified RE-006 prefix oracle."""
import hashlib
import io
from pathlib import Path
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from verify_re006 import RSC_HASH, decode_prefix

probe, archive_path, library_path = sys.argv[1:]
archive = Path(archive_path).read_bytes()
library_size = Path(library_path).stat().st_size
if hashlib.sha256(archive).hexdigest() != RSC_HASH:
    sys.exit("Unexpected RSC revision")
entries = {}
for i in range(struct.unpack_from("<H", archive)[0]):
    size, _, offset, field = struct.unpack_from("<III13s", archive, 2 + i * 25)
    entries[field.split(b"\0")[0].decode("ascii")] = archive[offset:offset + size]

for number in range(12):
    name = f"{number:03X}"
    packed = entries[name]
    stream = io.BytesIO(subprocess.check_output([probe, archive_path, str(number), str(library_size)]))
    length = int(stream.readline())
    expected = decode_prefix(packed, length)
    if stream.read(length) != expected:
        sys.exit(f"{name}: decoded bytes differ")
    # Prove the native length ends at the reference end code, even when
    # a dictionary phrase straddles the last identified block boundary.
    try:
        decode_prefix(packed, length + 1)
    except ValueError as exc:
        if str(exc) != "End of stream before spatial prefix":
            raise
    else:
        sys.exit(f"{name}: native stream ended early")
    for plane in range(10):
        for y in range(128):
            start = (plane // 2) * 0x8000 + y * 256 + (plane % 2) * 128
            if stream.read(128) != expected[start:start + 128]:
                sys.exit(f"{name}: attribute mismatch at plane {plane}, row {y}")
    for offset, in struct.iter_unpack("<I", expected[0x29800:0x29C00]):
        if stream.readline().strip() != (b"-" if offset == 0xFFFFFFFF else str(offset).encode()):
            sys.exit(f"{name}: library slot mismatch")
    if stream.read() != packed:
        sys.exit(f"{name}: raw entry differs")
    print(f"{name}: {length} decoded bytes")
