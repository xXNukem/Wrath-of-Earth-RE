"""Compare native resources with the RE-005/007 local sample-sheet tool."""
from hashlib import sha256
from io import BytesIO
from pathlib import Path
import struct
import subprocess
import sys

probe, tool_dir = sys.argv[1:]
sys.path.insert(0, tool_dir)
import lib_samples as ref

original = ref.ROOT / "original"
rsc, lib, exe = (original / name for name in ("WOE.RSC", "WOE.LIB", "WOE.EXE"))
archive, library = rsc.read_bytes(), lib.read_bytes()
if sha256(archive).hexdigest() != ref.RSC_HASH or sha256(library).hexdigest() != ref.LIB_HASH:
    sys.exit("Unexpected archive or library revision")
rgb = ref.normal_palette(archive)
dac = bytes((channel * 63 + 127) // 255 for channel in rgb)
for number in range(12):
    name = f"{number:03X}"
    decoded = ref.level_data(archive, name)
    offsets = struct.unpack_from("<256I", decoded, 0x29800)
    stream = BytesIO(subprocess.check_output([probe, rsc, lib, exe, str(number)]))
    if stream.read(768) != dac or stream.read(768) != rgb:
        sys.exit(f"{name}: palette mismatch")
    active = 0
    for slot, offset in enumerate(offsets):
        present = offset != 0xFFFFFFFF
        if stream.read(1) != bytes([present]):
            sys.exit(f"{name}: slot {slot} presence mismatch")
        if not present:
            continue
        active += 1
        if offset % 4096 or offset + 4096 > len(library):
            sys.exit(f"{name}: slot {slot} outside library")
        if number == 0:
            block = library[offset:offset + 4096]
            wall = ref.Image.frombytes("L", (64, 64), block).transpose(ref.Image.Transpose.TRANSPOSE)
            if stream.read(4096) != block or stream.read(4096) != wall.tobytes() or stream.read(4096) != block:
                sys.exit(f"{name}: slot {slot} raw indices or addressing mismatch")
    if stream.read() or (number == 0 and active != 254):
        sys.exit(f"{name}: unexpected inventory")
    print(f"{name}: {active} active slots")
