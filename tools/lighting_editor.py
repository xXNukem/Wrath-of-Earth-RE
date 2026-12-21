"""Capture the same indexed campaign cameras through the actual editor batch service."""
import argparse
import json
import math
from pathlib import Path
import subprocess

from PIL import Image, ImageChops, ImageStat


def capture(args, n, level):
    directory = args.output / level['dir']
    directory.mkdir(parents=True, exist_ok=True)
    ops = [{'report': 'sources.json'}, {'export': 'unchanged.vlight'}]
    seen = set()
    for scene in level['frames']:
        if scene['tag'] in seen:
            continue
        seen.add(scene['tag'])
        x, y, h = map(int, scene['pose'].split())
        pose = [x + .5, y + .5, .5, h * math.pi / 2048, 0]
        views = ['normal', 'gain']
        if not scene['i']:
            views.extend(['ambient', 'direct', 'sky', 'visibility', 'indirect',
                          'occlusion', 'emission', 'unlit', 'pending'])
        for view in views:
            item = dict(capture=f"{scene['i']}-{view}.png", camera=pose, size=[256, 164],
                        view=view, time=0, spacing=.25)
            if not scene['i'] and view == 'normal':
                item.update(samples='points.json', points=[pose[:3]])
            ops.append(item)
        if len(seen) == 8:
            break
    batch = directory / 'poses.json'
    batch.write_text(json.dumps(ops))
    command = [args.editor, '--isolated', '--game', 'woe_source', args.data.resolve(),
               str(n + 1), '--lighting-batch', batch.resolve()]
    if args.gpu:
        command.append('--gpu')
    with (directory / 'capture.log').open('w') as log:
        subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True)
    changes = (directory / 'unchanged.vlight').read_text().splitlines()
    if len(changes) != 2 or changes[-1] != 'end':
        raise ValueError(f'Unedited level produced deltas in {directory}')
    metrics = {}
    for item in ops[2:]:
        file = item['capture']
        with Image.open(directory / file) as image:
            if image.size != (256, 164):
                raise ValueError(file)
            if args.compare:
                with Image.open(args.compare / level['dir'] / file) as cpu:
                    delta = ImageChops.difference(cpu.convert('RGB'), image.convert('RGB'))
                    metrics[file] = sum(ImageStat.Stat(delta).mean) / 3
    (directory / 'mae.json').write_text(json.dumps(metrics))
    print(n, len(ops)-2, max(metrics.values(), default=0), flush=True)


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('editor', type=Path)
    cli.add_argument('data', type=Path)
    cli.add_argument('reference', type=Path)
    cli.add_argument('output', type=Path)
    cli.add_argument('--gpu', action='store_true')
    cli.add_argument('--compare', type=Path)
    options = cli.parse_args()
    levels = json.loads((options.reference / 'report.json').read_text())
    for number, entry in enumerate(levels[:12]):
        capture(options, number, entry)
