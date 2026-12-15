"""Run comparable AUTO/FOV 100 samples on a Windows desktop."""
import argparse
import csv
import os
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("benchmark", type=Path)
    parser.add_argument("original", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--frames", type=int, default=160)
    args = parser.parse_args()
    cases = [(6, motion, 1, 0, 1) for motion in ("static", "turn", "move", "actors")]
    cases.extend([(6, "turn", 1, 1, 1), (6, "turn", 0, 0, 1), (6, "turn", 1, 0, 0)])
    cases.extend((scale, "turn", 1, 0, 1) for scale in (2, 3, 4, 5, 0))
    with args.output.open("x", encoding="utf-8", newline="") as output:
        writer = csv.writer(output)
        for scale, motion, fullscreen, sync, hud in cases:
            for driver in ("direct3d12", "vulkan", "cpu", "serial"):
                env = os.environ.copy()
                backend = driver if driver in ("cpu", "serial") else "gpu"
                if backend == "gpu":
                    env["SDL_GPU_DRIVER"] = driver
                command = [args.benchmark.resolve(), args.original.resolve(), backend,
                           str(scale), motion, str(fullscreen), str(sync), str(hud),
                           "1", str(args.frames)]
                run = subprocess.run(command, env=env, stdout=subprocess.PIPE,
                                     text=True, check=True)
                header, row = csv.reader(run.stdout.splitlines())
                if row[0] != driver:
                    raise RuntimeError(f"Expected {driver}, measured {row[0]}")
                if not output.tell():
                    writer.writerow(header)
                writer.writerow(row)
                output.flush()


if __name__ == "__main__":
    main()
