"""Isolated VFX interface test. Generated two-frame markers never enter app or delivery."""
import argparse
import shutil
import subprocess
import tempfile
from pathlib import Path
from PIL import Image
import runtime_vfx_420 as v


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--keep',action='store_true',help='keep isolated application for WebView testing')
    if parser.parse_args().keep:
        run(Path(tempfile.mkdtemp(prefix='vfx-test-',dir=v.ROOT/'work')))
    else:
        with tempfile.TemporaryDirectory(prefix='vfx-test-',dir=v.ROOT/'work') as folder:
            run(Path(folder))


def run(base):
    print(base,flush=True)
    app=base/'app'
    for folder in ['web','resources','data']:
        shutil.copytree(v.APP/folder,app/folder,
                        ignore=shutil.ignore_patterns("runtime.fragment.json","vfx"))
    jobs=v.plan()
    ids=[key for key,j in jobs.items() if j['bindings']]
    assert len(ids)>=60
    renders=base/'markers'
    for key in ids:
        path=renders/key
        v.write(path/'clip.json',dict(format='runtime-vfx-clip-v1',assetId=key,fps=5,frameCount=2,
                                    layers=[dict(blend='normal'),dict(blend='additive')]))
        for layer in (0,1):
            directory=path/f'layer{layer}'
            directory.mkdir()
            for i in (0,1):
                Image.new('RGBA',(16,16),(255*i,255*layer,128,90)).save(directory/f'{i:04d}.png')
    p=renders/ids[0]/'layer0/0001.png'
    p.rename(p.with_suffix('.missing'))
    try:
        v.compile_clip(renders/ids[0],ids[0])
    except ValueError:
        pass
    else:
        raise AssertionError('missing frame accepted')
    p.with_suffix('.missing').rename(p)
    dest=base/'compiled'
    clips=v.compile_packages(jobs,renders,dest)
    assert sum(len(c['skills']) for c in clips)==35
    shutil.copytree(dest,app/"resources/interfaces/characters",dirs_exist_ok=True,
                    ignore=shutil.ignore_patterns("report.json"))
    for _ in range(2):
        v.install(clips,app,dest)
    for frag in clips:
        definition=app/v.character(frag).relative_to(v.APP)
        data=v.read(definition.with_name("runtime.fragment.json"))
        assert data==frag and v.read(definition)==v.read(v.character(frag))
        assert v.read(dest/definition.parent.name/"runtime.fragment.json")==frag
        for row in frag['skills']:
            assert next(s for s in data['skills'] if s['id']==row['id'])['effectAssets']==row['effectAssets']
    subprocess.run([str(v.APP/'build/bin/Release/x64/re1999_cli.exe'),'validate','--app-root',str(app)],check=True)
    print('PASS markers, missing frame, repeated install and CLI',base)


if __name__=='__main__':
    main()
