from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from graphics_synthetic import pack_literals


def piece_bank():
    directory = bytearray()
    data = bytearray()
    for i in range(97):
        start = 97 * 8 + len(data)
        commands = bytes([0, 1, 253, 1, 1, 254, 254, 254, 255])
        directory.extend(struct.pack("<II", start, start + len(commands)))
        data.extend(commands)
        data.extend([0, 255] if 28 <= i <= 30 or 47 <= i <= 61 else [0xa0])
    return directory + data


def write_archive(path, stream):
    sprite = bytes([192, 0]) * 64
    parts = (sprite, bytes(4), stream)
    data = b"\x00\xff".join(pack_literals(part) for part in parts)
    path.write_bytes(struct.pack("<HIII13s", 1, len(data), 0, 27, b"999") + data)


with tempfile.TemporaryDirectory() as temp:
    archive = Path(temp) / "hud.rsc"
    cmd = [sys.argv[1], "--bank", archive]
    bank = piece_bank()
    write_archive(archive, bank)
    subprocess.run(cmd, check=True)
    for position, replacement, error in [
        (4, bytes(4), "offsets"),
        (776, bytes([240]), "vertical run"),
        (776 + 7, bytes([253]), "coverage"),
        (776 + 8, bytes([0]), "commands"),
        (len(bank)-1, b"", "offsets"),
    ]:
        broken = bank[:position] + replacement + bank[position + max(1, len(replacement)):]
        write_archive(archive, broken)
        result = subprocess.run(cmd, capture_output=True, text=True)
        if result.returncode != 1 or error not in result.stderr:
            sys.exit(f"Unexpected result for damaged HUD bank at {position}: {result.stderr}")
