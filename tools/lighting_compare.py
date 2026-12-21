"""Re-render the archived campaign cameras and compare three indexed scenes offline."""
import argparse
from collections import Counter
import json
import math
from pathlib import Path
import shutil
import subprocess
from PIL import Image, ImageChops, ImageDraw, ImageStat

WORLD=(256,164)
PRESENT=(640,480)
LAYERS={'Ambiente':'a','Cielo y aperturas':'s','Fuentes':'f','Rebote':'asi','Oclusión':'aso',
        'Visibilidad':'fv','Test magenta':'t','Sin sombras directas':'asfx','Pendientes':'asfp',
        'Intensidad ×10':'f','Radio ×1.6':'f','Aislada':'fs'}


def metrics(a,b):
    diff=ImageChops.difference(a,b)
    def maximum(im):
        r,g,blue=im.split()
        return ImageChops.lighter(ImageChops.lighter(r,g),blue).histogram()
    count=b.width*b.height
    n=count-maximum(diff)[0]
    db=maximum(b)
    y=b.convert('L')
    h=y.histogram()
    st=ImageStat.Stat(y)
    u=ImageStat.Stat(diff)
    mad=sum(u.mean)/3
    return dict(pct=round(100*n/count,3),rgb=round(mad,3),y=round(st.mean[0],2),
                dy=round(st.mean[0]-ImageStat.Stat(a.convert('L')).mean[0],2),
                histogram=[sum(h[i:i+32]) for i in range(0,256,32)],
                sigma=round(st.stddev[0],2),spatial=round(ImageStat.Stat(diff.convert('L')).stddev[0],2),
                black=db[0],clip=db[255],
                grade='sin cambios' if n==0 else 'mínima' if mad<2 else 'moderada' if mad<7
                else 'perceptible' if mad<30 else 'revisar exceso')


def components(area):
    area=set(area)
    groups=[]
    while area:
        todo=[area.pop()]
        group=[]
        while todo:
            i=todo.pop()
            group.append(i)
            for j in (i+1,i-1,i-128,i+128):
                if j in area and abs(i%128-j%128)<=1:
                    area.remove(j)
                    todo.append(j)
        groups.append(group)
    return groups


def maps(d,ref,scene,lights):
    folder=d/'maps'
    folder.mkdir(exist_ok=True)
    for name in ['coverage','ambient']:
        shutil.copyfile(ref/'maps'/(name+'.png'),folder/(name+'.png'))
    cells={int(l.split()[1]) for l in (ref/'inventory.txt').open() if l.startswith('open ')}
    inside={i for i in cells if scene[i][1]==0}
    outside={i for i in cells if scene[i][1]==1}
    groups=components(cells)
    def grid(name,colors):
        out=Image.new('RGB',(128,128))
        for i,col in colors.items():
            out.putpixel((i%128,i//128),col)
        out.resize((640,640),Image.Resampling.NEAREST).save(folder/(name+'.png'))
    grid('exposure',{i:(int(210*v[1]),int(90+135*v[1]),180) for i,v in scene.items()})
    grid('radiance',{i:tuple((v[3]>>k)&255 for k in (16,8,0)) for i,v in scene.items()})
    grid('zones',{i:(55,91,129) if i in inside else (241,182,89) if i in outside else (165,108,210)
                  for i in cells})
    grid('components',{i:tuple(70+(j*k)%185 for k in (47,73,137)) for j,g in enumerate(groups,1) for i in g})
    for name,exterior in [('portals',True),('sources',False)]:
        image=Image.open(folder/'zones.png').convert('RGB').point(lambda c:c//3)
        draw=ImageDraw.Draw(image)
        for src in lights:
            if (src['kind'] in ('Aperture','Viewport'))!=exterior:
                continue
            x,y,r=src['x']*5,src['y']*5,src['radius']*5
            draw.ellipse((x-r,y-r,x+r,y+r),outline=src['color'])
            draw.ellipse((x-2,y-2,x+2,y+2),fill=src['color'])
        image.save(folder/(name+'.png'))
    return dict(inside=len(inside),outside=len(outside),partial=len(cells-inside-outside),
                connected=len(groups),rooms=len(components(inside)),outdoors=len(components(outside)))


def emitters(path):
    lights=[]
    for line in path.open():
        code,*kind,family,resource,ordinal,animated,x,y,z,yaw,r,power,r1,g,b,follows=line.split()
        lights.append(dict(id=code,type=' '.join(kind),kind=family,ref=int(resource),x=float(x),y=float(y),
                           z=float(z),power=float(power),radius=float(r),yaw=float(yaw),
                           color=tuple(round(float(c)*255) for c in (r1,g,b))))
    return lights


def rgb(path,size):
    return Image.frombytes('RGB',size,path.read_bytes())


def campaign(n,old,args):
    ref=args.reference/old['dir']
    d=args.output/old['dir']
    previous=args.previous/old['dir'] if args.previous else ref
    prior=json.loads((previous/'analysis.json').read_text())['frames'] if args.previous else None
    d.mkdir(parents=True,exist_ok=True)
    records=sorted(old['frames'],key=lambda f:f['i'])
    poses=[' '.join(l.split()[:3]) for l in (ref/'views.txt').open()]
    (d/'cameras.txt').write_text('\n'.join(poses)+'\n')
    if not args.reuse:
        subprocess.run([args.tool,'fixed',args.data,str(n),d],check=True)
    if (d/'views.txt').exists():
        for directory in (ref,d):
            rows=[list(map(int,l.split())) for l in (directory/'views.txt').open()]
            assert len(rows)==len(poses)
            observed=set(i for row in rows for i in row[3:])
            if directory==ref:
                baseline=observed
            elif observed!=baseline and not args.previous:
                raise RuntimeError(f'Coverage changed at {n}')
            elif observed!=baseline:
                # A changed transmission mask can legitimately change centre
                # visibility. Keep the paired cameras and audit new gaps separately.
                print(n, 'visibility changes', sorted(baseline-observed), sorted(observed-baseline), flush=True)
    scene={}
    for l in (d/'environment.txt').open():
        i,selector,sky,ambient,gain,refl=l.split()
        scene[int(i)]=(int(selector),float(sky),int(ambient),int(gain),int(refl))
    lights=emitters(d/'emitters.txt')
    counts=Counter(l['kind'] for l in lights)
    info=maps(d,ref,scene,lights)
    counts['fixtures']=len(lights)-counts['Aperture']-counts['Viewport']
    info.update(counts)
    info.update(cache=(d/'cache.txt').read_text().split(),coverage=old.get('coverage'))
    if not info['coverage']:
        info['coverage']=json.load((ref/'audit.json').open())['coverage']
    if args.previous:
        cells={int(l.split()[1]) for l in (ref/'inventory.txt').open() if l.startswith('open ')}
        info.update(lost=sorted(baseline-observed), gained=sorted(observed-baseline),
                    observed=len(observed), total=len(cells), coverage=100*len(observed)/len(cells))
        missing=sorted(cells-observed)
        chart=Image.new('RGB',(128,128))
        for cell in cells:
            chart.putpixel((cell%128,cell//128),(72,192,171) if cell in observed else (255,82,28))
        chart.resize((640,640),Image.Resampling.NEAREST).save(d/'maps'/'coverage.png')
        if missing:
            extra=d/'additional'
            extra.mkdir(exist_ok=True)
            (extra/'cameras.txt').write_text(''.join(f'{i%128} {i//128} 0\n' for i in missing))
            subprocess.run([args.tool,'fixed',args.data,str(n),extra],check=True)
            visited={int(i) for l in (extra/'views.txt').open() for i in l.split()[3:]}
            if not set(missing)<=visited:
                raise RuntimeError('Unconfirmed additional poses')
            info['additional']=missing
            with (extra/'frames.rgb').open('rb') as raw:
                for i in missing:
                    for m in ['original','vortex']:
                        Image.frombytes('RGB',WORLD,raw.read(256*164*3)).save(extra/f'{i}-{m}.png')
    for name in ['original','previous','vortex','difference','layers']:
        (d/name).mkdir(exist_ok=True)
    frames=[]
    with (d/'frames.rgb').open('rb') as raw:
        for i,f in enumerate(records):
            assert f['i']==i and poses[i]==f"{int(f['x'])} {int(f['y'])} {f['h']}"
            a,b=[Image.frombytes('RGB',WORLD,raw.read(256*164*3)) for _ in range(2)]
            if ImageChops.difference(a,Image.open(ref/'original'/f'{i}.png')).getbbox():
                raise RuntimeError(f"Original changed at {n}/{i}")
            for name,src in [('original','original'),('previous','vortex')]:
                dest=d/name/f'{i}.png'
                source=(previous if name=='previous' else ref)/src/dest.name
                if not dest.exists() or args.previous:
                    shutil.copyfile(source,dest)
            if args.previous:
                delta=ImageChops.difference(Image.open(d/'previous'/dest.name),b)
                (d/'revision').mkdir(exist_ok=True)
                delta.point(lambda c:min(255,4*c)).save(d/'revision'/dest.name,compress_level=1)
            b.save(d/'vortex'/f'{i}.png',compress_level=1)
            ImageChops.difference(a,b).point(lambda c:min(255,4*c)).save(d/'difference'/f'{i}.png',compress_level=1)
            local=[f"{l['type']} {l['ref']} #{l['id']}" for l in lights
                   if (f['x']-l['x'])**2+(f['y']-l['y'])**2<=max(l['radius'],2)**2]
            frames.append(dict(i=i,pose=poses[i],tag=f['tag'],near=local,previous=prior[i]['rgb'] if prior else f['delta'],
                               environment=scene[int(f['y'])*128+int(f['x'])],**metrics(a,b)))
        assert not raw.read(1)
    ids=[old['frames'][0]['i'],next((f['i'] for f in old['frames'] if f['tag']=='exterior'),0)]
    windows=[f['i'] for f in frames if any('viewport' in e for e in f['near'])]
    ids+=windows[:2]
    if n==7:
        ids+=[32,36,39]
    choices=[]
    with (d/'layers.txt').open('w') as script:
        for i in dict.fromkeys(ids):
            x,y,h=map(int,poses[i].split())
            closest=min(lights,key=lambda l:(l['x']-x-.5)**2+(l['y']-y-.5)**2)
            for label,flags in LAYERS.items():
                target=closest['id'] if label=='Aislada' else 0
                print(poses[i],flags,10 if '×10' in label else 1,1.6 if '×1.6' in label else 1,target,file=script)
                choices.append((i,label))
    if not args.no_layers:
        subprocess.run([args.tool,'diagnose',args.data,str(n),d],check=True)
        with (d/'layers.rgb').open('rb') as raw:
            entries=(d/'diagnostics.txt').read_text().splitlines()
            for k,(i,label) in enumerate(choices):
                a=Image.open(d/'original'/f'{i}.png')
                b=Image.frombytes('RGB',WORLD,raw.read(256*164*3))
                b.save(d/'layers'/f'{k}.png')
                frames[i].setdefault('layers',{})[label]=dict(i=k,cache=entries[k],**metrics(a,b))
    info.update(grades=Counter(f['grade'] for f in frames),mean=round(sum(f['rgb'] for f in frames)/len(frames),3))
    print(n,len(frames),info['mean'],info['grades'],flush=True)
    entry=dict(dir=d.name,title=old['title'],frames=frames,info=info,lights=lights)
    (d/'analysis.json').write_text(json.dumps(entry))
    return entry


def sequence(output,previous,current):
    results=[]
    for p in sorted(current.glob('*-dos-0.rgb')):
        name=p.name.split('-')[0]
        dest=output/name
        dest.mkdir(exist_ok=True)
        frames=[]
        for i,q in enumerate(sorted(current.glob(name+'-dos-*.rgb'),key=lambda f:int(f.stem.split('-')[-1]))):
            t=int(q.stem.split('-')[-1])
            versions=[]
            for tag,root,kind in [('original',current,'dos'),('previous',previous,'lit'),('vortex',current,'lit')]:
                (dest/tag).mkdir(exist_ok=True)
                file=root/f'{name}-{kind}-{t}.rgb'
                image=rgb(file,PRESENT)
                image.save(dest/tag/f'{i}.png',compress_level=1)
                versions.append(rgb(file.with_suffix('.world'),WORLD))
            for ext in ('.rgb','.world'):
                assert q.with_suffix(ext).read_bytes()==(previous/q.with_suffix(ext).name).read_bytes()
            a,prior,b=versions
            neutral=rgb(file.with_suffix('.neutral'),PRESENT)
            weapon=metrics(neutral,image)
            calm=rgb(file.with_suffix('.calm'),WORLD)
            combat=metrics(calm,b)
            (dest/'combat').mkdir(exist_ok=True)
            ImageChops.difference(calm,b).point(lambda c:min(255,c*4)).save(dest/'combat'/f'{i}.png')
            exterior=ImageChops.difference(Image.open(dest/'original'/f'{i}.png'),image)
            ImageDraw.Draw(exterior).rectangle((64,14,575,341),fill=0)
            if exterior.getbbox():
                raise RuntimeError(f'HUD outside visor changed at {name}/{t}')
            (dest/'neutral').mkdir(exist_ok=True)
            neutral.save(dest/'neutral'/f'{i}.png',compress_level=1)
            (dest/'difference').mkdir(exist_ok=True)
            ImageChops.difference(Image.open(dest/'original'/f'{i}.png'),image).point(lambda c:min(255,c*4)).save(dest/'difference'/f'{i}.png')
            frames.append(dict(i=i,pose=f'tick {t}',tag=name,near=[],weapon=weapon,combat=combat,hudOutside=0,previous=metrics(a,prior)['rgb'],
                               temporal=metrics(last,b)['rgb'] if i else 0,**metrics(a,b)))
            last=b
        results.append(dict(dir=name,title=(name[4:]+' · disparo' if name.startswith('fire') else '000 · '+name),frames=frames))
    return results


def main():
    cli=argparse.ArgumentParser()
    cli.add_argument('tool',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('reference',type=Path)
    cli.add_argument('output',type=Path)
    cli.add_argument('--previous', type=Path, help='VDL-002 campaign analysis to compare with VDL-003')
    cli.add_argument('--reuse',action='store_true',help='Use existing fixed frames.rgb')
    cli.add_argument('--resume',action='store_true',help='Use existing per-level analysis')
    cli.add_argument('--no-layers',action='store_true')
    cli.add_argument('--sequences',type=Path,nargs=2,metavar=('PREVIOUS','CURRENT'))
    args=cli.parse_args()
    levels=[]
    for n,old in enumerate(json.load((args.reference/'report.json').open())):
        cached=args.output/old['dir']/'analysis.json'
        levels.append(json.load(cached.open()) if args.resume and cached.exists() else campaign(n,old,args))
    if args.sequences:
        levels.extend(sequence(args.output,*args.sequences))
    payload=json.dumps(levels,ensure_ascii=False,separators=(',',':'))
    (args.output/'report.json').write_text(payload)
    (args.output/'report.js').write_text('const levels='+payload+';')
    page=Path(__file__).with_suffix('.html').read_text()
    if args.previous:
        page=page.replace("VDL-002","VDL-003").replace("VDL-001","VDL-002")
    (args.output/'gallery.html').write_text(page)


if __name__=='__main__':
    main()
