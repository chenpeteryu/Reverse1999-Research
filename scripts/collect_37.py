"""Archive client configuration and Lua for 37, without interpreting mechanics."""
import argparse, collections, concurrent.futures, contextlib, gzip, hashlib, io, json, pathlib, re, sys, types, zipfile
from Crypto.Cipher import AES
from Crypto.Util.strxor import strxor
ROOT=pathlib.Path(__file__).resolve().parents[1]
SOURCE=ROOT/'original/37-collection-20261105'
OUT=ROOT/'outputs/37'
WORK=ROOT/'work/37'

def save(path,value):
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_text(json.dumps(value,ensure_ascii=False,indent=2),encoding='utf-8')

def uleb(b,i):
    n=s=0
    while True:
        v=b[i];i+=1;n|=(v&127)<<s
        if not v&128:return n,i
        s+=7

def debug_name(b):
    if not b.startswith(b'\x1bLJ'):return None
    flags,i=uleb(b,4)
    if flags&2:return None
    n,i=uleb(b,i)
    return b[i:i+n].decode('utf-8','replace').lstrip('@')

def unpack(b):
    i=48
    while i<len(b):
        n=0
        while True:
            v=b[i];i+=1;n=(n<<7)|(v&127)
            if not v&128:break
        assert 0<n<4096
        tag=b[i:i+n];i+=n
        size=int.from_bytes(b[i:i+4],'little');i+=4
        assert size>0 and i+size<=len(b)
        enc=b[i:i+size];i+=size
        script=gzip.decompress(strxor(enc,(tag*((size+n-1)//n))[:size]))
        yield tag.decode(),script
    assert i==len(b)

def scan():
    OUT.mkdir(parents=True,exist_ok=True);WORK.mkdir(parents=True,exist_ok=True)
    manifest=[];inventory=[];latest={}
    # Preserve every script variant with a content hash; never overwrite unequal variants.
    seen=set()
    with zipfile.ZipFile(OUT/'client-lua-bytecode.zip','w',zipfile.ZIP_DEFLATED,compresslevel=1) as archive:
        for f in sorted((SOURCE/'luabytes').glob('*.dat')):
            b=f.read_bytes();manifest.append(dict(path=str(f.relative_to(ROOT)),size=len(b),sha256=hashlib.sha256(b).hexdigest()))
            count=0
            try:
                chunks=list(unpack(b))
            except Exception as e:
                # Some entries in luabytes are encrypted PE assemblies, not Lua bundles.
                decrypted=None
                if (len(b)-48)%16==0:
                    decrypted=AES.new(b'@_#*&Reverse2806                ',AES.MODE_CBC,b'!_#@2022_Skyfly)').decrypt(b[48:])
                if decrypted and decrypted.startswith(b'MZ'):
                    archive.writestr('non-lua/'+f.stem+'.dll',decrypted)
                    manifest[-1]['format']='AES-wrapped PE; archived, not executed or decompiled'
                else:
                    archive.writestr('unparsed/'+f.name,b)
                    manifest[-1]['format']='unparsed'
                    manifest[-1]['parse_error']=repr(e)
                print('Non-Lua',f.name,manifest[-1]['format'],flush=True)
                continue
            for tag,script in chunks:
                sha=hashlib.sha256(script).hexdigest();name=debug_name(script)
                item=dict(bundle=f.name,tag=tag,source=name,sha256=sha,size=len(script),archive=f'{tag}/{sha}.luao')
                inventory.append(item);latest[tag]=item
                if item['archive'] not in seen:
                    archive.writestr(item['archive'],script);seen.add(item['archive'])
                count+=1
            print('Scanned',f.name,count,flush=True)
    # Keep the complete config corpus as fallback for references not yet resolved.
    with zipfile.ZipFile(OUT/'client-config-tables.zip','w',zipfile.ZIP_DEFLATED,compresslevel=1) as z:
        table_index=[]
        for f in sorted((SOURCE/'configs').glob('datacfg_*.dat')):
            b=f.read_bytes();sha=hashlib.sha256(b).hexdigest()
            manifest.append(dict(path=str(f.relative_to(ROOT)),size=len(b),sha256=sha))
            obj=json.loads(AES.new(b'@_#*&Reverse2806                ',AES.MODE_CBC,b'!_#@2022_Skyfly)').decrypt(b[48:]).rstrip(bytes(range(17))))
            for k,v in obj.items():
                assert re.fullmatch(r'json_[\w]+',k)
                z.writestr(k+'.json',v)
                table_index.append(dict(table=k,source=f.name,source_sha256=sha))
        save(OUT/'config-table-sources.json',table_index)
    # All battle code is retained as context; explicit 37 naming is only a locator.
    selected=[]
    for item in latest.values():
        n=item['source'] or ''
        if n.startswith('modules/configs/excel2json/') or '/logic/fight/' in n or '/logic/character/' in n or n.endswith(('JsonToLuaParser.lua','ItemTalentConfig.lua')) or re.search(r'(?i)(3066|(?:^|[/_])37(?:[/_.]|$)|ThirtySeven)',n):
            selected.append(item)
    save(OUT/'script-inventory.json',inventory)
    save(OUT/'decompile-selection.json',selected)
    save(OUT/'source-manifest.json',manifest)
    print('Records',len(inventory),'unique tags',len(latest),'decompile',len(selected),flush=True)

def init_worker():
    sys.path.insert(0,str(ROOT/'tools/re1999-tools/lua-bundles/luajit-decompiler'))
    global ljmain,writer,opts,workerfile
    import main as ljmain
    import ljd.lua.writer as writer
    import os
    opts=types.SimpleNamespace(options=types.SimpleNamespace(catch_asserts=True,output_pseudoasm=False,dump_ast=False,no_unwarp=False,unsafe_extra_pass=True))
    workerfile=WORK/f'worker-{os.getpid()}.luao'

def decompile(job):
    item,b=job
    log=io.StringIO();output=io.StringIO();error=None
    try:
        workerfile.write_bytes(b)
        with contextlib.redirect_stdout(log),contextlib.redirect_stderr(log):
            ast=ljmain.Main.decompile(opts,str(workerfile))
            writer.write(output,ast)
    except Exception as e:error=repr(e)
    return item,output.getvalue(),log.getvalue(),error

def sources():
    selected=json.loads((OUT/'decompile-selection.json').read_text(encoding='utf8'))
    logs=[];done=0
    with zipfile.ZipFile(OUT/'client-lua-bytecode.zip') as raw,zipfile.ZipFile(OUT/'client-battle-and-schema-source.zip','w',zipfile.ZIP_DEFLATED,compresslevel=1) as dest:
        # Bounded chunks keep memory use stable even for large modules.
        with concurrent.futures.ProcessPoolExecutor(max_workers=4,initializer=init_worker) as pool:
            for offset in range(0,len(selected),80):
                jobs=[(x,raw.read(x['archive'])) for x in selected[offset:offset+80]]
                for item,text,log,error in pool.map(decompile,jobs):
                    name=item['source']
                    assert name and '..' not in pathlib.PurePosixPath(name).parts and not name.startswith('/')
                    if text:dest.writestr(name,'-- Decompiled client bytecode; not original source.\n-- SHA256: '+item['sha256']+'\n'+text)
                    logs.append(dict(source=name,tag=item['tag'],error=error,diagnostics=log,output_bytes=len(text.encode('utf8'))))
                    done+=1
                save(OUT/'decompile-report.json',logs)
                print('Decompiled',done,'/',len(selected),flush=True)
    print('Errors',sum(x['error'] is not None for x in logs),flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('stage',choices=['scan','sources']);a=p.parse_args()
    scan() if a.stage=='scan' else sources()
