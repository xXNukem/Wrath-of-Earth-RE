"""Compare native columns with independently expanded DOS lookup tables."""
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

probe, *paths = sys.argv[1:]
with tempfile.TemporaryDirectory() as tmp:
    if paths:
        archive = Path(paths[0]).read_bytes()
        assert hashlib.sha256(archive).hexdigest() == "3bbf4ebd7abfe4b58e253a05ebee29ea3fcad8f8f9cf0c3291f24e53c6fdc876"
        entries = struct.iter_unpack("<III13s", archive[2:2 + 25 * struct.unpack_from("<H", archive)[0]])
        size, _, offset, _ = next(e for e in entries if e[3].split(b"\0", 1)[0] == b"N_SETUP.DRV")
        driver = archive[offset:offset + size]
        pose = (0x218200, 0x7b8200, 0xee8)
    else:
        driver = bytearray(0x8423 + 512)
        struct.pack_into("<1024I", driver, 0x62db, *range(1024))
        struct.pack_into("<256h", driver, 0x8423, *range(128, -128, -1))
        path = Path(tmp) / "projection.rsc"
        path.write_bytes(struct.pack("<HIII13s", 1, len(driver), 0, 27, b"N_SETUP.DRV") + driver)
        paths = [str(path)]
        pose = (0, 0, 0)
    lines = subprocess.check_output([probe, *paths], text=True).splitlines()
    quarter = list(struct.unpack_from("<1024I", driver, 0x62db))
    offsets = struct.unpack_from("<256h", driver, 0x8423)
    sine = quarter + quarter[::-1]
    sine += [-v for v in sine]
    expected = [pose]
    for heading in (pose[2], 0, 1024, 2048, 3072, 4095, 4096):
        for delta in offsets:
            angle = (heading + delta) % 4096
            expected.append((angle, sine[(angle + 1024) % 4096], sine[angle]))
    assert [tuple(map(int, line.split())) for line in lines] == expected
