"""Local 4.2.0 VFX bridge. Compile timeline jobs and artist-provided PNG sequences."""
import argparse
import hashlib
import io
import json
import math
import os
import re
import shutil
from pathlib import Path

import UnityPy
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
VFX = ROOT/'outputs/art-assets/4.2.0-190/vfx'
OUT = VFX/'runtime'
APP = ROOT/'app'


def read(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def write(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    temp = path.with_suffix('.tmp')
    temp.write_text(json.dumps(value, ensure_ascii=False, indent=2)+'\n', encoding='utf8')
    temp.replace(path)


def bundle(path):
    raw = path.read_bytes()
    env = UnityPy.Environment()
    env.load_file(io.BytesIO(raw[raw.index(b'UnityFS\0'):]))
    return env


def timelines(wanted, flights=None):
    env = bundle(VFX/'source/rolestimeline.dat')
    objects = {o.path_id:o for o in env.objects}
    result = {}
    for path, ptr in env.container.items():
        name = Path(path).stem
        if name not in wanted or not path.endswith('.playable'):
            continue
        rows = result[name] = []
        for track in objects[ptr.m_PathID].read().m_Tracks:
            for clip in objects[track.m_PathID].read_typetree().get('m_Clips', []):
                ref = objects.get(clip['m_Asset']['m_PathID'])
                if not ref:
                    continue
                item = ref.read_typetree()
                typ, params = item.get('type'), item.get('ParamList')
                if typ in (5,6,7,8,28) and params and '/' in params[0]:
                    if flights is not None and typ == 6 and (params[1] or "2") == "2":
                        flights[(name,"effects/prefabs/"+params[0]+".prefab")] = round(clip["m_Duration"]*1000)
                    rows.append((round(clip['m_Start'],4),typ,'effects/prefabs/'+params[0]+'.prefab'))
        rows.sort()
    return result


def bind_flights(jobs):
    wanted = {b["timeline"] for job in jobs for b in job["bindings"] if b["eventType"] == 6}
    flights = {}
    if wanted:
        timelines(wanted, flights)
    result = {}
    for job in jobs:
        for b in job["bindings"]:
            ms = flights.get((b["timeline"], job["prefab"]))
            if ms and b["eventType"] == 6:
                b.update(anchor="target", flightMs=ms)
                result[(b["skillId"], job["assetId"])] = ms
    return result


def character(d):
    ident=d['interfaceId']
    number=3066 if ident=='character.37' else int(ident.split('.')[1])
    return APP/f'resources/interfaces/characters/character_{number}/definition.json'


def packages():
    for path in sorted(VFX.glob('interfaces/*/interface.effects.fragment.json')):
        d=read(path)
        c=read(character(d))
        assert c['id']==d['interfaceId']
        yield path.parent,d,c


def prepare():
    OUT.mkdir(parents=True,exist_ok=True)
    previous = Path.cwd()
    try:
        os.chdir(OUT)
        return timelines({s.get('timeline') for _,d,c in packages() for s in c['skills']})
    finally:
        os.chdir(previous)


def plan():
    tracks = prepare()
    write(OUT/'timelines.json', tracks)
    jobs, missing = {}, []
    for folder,d,c in packages():
        default = d['defaultSkinId']
        by_path = {}
        for a in d['art']['resources']['assets']:
            key = a['id']
            if not re.fullmatch(r'character\.\d+\.skin\.\d+\.vfx\.[\w.-]+',key) or key in jobs:
                raise ValueError(key)
            jobs[key] = dict(assetId=key, interfaceId=c['id'], prefab=a['prefab'],
                             fragment=str((folder/'interface.effects.fragment.json').relative_to(VFX).as_posix()),
                             render='renders/'+key+'/clip.json', bindings=[])
            if key.startswith(f"{c['id']}.skin.{default}."):
                by_path[a['prefab']] = key
        for skill in c['skills']:
            if skill['group'] not in ('active_1','active_2','unique'):
                continue
            timeline=skill.get('timeline')
            if timeline not in tracks:
                missing.append(dict(character=c['id'], skill=skill['id'], timeline=timeline))
                continue
            for start,typ,path in tracks[timeline]:
                key=by_path.get(path)
                if not key:
                    missing.append(dict(character=c['id'],skill=skill['id'],timeline=timeline,prefab=path))
                    continue
                hit=typ in (8,28)
                jobs[key]['bindings'].append(dict(skillId=skill['id'],timeline=timeline,
                    eventType=typ, startMs=round(start*1000), trigger='hit' if hit else 'cast',
                    anchor='target' if hit else 'caster' if typ==5 else 'center',
                    delayMs=0 if hit else round(start*1000)))
    bind_flights(jobs.values())
    write(OUT/'jobs.json',dict(format='runtime-vfx-jobs-v1',assets=list(jobs.values()),missing=missing))
    print('Inventory',len(jobs),'active jobs',sum(bool(j['bindings']) for j in jobs.values()),
          'timeline entries',sum(map(len,tracks.values())),'unresolved links',len(missing))
    return jobs


def number(x,low,high,integer=False):
    if type(x) not in ((int,) if integer else (int,float)) or not low<=x<=high:
        raise ValueError(f'expected {low}..{high}, got {x!r}')
    return x


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def compile_clip(folder,key):
    clip=read(folder/'clip.json')
    if clip.get('assetId')!=key or clip.get('format')!='runtime-vfx-clip-v1':
        raise ValueError(f'clip identity mismatch {key}')
    fps=number(clip['fps'],1,240,True)
    count=number(clip['frameCount'],1,4096,True)
    scale=number(clip.get('scale',1),.01,20)
    anchor={k:number(clip.get('anchor',{}).get(k,.5),0,1) for k in ('x','y')}
    number(len(clip['layers']),1,16,True)
    files,layers=[],[]
    size=None
    visible=False
    duration=math.ceil(count*1000/fps)
    for i,layer in enumerate(clip['layers']):
        if layer.get('blend') not in ('normal','additive'):
            raise ValueError(f'invalid blend {key}')
        frames=[]
        directory=folder/f'layer{i}'
        paths=[directory/f'{n:04d}.png' for n in range(count)]
        if sorted(directory.glob('*.png'))!=paths:
            raise ValueError(f'missing or extra frames: {directory}')
        for p in paths:
            if not p.resolve().is_relative_to(folder.resolve()):
                raise ValueError(p)
            with Image.open(p) as im:
                if im.format!='PNG' or im.mode!='RGBA' or max(im.size)>4096 or (size and size!=im.size):
                    raise ValueError(f'invalid PNG: {p}')
                size=im.size
                im.load()
                visible |= im.getchannel('A').getextrema()[1]>0
            sha=digest(p)
            rel=f'files/vfx/{key}/{sha}.png'
            frames.append(rel)
            files.append((p,dict(path=rel,bytes=p.stat().st_size,sha256=sha)))
        layers.append(dict(blend=layer['blend'],frames=frames))
    if not visible or duration>30000:
        raise ValueError(f'empty or excessively long clip: {key}')
    return dict(id=key,type='vfx',usage='skill',kind='flipbook',fps=fps,frameCount=count,
                durationMs=duration,loop=False,anchor=anchor,layers=layers),files,scale


def compile_packages(jobs,renders,destination):
    pending=[]
    fragments=[]
    for _,d,c in packages():
        ident=c['id']
        folder=destination/ident
        files,assets,skills={},{},{}
        for key,j in jobs.items():
            if j['interfaceId']!=ident or not j['bindings']:
                continue
            source=renders/key
            if not (source/'clip.json').exists():
                pending.append(key)
                continue
            asset,frames,scale=compile_clip(source,key)
            assets[key]=asset
            for src,record in frames:
                path=record['path']
                target=folder/path
                if not target.resolve().is_relative_to(folder.resolve()):
                    raise ValueError(target)
                target.parent.mkdir(parents=True,exist_ok=True)
                if not target.exists():
                    shutil.copyfile(src,target)
                if digest(target)!=record['sha256']:
                    raise ValueError(target)
                files[path]=record
            for binding in j['bindings']:
                fx={k:binding[k] for k in ('trigger','anchor','delayMs','flightMs') if k in binding}
                fx.update(assetId=key,scale=scale)
                skills.setdefault(binding['skillId'],[]).append(fx)
        fragment=dict(interfaceId=ident,art=dict(resources=dict(root=c['art']['resources']['root'],
            files=list(files.values()),assets=list(assets.values()))),
            skills=[dict(id=k,effectAssets=v) for k,v in skills.items()])
        write(folder/'runtime.fragment.json',fragment)
        fragments.append(fragment)
    report=dict(pending=pending,ready=sum(len(f['art']['resources']['assets']) for f in fragments),
                skills=sum(len(f['skills']) for f in fragments))
    write(destination/'report.json',report)
    print('Ready',report['ready'],'bound skills',report['skills'],'pending',len(pending))
    return fragments


def install(fragments,app,destination):
    # Only append our own assets. Never replace an unrelated conflicting definition.
    changes=[]
    for frag in fragments:
        if not frag['skills']:
            continue
        ident=frag['interfaceId']
        fp=app/character(frag).relative_to(APP)
        c=read(fp)
        resources=c['art']['resources']
        src=frag['art']['resources']
        root=app/'resources'/resources['root']
        if c['id']!=ident or resources['root']!=src['root'] or not root.resolve().is_relative_to((app/'resources/interfaces/characters').resolve()):
            raise ValueError(root)
        for file in src['files']:
            rel=file['path']
            target=root/rel
            if not target.resolve().is_relative_to(root.resolve()):
                raise ValueError(target)
            target.parent.mkdir(parents=True,exist_ok=True)
            if not target.exists():
                shutil.copyfile(destination/ident/rel,target)
            if digest(target)!=file['sha256']:
                raise ValueError(target)
        for group,field in [('assets','id'),('files','path')]:
            existing={v[field]:v for v in resources[group]}
            for item in src[group]:
                key=item[field]
                if key in existing and existing[key]!=item:
                    raise ValueError(f'conflict: {key}')
                existing[key]=item
            resources[group]=list(existing.values())
        skills={s['id']:s for s in c['skills']}
        for row in frag['skills']:
            effects=skills[row['id']].setdefault('effectAssets',[])
            ids={fx['assetId'] for fx in row['effectAssets']}
            old=[fx for fx in effects if fx['assetId'] in ids]
            if old and old!=row['effectAssets']:
                raise ValueError(f'conflict on skill {row["id"]}')
            if not old:
                effects.extend(row['effectAssets'])
        changes.append((fp,c))
    for fp,c in changes:
        if read(fp)!=c:
            write(fp,c)
    print('Checked character installs',len(changes))


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--install',action='store_true',help='merge validated default-skin clips into app')
    args=parser.parse_args()
    jobs=plan()
    dest=OUT/'interfaces'
    clips=compile_packages(jobs,VFX/'renders',dest)
    if args.install:
        install(clips,APP,dest)
