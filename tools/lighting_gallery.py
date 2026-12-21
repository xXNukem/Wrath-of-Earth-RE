"""Join the indexed campaign, continuity survey, editor captures and shot traces offline."""
import argparse
import json
from pathlib import Path
from PIL import Image, ImageChops

TRACES = {7: 'Giro', 8: 'Marcha', 9: 'Puerta', 10: 'Disparo', 12: 'Ráfaga',
          14: 'Explosiones', 18: 'Proyectil', 19: 'Bajo lámparas', 20: 'Entrada'}
LINK = '<nav><a style="color:#fdc985" href="surfaces.html">Superficies · Editor · Movimiento · Demos →</a></nav>'


def unpack(path):
    with path.open('rb') as f:
        shape = tuple(map(int, f.readline().split()))
        return Image.frombytes('RGBA', shape, f.read(), 'raw', 'ABGR').convert('RGB')


def traces(root, gallery):
    locations = ['neutral', 'ref', 'final']
    output = gallery/'tracks'
    output.mkdir(exist_ok=True)
    for case in TRACES:
        for i in range(40):
            file = f's-{case}-step-{i}.rgb'
            frames = [unpack(root/f/file) for f in locations]
            if len({im.size for im in frames}) != 1:
                raise ValueError(f'Projection mismatch in {file}')
            frames.append(ImageChops.difference(*frames[1:]).point(lambda c: min(255, c*4)))
            for layer, img in enumerate(frames):
                img.save(output/f'{case}-{i}-{layer}.png')


def inspect(root, item):
    name = item['dir']
    diag = root/'diagnostics'/name
    source = root/'editor-metal'/name
    path = root/'after'/('n'+str(int(name[-2:])))
    scenes = {}
    for entry in json.loads((source/'poses.json').read_text()):
        if 'capture' in entry:
            key = entry['capture'].split('-')[0]
            scenes.setdefault(key, []).append(entry['view'])
    indices = [{'i': x['i'], 'tag': x['tag'], 'pose': x['pose'], 'views': scenes[str(x['i'])]}
               for x in item['frames'] if str(x['i']) in scenes]
    lights = []
    for line in (path/'emitters.txt').read_text().splitlines():
        words = line.split()
        lights.append([words[0], words[1], *map(float, words[6:9]), float(words[10])])
    rgb = {}
    data = (path/'samples.bin').read_bytes()
    for line in (path/'faces.txt').read_text().splitlines():
        index, kind, x, y, *_ = map(float, line.split())
        if kind == 0:
            start = int(index)*75
            rgb[int(y)*128+int(x)] = [int(index), data[start:start+75].hex()]
    (diag/'probes.js').write_text('window.probes='+json.dumps(rgb)+';')
    return dict(name=name, title=item['title'], cameras=indices, lights=lights,
                stats=json.loads((diag/'stats.json').read_text()),
                point=json.loads((source/'points.json').read_text())[0])


def generate(root):
    gallery = root/'gallery'
    items = json.loads((gallery/'report.json').read_text())
    levels = [inspect(root, item) for item in items if item.get('info')]
    if len(levels) != 12:
        raise ValueError('Expected the complete campaign')
    traces(root, gallery)
    for ppm in (root/'tech').glob('room-*.ppm'):
        Image.open(ppm).save(ppm.with_suffix('.png'))
    (gallery/'study.js').write_text('const data='+json.dumps(levels)+';const tracks='+json.dumps(TRACES)+';')
    template = Path(__file__).with_suffix('.html')
    (gallery/'surfaces.html').write_text(template.read_text())
    index = gallery/'gallery.html'
    index.write_text(index.read_text().replace('<!-- surface-study -->', LINK))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root', type=Path)
    generate(parser.parse_args().root)
