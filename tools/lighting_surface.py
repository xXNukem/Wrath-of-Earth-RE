"""Analyse the producer's fixed-quad irradiance samples, before palette composition."""
import argparse
import json
import math
import subprocess
from pathlib import Path
from PIL import Image, ImageDraw


def stats(records):
    if not records:
        return {}
    values = sorted(r[0] for r in records)
    jump, interior, a, b = max(records)
    return dict(n=len(records), maximum=jump, p95=values[int(len(values)*.95)],
                mean=round(sum(values)/len(values), 4), above_one=sum(d > 1 for d in values),
                local=round(sum(r[1] for r in records)/len(values), 4),
                worst=[a, b, jump, interior])


def read(folder):
    faces = [list(map(float, s.split())) for s in (folder/'faces.txt').open()]
    data = (folder/'samples.bin').read_bytes()
    if len(data) != len(faces)*75:
        raise ValueError('incomplete RGB lattice')
    return faces, data


def distribution(folder, objects):
    faces, data = read(folder)
    by_type = {tag: [] for tag in ('floor', 'ceiling', 'wall', 'band', 'clear', 'all')}
    chart = Image.new('RGB', (640, 640))
    draw = ImageDraw.Draw(chart)
    for line in (folder/'edges.txt').open():
        k, a, b, axis, jump, gradient = map(int, line.split())
        record = (jump, gradient, a, b)
        by_type['all'].append(record)
        by_type[['floor', 'ceiling', 'wall', 'band'][k]].append(record)
        _, _, x, y, z, u, v, t, rise = faces[a]
        px, py = (x, y+t) if axis else (x+u, y+v)
        dx, dy = (u, v) if axis else (0, t)
        # Predefined negative control. No wall, inset or panel in the
        # two cells on either side or in their one-cell border.
        if k in (0, 1):
            cx, cy = int(px+dx/2), int(py+dy/2)
            if all((i,j) not in objects for j in range(cy-2,cy+2) for i in range(cx-2,cx+2)):
                by_type['clear'].append(record)
            if not k:
                color = (min(255, jump*9), min(255, gradient*20), 43)
                draw.line((5*px, 5*py, 5*(px+dx), 5*(py+dy)), color)
    result = {k:stats(group) for k,group in by_type.items()}
    for value in result.values():
        if value:
            value['xyz'] = faces[value['worst'][0]][2:5]
    return result, chart, faces, data


def plot(old, new, edge):
    plot = Image.new('RGB', (512, 214), '#0e1721')
    pen = ImageDraw.Draw(plot)
    a, b, axis, peak = edge
    def centre_delta(data):
        left = a*75 + (22 if axis else 14)*3
        right = b*75 + (2 if axis else 10)*3
        return max(abs(data[left+c]-data[right+c]) for c in range(3))

    pen.text((6, 2), f'Faces {a}, {b}   VDL-002 edge peak (4 samples) {peak}', 'white')
    pen.text((6, 15), f'Centre profile RGB delta {centre_delta(old)} to {centre_delta(new)}   Dotted VDL-002', 'white')
    pen.line((256,28,256,204),'#eeeecb')
    for data, dashed in [(old,True),(new,False)]:
        for f, x in [(a,12),(b,256)]:
            for c,color in enumerate(['#ff8270','#26ea95','#67a8ff']):
                points=[]
                for i in range(5):
                    u,v = (2,i) if axis else (i,2)
                    value=data[75*f+3*(u+5*v)+c]
                    points.append((x+61*i, 200-165*value/255))
                for (x0,y0),(x1,y1) in zip(points,points[1:]):
                    if dashed:
                        for i in range(0,59,7):
                            pen.line((x0+i,y0+i*(y1-y0)/61,x0+i+2,y0+(i+2)*(y1-y0)/61),color)
                    else:
                        pen.line((x0,y0,x1,y1),color,width=2)
    return plot


def cameras(scene, directory, edge, tools, data, n):
    """Aim from previously passable centres. A wall can still hide the target."""
    x, y = edge
    centres = {tuple(map(int, f['pose'].split()[:2])) for f in scene['frames']}
    poses = []
    def rank(p):
        return abs(math.dist((p[0]+.5, p[1]+.5), (x, y))-1.8), p

    for a, b in sorted(centres, key=rank):
        angle = round(math.atan2(y-(b+.5), x-(a+.5))*2048/math.pi) % 4096
        if all(min(abs(angle-h), 4096-abs(angle-h)) > 520 for _, _, h in poses):
            poses.append((a, b, angle))
        if len(poses) == 3:
            break
    if not poses:
        raise ValueError('Missing reference poses')
    for tag, tool in zip(('previous', 'vortex'), tools):
        folder = directory/tag
        folder.mkdir(parents=True, exist_ok=True)
        (folder/'cameras.txt').write_text(''.join(f'{a} {b} {h}\n' for a, b, h in poses))
        subprocess.run([tool, 'fixed', data, str(n), folder], check=True)
        with (folder/'frames.rgb').open('rb') as raw:
            for i in range(len(poses)):
                for key in ('original', tag):
                    img = Image.frombytes('RGB', (256, 164), raw.read(256*164*3))
                    file = directory/f'{key}-{i}.png'
                    if key == 'original' and tag == 'vortex':
                        with Image.open(file) as previous:
                            if img.tobytes() != previous.tobytes():
                                raise ValueError(f'Original changed for {file}')
                    else:
                        img.save(file)
    return dict(target=edge, poses=poses)


def analyse(args, n):
    name=f'level-{n:02}'
    out=args.output/name
    out.mkdir(exist_ok=True,parents=True)
    objects=set()
    i=0
    source=Image.new('RGB',(128,128))
    for line in (args.inventory/name/'inventory.txt').open():
        row=line.split()
        if row[0]=='cell':
            point=(i%128,i//128)
            shape=int(row[5])
            source.putpixel(point, (200 if shape else 24, 70 if shape else 115, int(row[1])*7%256))
            if shape:
                objects.add(point)
            i+=1
        if row[0]=='panel':
            objects.add((int(row[1]),int(row[2])))
    if i != 16384:
        raise RuntimeError('invalid map dimensions')
    source.resize((640,640),Image.Resampling.NEAREST).save(out/'geometry.png')
    prev, chart, original, old=distribution(args.previous/f'n{n}',objects)
    chart.save(out/'edges-before.png')
    root=args.current/f'n{n}'
    final, chart, faces, data=distribution(root,objects)
    if original != faces:
        raise RuntimeError('fixed geometry changed')
    chart.save(out/'edges.png')
    # Show the previous worst shared open edge, with the same oriented
    # centreline in each version. Values come directly from Map::radiance.
    angles = {}
    a,b,_,_=prev['clear']['worst']
    for line in (args.previous/f'n{n}'/'edges.txt').open():
        k,i,j,axis,peak,_ = map(int,line.split())
        if a==i and b==j:
            plot(old,data,(a,b,axis,peak)).save(out/'curve.png')
            if args.tools:
                _, _, x, y, _, u, _, v, _ = faces[b]
                target = (x + axis*u*.5, y + (1-axis)*v*.5)
                angles = cameras(args.levels[n], args.gallery/'joints'/str(n), target,
                                 args.tools, args.data, n)
            break
    for label,values in [('field',data),('ambient-sky',read(root/'ambient')[1])]:
        grid=Image.new('RGB',(640,640))
        for i,k,x,y,*_ in faces:
            if k==0:
                grid.paste(Image.frombytes('RGB',(5,5),values[int(i)*75:int(i+1)*75]),(int(x)*5,int(y)*5))
        grid.save(out/(label+'.png'))
    result=dict(before=prev,after=final,faces=len(faces),viewpoints=angles)
    (out/'stats.json').write_text(json.dumps(result,indent=2))
    print(n,prev['all']['above_one'],final['all']['above_one'],prev['clear']['above_one'],
          final['clear']['above_one'],final['clear']['n'],final['clear']['maximum'],final['clear']['mean'])
    return result


if __name__ == '__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    for option in ['inventory','previous','current','output']:
        cli.add_argument(option,type=Path)
    cli.add_argument('--tools', nargs=2, type=Path, metavar=('PREVIOUS', 'CURRENT'))
    cli.add_argument('--data', type=Path)
    cli.add_argument('--gallery', type=Path)
    opts=cli.parse_args()
    if opts.tools:
        if not opts.gallery or not opts.data:
            cli.error('--tools needs --gallery and --data')
        opts.levels = json.loads((opts.gallery/'report.json').read_text())
    levels=[analyse(opts,n) for n in range(12)]
    (opts.output/'edges.json').write_text(json.dumps(levels,indent=2))
