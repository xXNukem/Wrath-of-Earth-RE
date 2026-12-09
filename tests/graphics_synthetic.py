from pathlib import Path
import struct
import subprocess
import sys
import tempfile


def pack_literals(data):
    result = bytearray()
    bits = pending = 0
    for code in [*data, 256]:
        pending = (pending << 9) | code
        bits += 9
        while bits >= 8:
            bits -= 8
            result.append(pending >> bits)
            pending &= (1 << bits) - 1
    if bits:
        result.append(pending << (8 - bits))
    return result


def make_archive(level, pcx):
    start = 2 + 2 * 25
    return (struct.pack("<H", 2) + struct.pack("<III13s", len(level), 0, start, b"000")
            + struct.pack("<III13s", len(pcx), 0, start + len(level), b"H4.PCX") + level + pcx)


def test(root):
    archive, library, exe = (root / name for name in ("sample.rsc", "sample.lib", "sample.exe"))
    decoded = bytearray([255]) * 0x29c00
    struct.pack_into("<I", decoded, 0x29800, 4096)
    decoded.extend(bytes(0x7818))  # Empty level instance directory and payload.
    packed = pack_literals(decoded)
    header = bytearray(128)
    header[:4] = bytes([10, 5, 1, 8])
    struct.pack_into("<HH", header, 8, 319, 239)
    header[65:68] = bytes([1, 64, 1])
    runs, tail = divmod(320 * 240, 63)
    pixels = bytes([255, 7]) * runs + bytes([192 + tail, 9])
    colors = bytes(range(256)) * 3
    pcx = header + pixels + bytes([12]) + colors
    archive.write_bytes(make_archive(packed, pcx))
    ramp = bytes(range(45))
    exe.write_bytes(bytes(0x117c3) + ramp)
    block = bytes((x + 3*y) % 256 for y in range(64) for x in range(64))
    library.write_bytes(bytes(4096) + block)
    cmd = [sys.argv[1], archive, library, exe, "0"]
    dac = bytes(3) + ramp + bytes(c >> 2 for c in colors[48:])
    rgb = bytes((c * 255 + 31) // 63 for c in dac)
    wall = bytes(block[64*x+y] for y in range(64) for x in range(64))
    if subprocess.check_output(cmd) != dac + rgb + b"\1" + block + wall + block + bytes(255):
        sys.exit("Synthetic indices, orientation, slots or palette mismatch")

    def rejects():
        if subprocess.run(cmd, capture_output=True).returncode != 1:
            sys.exit("Malformed fixture accepted or unexpected probe failure")

    for bad in (pcx[:100], header + bytes([255]), header + bytes([192, 0]),
                pcx[:-1], header + pixels + bytes([0]) + colors):
        archive.write_bytes(make_archive(packed, bad))
        rejects()
    archive.write_bytes(make_archive(packed, pcx))
    exe.write_bytes(bytes(0x117c3 + 44))
    rejects()
    exe.write_bytes(bytes(0x117c3) + ramp)
    for length in (8191, 4096):
        library.write_bytes(bytes(length))
        rejects()
    library.write_bytes(bytes(8192))
    struct.pack_into("<I", decoded, 0x29800, 1)
    archive.write_bytes(make_archive(pack_literals(decoded), pcx))
    rejects()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as directory:
        test(Path(directory))
