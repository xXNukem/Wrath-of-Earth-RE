"""Compare complete driver traces without publishing the underlying score."""
import csv
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile


def main():
    executable, root = sys.argv[1:]
    reference = Path(root) / "docs/reference/im029a-music.csv"
    with reference.open(encoding="utf-8", newline="") as stream:
        scores = list(csv.DictReader(stream))
    if [row["selector"] for row in scores] != list("012345"):
        raise ValueError("Expected six selectors")
    total = 0
    with tempfile.TemporaryDirectory() as directory:
        subprocess.run([executable, str(Path(root) / "original"), directory], check=True)
        for row in scores:
            selector = row["selector"]
            trace = (Path(directory) / f"T{selector}.RAW").read_bytes()
            if len(trace) != 6 * int(row["writes"]) or hashlib.sha256(trace).hexdigest() != row["sha256"]:
                raise ValueError(f"Different FM sequence for selector {selector}")
            total += len(trace) // 6
    if total != 494138:
        raise ValueError(f"Unexpected write count {total}")
    print(total, "ordered and timestamped writes matched")


if __name__ == "__main__":
    main()
