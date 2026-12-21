"""Local campaign inspection. Keep all generated files under ignored build/."""
import argparse
from collections import Counter, defaultdict
from pathlib import Path
import json
import math
import subprocess

from PIL import Image, ImageDraw, ImageChops, ImageStat


def sheet(path, items, columns=16, size=64):
    if not items:
        return
    width, height = size + 8, size + 18
    board = Image.new('RGB', (columns*width, math.ceil(len(items)/columns)*height), '#242830')
    draw = ImageDraw.Draw(board)
    for n, (key, tile) in enumerate(items.items()):
        x, y = n % columns * width, n // columns * height
        image = tile.resize((size, size*tile.height//tile.width), Image.Resampling.NEAREST)
        board.paste(image, (x, y), image)
        draw.text((x, y+size), str(key), fill='white')
    board.save(path)


def script_changes(path):
    """Walk both sides of each DOS branch. Unknown operand values stay null."""
    code = path.read_bytes()
    actions, expressions, changes = set(), set(), []
    affected = {3:'A3', 6:'chain', 8:'panel', 10:'phase', 11:'floor', 13:'A0',
                14:'floors', 16:'ambient', 23:'move', 30:'digits', 47:'appearances',
                48:'A3', 49:'frame', 53:'face'}
    arity = {
        0: (4,5,0x21,0x23,0x28,0x2a,0x36,0x38),
        1: (9,0x1b,0x1c,0x1d,0x20,0x22,0x24,0x26,0x27,0x29,0x2e,0x34,0x37),
        2: (6,7,8,10,0x16,0x18,0x2b,0x31,0x32),
        3: (2,3,11,12,13,0x13,0x17,0x19,0x1a,0x2d,0x30,0x35),
        4: (0x1f,0x2c), 5: (14,16,0x14,0x1e,0x25,0x2f), 7: (0x15,),
    }
    sizes = {op:n for n, group in arity.items() for op in group}

    def word(at):
        return code[at] | code[at+1]<<8

    def expression(at, depth=0):
        if depth>64:
            raise ValueError('Excessive nesting')
        expressions.add(at)
        op = code[at]
        if op==0:
            return at+2,code[at+1]
        if op==16:
            return at+3,word(at+1)
        if op>28:
            raise ValueError(f'Unsupported expression at {at:x}')
        count = (0 if op in (13,17,18,19,20) else 1 if op in (14,22,23,25,26,28)
                 else 3 if op==11 else 4 if op==15 else 2)
        at += 5 if op in (2,3) else 1
        for _ in range(count):
            at,_ = expression(at,depth+1)
        return at,None

    todo = [word(i) for i in range(0,22,2) if word(i)]
    while todo:
        at = todo.pop()
        if at==65535 or at in actions:
            continue
        actions.add(at)
        op = code[at]
        if op==0:
            todo.extend([word(at+1),word(at+3),expression(at+5)[0]])
        elif op==1:
            todo.append(word(at+1))
            todo.extend(word(i) for i in range(at+3,at+515,2))
            expression(at+515)
        elif op!=4:
            args = []
            cursor = at+1
            for _ in range(sizes[op]):
                cursor,value = expression(cursor)
                args.append(value)
            if op in affected:
                changes.append(dict(offset=at, op=hex(op), effect=affected[op], operands=args))
            todo.append(cursor)
    return dict(actions=len(actions), expressions=len(expressions), changes=changes)


def classify(records, textures, banks, bindings, lights, images, level, unique):
    reasons = {
        'floor': 'No luminous fixture confirmed in floor pattern',
        'ceiling': 'No confirmed overhead emitter, including sky and specular highlights',
        'wall': 'No exposed active fixture confirmed, including metal, signs and unlit variants',
        'panel': 'No powered face confirmed in current pose and material',
        'band': 'Exterior trim without a confirmed luminous element',
        'sprites': 'Prop or animation without a confirmed light source',
    }
    refs = defaultdict(list)
    for i, cell in enumerate(records['cell']):
        for name, slot in [('floor', cell[1]), ('ceiling', cell[2])]:
            refs[name, slot].append([i%128, i//128])
        for offset, name in enumerate(('wall', 'band')):
            for side, slot in enumerate(cell[10+offset::2]):
                if slot >= 0:
                    refs[name, slot].append([i%128, i//128, side])
    for x, y, orientation, mode, lo, hi, *_ in records['panel']:
        if mode & 63 != 6:
            for k in range(8 if mode & 63 == 4 else 1):
                refs['panel', lo+256*hi+k].append([x, y, orientation, mode, k])
    for x, y, base, phase, count, _ in records['placement']:
        for i in (range(base,base+count) if count>1 else [base+phase]):
            refs['sprites', i].append([x/65536, y/65536, base, count])
    accepted = defaultdict(list)
    for light in lights:
        name = light['family'].lower()
        at = int(light['y'])*128 + int(light['x'])
        light['drive'] = ('animated' if name == 'sprite' and light['animated'] else
                          'dynamic' if light['animated'] or (light['followsCell'] and records['cell'][at][0]>=32)
                          else 'static')
        if name != 'aperture':
            family = {'sprite':'sprites','viewport':'wall'}.get(name,name)
            accepted[family, light['resource']].append(light['id'])
    pages = {}
    candidates = []
    for (name, slot), coordinates in sorted(refs.items()):
        index = slot//4 if name == 'band' else slot
        if name == 'sprites':
            tile = banks[name][slot]
            block = index
        elif index in textures:
            tile = textures[index].copy()
            if name != 'floor':
                tile.info['transparency'] = 0
            tile = tile.convert('RGBA')
            if name == 'band':
                x = slot%4*16
                tile = tile.crop((x,0,x+16,64))
            if name not in ('ceiling','floor'):
                tile = tile.transpose(Image.Transpose.TRANSPOSE)
            block = bindings[index]
        else:
            continue
        selected = accepted[name, block]
        mask = tile.getchannel('A')
        lum = tile.convert('L')
        moment = ImageStat.Stat(lum,mask)
        if not moment.count[0]:
            continue
        sat = ImageStat.Stat(tile.convert('RGB').convert('HSV').getchannel('S'),mask)
        bright = ImageChops.multiply(lum.point(lambda p: 255 if p>=160 else 0),mask)
        box = bright.getbbox()
        if selected or box:
            key = f"{name[0]}{slot}/{block}"
            if selected:
                pages[key] = tile
                unique['emissive'][f'{level}-{key}'] = tile
            candidates.append(dict(family=name,slot=slot,resource=block,locations=coordinates,
                                   brightness=round(moment.mean[0],1),contrast=round(moment.stddev[0],1),
                                   saturation=round(sat.mean[0],1),bright_bounds=box,accepted=selected,
                                   decision='See emitter identifiers' if selected else reasons[name],
                                   confidence='catalogue' if selected else 'low'))
    sheet(images/'emissive.png',pages)
    return candidates


def menus(directory):
    with (directory/'menus.rgb').open('rb') as raw:
        for language in ('en','es'):
            for mode in ('original','vortex'):
                image=Image.frombytes('RGB',(320,240),raw.read(320*240*3))
                image.save(directory/f'{language}-{mode}.png')


def inventory(level, directory, unique):
    records = defaultdict(list)
    with (directory/'inventory.txt').open() as stream:
        title = next(stream)[6:].strip()
        for line in stream:
            family, *fields = line.split()
            records[family].append(list(map(int, fields)))
    images = directory/'emitters'
    images.mkdir(exist_ok=True)
    with (directory/'indexed.bin').open('rb') as stream:
        palette = stream.read(768)

        def read_tile():
            tile = Image.frombytes('P', (64, 64), stream.read(4096))
            tile.putpalette(palette)
            return tile

        textures = {slot: read_tile() for slot, block in records['texture']}
        banks = {name: [read_tile() for _ in range(records[name][0][0])] for name in ('sprites', 'common')}
        assert not stream.read(1)
    bindings = dict(records['texture'])
    groups = defaultdict(dict)
    for i, cell in enumerate(records['cell']):
        for family, slot in [('floor', cell[1]), ('ceiling', cell[2])]:
            groups[family][slot] = 0
        for slot in cell[10::2]:
            if slot >= 0:
                groups['wall'][slot] = 0
        for block in cell[11::2]:
            if block >= 0:
                groups['band'][block] = 0
    for p in records['panel']:
        if p[3] & 63 != 6:
            for k in range(8 if p[3] & 63 == 4 else 1):
                groups['panel'][p[4]+256*p[5]+k] = 0
    groups['slots'] = dict.fromkeys(bindings)
    for family, slots in groups.items():
        page = {}
        for key in sorted(slots):
            slot = key//4 if family == 'band' else key
            if slot not in textures:
                continue
            tile = textures[slot].copy()
            if family != 'floor':
                tile.info['transparency'] = 0
            tile = tile.convert('RGBA')
            if family == 'band':
                x = key%4*16
                tile = tile.crop((x,0,x+16,64))
            if family not in ('floor', 'ceiling'):
                tile = tile.transpose(Image.Transpose.TRANSPOSE)
            code = str(bindings[slot]) + ('.'+str(key%4) if family == 'band' else '')
            page[f'{key}/{code}'] = tile
            unique[family][code] = tile
        sheet(images/f'{family}.png', page)
    for name, tiles in banks.items():
        for i, tile in enumerate(tiles):
            tile.info['transparency'] = 0
        banks[name] = [tile.convert('RGBA') for tile in tiles]
        sheet(images/f'{name}.png', dict(enumerate(banks[name])))
    pages = defaultdict(dict)
    for x, y, base, phase, count, random in records['placement']:
        for i in (range(base,base+count) if count>1 else [base+phase]):
            family = 'animation' if count>1 else 'decor'
            tile = banks['sprites'][i]
            pages[family][i] = tile
            unique[family].setdefault(tile.tobytes(), (f'{level}-{i}', tile))
    for family, page in pages.items():
        sheet(images/f'{family}.png', dict(sorted(page.items())))
    print(level, title, len(textures), len(banks['sprites']), len(records['placement']),
          len(records['panel']), {k: len(v) for k,v in groups.items()},flush=True)
    lights = emitters(directory)
    candidates = classify(records,textures,banks,bindings,lights,images,level,unique)
    menus(directory)
    script = script_changes(directory/'script.bin')
    scripted = defaultdict(set)
    page = {}
    for change in script['changes']:
        op = change['effect']
        first,*_,slot = change['operands']
        if op in ('frame','move'):
            scripted['Sprite'].add(first)
        elif op=='panel':
            scripted['Panel'].add(first)
        elif op=='face':
            scripted['Wall'].add(first)
        if op=='frame' and slot is not None:
            page[f'S{slot}'] = banks['sprites'][slot]
        if op in ('panel','face','floor','floors') and slot in bindings:
            tile = textures[slot].copy()
            if op in ('panel','face'):
                tile.info['transparency'] = 0
                tile = tile.transpose(Image.Transpose.TRANSPOSE)
            code = bindings[slot]
            change['LIB'] = code
            page[f'T{code}'] = tile.convert('RGBA')
    for key, tile in page.items():
        name = f'{level}-{key}' if key.startswith('S') else key
        unique['scripted'][name] = tile
    sheet(images/'scripted.png', page)
    for light in lights:
        instance = light['instance']
        family = light['family']
        if family in ('Wall','Viewport'):
            instance = records['cell'][instance//4][3]
            family = 'Wall'
        if instance in scripted[family] and light['drive']=='static':
            light['drive']='dynamic'
    # Persist per-frame visual evidence even for phases that start off.
    cycles = {}
    for _,_,base,_,count,_ in records['placement']:
        if count<=1 or base in cycles:
            continue
        phases = banks['sprites'][base:base+count]
        bright = [ImageChops.multiply(frame.convert('L').point(lambda p:255 if p>=160 else 0),
                                      frame.getchannel('A')) for frame in phases]
        overlap = bright[0]
        for frame in bright[1:]:
            overlap = ImageChops.darker(overlap,frame)
        cycles[base] = dict(phase_area=[mask.histogram()[255] for mask in bright],
                            persistent=overlap.histogram()[255])
    records['cycles']=cycles
    return dict(script=script,emitters=lights,candidates=candidates,level=level, title=title, dimensions=[128,128], cells=len(records['cell']),
                ambient=Counter(r[0] for r in records['cell']), materials={k:sorted(v) for k,v in groups.items()},
                **records)


def emitters(directory):
    fields = 'id type family resource instance animated x y z yaw radius power red green blue followsCell'.split()
    result = []
    for line in (directory/'emitters.txt').read_text().splitlines():
        row = dict(zip(fields,line.replace('tube bank','tubes').split()))
        for key in fields[3:]:
            row[key] = int(row[key]) if key in fields[3:6] or key == 'followsCell' else float(row[key])
        row['reason'] = {'Wall':'exposed wall face', 'Ceiling':'overhead fixture',
                         'Panel':'enabled panel material', 'Sprite':'decoded frame match',
                         'Aperture':'covered edge facing sky', 'Viewport':'panorama depicted on wall'}[row['family']]
        row['confidence'] = 'medium' if row['type'] in ('core','tank','terminal','display') else 'high'
        result.append(row)
    assert len({r['id'] for r in result}) == len(result)
    return result


def positions(data):
    valid = {r[0] for r in data['open']}
    lights = data['emitters']
    views = {}
    groups = []
    pending = valid.copy()
    neighbors = {}
    for i in valid:
        neighbors[i] = [j for j in (i-128,i-1,i+1,i+128) if j in valid and abs(i%128-j%128)<=1]
    while pending:
        start = min(pending)
        pending.remove(start)
        region = [start]
        for i in region:
            for j in neighbors[i]:
                if j in pending:
                    pending.remove(j)
                    region.append(j)
        groups.append(region)
    def aim(i, x, y, tag):
        if i not in valid:
            return
        a,b = i%128,i//128
        heading = round(math.atan2(y-b-.5,x-a-.5)*2048/math.pi)%4096
        views.setdefault((a,b,heading),tag)
    def target(x,y,label):
        choices = []
        for dx,dy in ((2,0),(0,2),(-2,0),(0,-2),(1,1),(-1,1),(1,-1),(-1,-1),(1,0),(-1,0),(0,1),(0,-1)):
            a,b = int(x)+dx,int(y)+dy
            i = b*128+a
            if 0<=a<128 and i in valid and all(
                    data['cell'][int(y+(b+.5-y)*t/4)*128+int(x+(a+.5-x)*t/4)][4] not in (1,2,3)
                    for t in (1,2,3)):
                choices.append(i)
        if choices:
            aim(choices[0],x,y,label)
    used = set()
    for r in sorted(lights,key=lambda r:-r['power']):
        x,y = r['x'],r['y']
        key = (int(x)//5,int(y)//5,r['type'])
        if key not in used:
            target(x,y,r['type'])
            used.add(key)
    for p in data['panel']:
        key = (p[0]//10,p[1]//10,'panel')
        if key not in used:
            target(p[0]+.5,p[1]+.5,'panel')
            used.add(key)
    zones = defaultdict(list)
    for n, region in enumerate(groups):
        for i in region:
            zones[n,i%128//8,i//128//8].append(i)
    for zone in zones.values():
        i = zone[len(zone)//2]
        directions = neighbors[i]
        j = max(directions or [i],key=lambda j:len(neighbors[j]))
        label = 'corridor' if len(directions)==2 else 'junction' if len(directions)==3 else 'room'
        aim(i,j%128+.5,j//128+.5,label if data['cell'][i][2] else 'exterior')
    data['components'] = groups
    data['corridors'] = [i for i in sorted(valid) if len(neighbors[i])==2]
    return views


def maps(directory,data,seen):
    folder = directory/'maps'
    folder.mkdir(exist_ok=True)
    valid = {r[0] for r in data['open']}
    for name in ('ambient','coverage','emitters'):
        tile = Image.new('RGB',(128,128),'#12151f')
        for i in valid:
            a = data['cell'][i][0]
            c = '#314253'
            if name=='ambient':
                c = (255-a%16*15,)*3 if a<32 else '#ff964a'
            if name=='coverage':
                c = '#28b6ae' if i in seen else '#ca5745'
            tile.putpixel((i%128,i//128),Image.new('RGB',(1,1),c).getpixel((0,0)))
        tile = tile.resize((640,640),Image.Resampling.NEAREST)
        if name=='emitters':
            draw = ImageDraw.Draw(tile)
            for e in data['emitters']:
                a,b=e['x']*5,e['y']*5
                draw.ellipse((a-2,b-2,a+2,b+2),fill=tuple(int(255*e[k]) for k in ('red','green','blue')))
        tile.save(folder/f'{name}.png')


def review(args,n,directory,data,views):
    for name in ('original','vortex','comparisons'):
        (directory/name).mkdir(exist_ok=True)
    (directory/'cameras.txt').write_text(''.join(f'{x} {y} {h}\n' for x,y,h in views))
    subprocess.run([args.binary,'review',args.original,str(n),directory],check=True)
    seen = set()
    frames = []
    with (directory/'frames.rgb').open('rb') as raw:
        for i,line in enumerate((directory/'views.txt').read_text().splitlines()):
            x,y,h,*observed = map(int,line.split())
            seen.update(observed)
            pair = Image.new('RGB',(512,164))
            images = []
            for side,mode in enumerate(('original','vortex')):
                image = Image.frombytes('RGB',(256,164),raw.read(256*164*3))
                image.save(directory/mode/f'{i}.png',compress_level=1)
                pair.paste(image,(side*256,0))
                images.append(image)
            pair.save(directory/'comparisons'/f'{i}.png',compress_level=1)
            diff = ImageChops.difference(*images)
            delta = sum(ImageStat.Stat(diff).mean)/3
            changed = 256*164-ImageChops.lighter(ImageChops.lighter(*diff.split()[:2]),diff.split()[2]).histogram()[0]
            nearby = [f"{e['type']} {e['family']} {e['resource']}" for e in data['emitters']
                      if math.hypot(x+.5-e['x'],y+.5-e['y'])<=3.5]
            frames.append(dict(i=i,x=x+.5,y=y+.5,h=h,tag=views.get((x,y,h),'coverage'),near=nearby,
                               delta=round(delta,3),changed=changed))
        assert not raw.read(1) and len(frames)>=len(views)
    (directory/'frames.rgb').unlink()
    maps(directory,data,seen)
    data['unobserved'] = sorted({r[0] for r in data['open']}-seen)
    data['coverage'] = round(100*len(seen)/len(data['open']),1)
    frames.sort(key=lambda f:-f['delta'])
    print('views',len(frames),'observed',data['coverage'],'max',frames[0]['delta'],flush=True)
    return frames


def montage(root,report):
    for page in range(2):
        poster=Image.new('RGB',(1050,6*190),'#10141c')
        draw=ImageDraw.Draw(poster)
        for row,level in enumerate(report[page*6:page*6+6]):
            frames=level['frames']
            first=frames[0]
            other=next((f for f in frames if f['tag']!=first['tag'] and
                        math.hypot(f['x']-first['x'],f['y']-first['y'])>6),frames[len(frames)//2])
            for col,f in enumerate((first,other)):
                path=root/level['dir']/'comparisons'/f"{f['i']}.png"
                poster.paste(Image.open(path),(col*525,row*190+21))
                draw.text((col*525,row*190+3),f"{level['dir']} #{f['i']} {f['tag']}   {f['x']},{f['y']}  dRGB {f['delta']}",fill='white')
        poster.save(root/f'proof-{page}.png')


def gallery(root, report):
    template = Path(__file__).with_suffix('.html').read_text(encoding='utf-8')
    content = json.dumps(report).replace('<', r'\u003c')
    (root/'gallery.html').write_text(template.replace('__REPORT__',content),encoding='utf-8')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=['audit','review'])
    parser.add_argument('--level', type=int, choices=range(12))
    parser.add_argument('--binary', default='build/vdl2/woe_lighting')
    parser.add_argument('--original', default='original')
    parser.add_argument('--output', type=Path, default=Path('build/vdl2/review'))
    args = parser.parse_args()
    unique = defaultdict(dict)
    report=[]
    for n in range(12) if args.level is None else [args.level]:
        directory = args.output/f'level-{n:02}'
        subprocess.run([args.binary,'audit',args.original,str(n),directory],check=True)
        data = inventory(n,directory,unique)
        views=positions(data)
        frames=[]
        if args.mode=='review':
            frames=review(args,n,directory,data,views)
        else:
            maps(directory,data,set())
        report.append(dict(dir=directory.name,title=data['title'],frames=frames,coverage=data.get('coverage'),
                           lights=len(data['emitters']),types=Counter(r['type'] for r in data['emitters']),
                           active=sum(r['power']>0 for r in data['emitters']),
                           sources=Counter(r['drive'] for r in data['emitters']),
                           textures=len(data['texture']),sprites=data['sprites'][0][0],
                           components=len(data['components']),valid=len(data['open']),
                           unseen=len(data.get('unobserved',[]))))
        (directory/'audit.json').write_text(json.dumps(data))
    if args.mode=='review':
        montage(args.output,report)
        gallery(args.output,report)
        (args.output/'report.json').write_text(json.dumps(report))
    for family, tiles in unique.items():
        if family in ('animation','decor'):
            tiles = dict(tiles.values())
        elif family not in ('emissive','scripted'):
            tiles = dict(sorted(tiles.items(),key=lambda entry:float(entry[0])))
        print(family,len(tiles))
        sheet(args.output/f'{family}.png',tiles,18,54)


if __name__ == '__main__':
    main()
