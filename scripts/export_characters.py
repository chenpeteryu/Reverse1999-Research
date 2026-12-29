"""Export character configuration only; does not interpret combat code."""
import csv, datetime, hashlib, html, json, pathlib, re, subprocess
from Crypto.Cipher import AES
from research import ROOT, ADB, SERIAL, PACKAGE, REMOTE, adb, save

stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
snapshot = ROOT/'original'/stamp
snapshot.mkdir(parents=True)
subprocess.run([ADB,'connect',SERIAL],check=True,timeout=30)
(snapshot/'package.txt').write_text(adb('shell','dumpsys','package',PACKAGE),encoding='utf-8')
adb('pull','-Z',REMOTE+'/configs',str(snapshot/'configs'),timeout=600)
(snapshot/'resource-size.txt').write_text(adb('shell','du','-sh',REMOTE,timeout=180),encoding='utf-8')
(snapshot/'remote-files.txt').write_text(adb('shell','find',REMOTE,'-type','f',timeout=180),encoding='utf-8')
manifest=[]
for f in snapshot.rglob('*'):
    if f.is_file(): manifest.append(dict(path=str(f.relative_to(snapshot)),size=f.stat().st_size,sha256=hashlib.sha256(f.read_bytes()).hexdigest()))
save(snapshot/'manifest.json',manifest)
tables={}; provenance={}
for f in sorted((snapshot/'configs').glob('datacfg_*.dat')):
    b=AES.new(b'@_#*&Reverse2806                ',AES.MODE_CBC,b'!_#@2022_Skyfly)').decrypt(f.read_bytes()[48:])
    obj=json.loads(b.rstrip(bytes(range(17))))
    for key,value in obj.items():
        if key in ('json_character','json_character_data','json_skin'):
            tables[key]=json.loads(value)
            provenance[key]=dict(file=str(f.relative_to(ROOT)),sha256=hashlib.sha256(f.read_bytes()).hexdigest())
schema=ROOT/'extracted/character-schema/modules/configs/excel2json/lua_character.lua'
fields={name:int(index)-1 for name,index in re.findall(r'^\s*(\w+) = (\d+),?$',schema.read_text(encoding='utf-8').split('local primaryKey')[0],re.M)}
assert len(fields)==43,fields
name,rows=tables['json_character']
assert name=='character'
assert all(len(r)==len(fields) for r in rows)
assert len({r[0] for r in rows})==len(rows)
records=[{k:r[i] for k,i in fields.items()} for r in rows]
assert all(r['name'] and '\ufffd' not in r['name'] for r in records)
dest=ROOT/'outputs'/'characters'
dest.mkdir(parents=True,exist_ok=True)
save(dest/'characters.json',dict(source=provenance['json_character'],fields_one_based={k:v+1 for k,v in fields.items()},characters=records))
for k,v in tables.items():save(ROOT/'extracted'/'character-tables'/(k+'.json'),v)
columns=['id','name','nameEng','career','rare','dmgType','skinId','isOnline','heroType','isSP','oriHeroId','roleBirthday']
with (dest/'characters.csv').open('w',encoding='utf-8-sig',newline='') as f:
    w=csv.DictWriter(f,fieldnames=columns,extrasaction='ignore');w.writeheader();w.writerows(records)
lines=['# 客户端全部角色记录','',f'采集时间：{stamp}；共 {len(records)} 条角色主表记录。','',
       '来源：B 站版 4.0.0 客户端当前外部配置。全部保留，不按上线标记过滤；配置存在不代表当前服务器可获取。',
       'rare、career、dmgType 等保留客户端原始枚举，不在本次推定星级或灵感映射。未解析角色战斗代码。','',
       '| ID | 名称 | 英文名 | career | rare | isOnline |','|---|---|---|---|---|---|']
for r in records:lines.append('| '+' | '.join(str(r[k]).replace('|','\\|') for k in ['id','name','nameEng','career','rare','isOnline'])+' |')
(dest/'角色清单.md').write_text('\n'.join(lines),encoding='utf-8')
trs=[]
for r in records:
    cells=''.join('<td>'+html.escape(str(r[k]))+'</td>' for k in columns)
    trs.append('<tr>'+cells+'</tr>')
page='''<!doctype html><html lang="zh-CN"><meta charset="utf-8"><title>1999 角色清单</title><style>body{font:15px system-ui;margin:32px;color:#20303d;background:#f5f7fa}input{padding:12px;width:380px;max-width:90%;margin:12px 0}table{border-collapse:collapse;background:white;width:100%}td,th{border:1px solid #ddd;padding:9px;text-align:left}th{background:#dde7ed;position:sticky;top:0}small{line-height:1.8}</style>'''
page+=f'<h1>重返未来：1999 · 全部角色配置</h1><p>{len(records)} 条记录 · B 站客户端 4.0.0 · {stamp}</p><small>全部保留，包括可能的测试或未开放记录。枚举列显示原始值。本次未分析角色战斗代码。</small><br><input id="q" placeholder="搜索角色名称、英文名或 ID"><p id="count"></p><div style="overflow:auto"><table><thead><tr>'+''.join('<th>'+html.escape(k)+'</th>' for k in columns)+'</tr></thead><tbody>'+''.join(trs)+'</tbody></table></div>'
page+='''<script>const rows=[...document.querySelectorAll('tbody tr')];function filter(){let q=document.querySelector('#q').value.toLowerCase();let n=0;rows.forEach(r=>{let yes=r.textContent.toLowerCase().includes(q);r.hidden=!yes;if(yes)n++});document.querySelector('#count').textContent='显示 '+n+' / '+rows.length}document.querySelector('#q').addEventListener('input',filter);filter()</script></html>'''
(dest/'角色浏览.html').write_text(page,encoding='utf-8')
report=dict(snapshot=str(snapshot),count=len(records),schema_fields=len(fields),sources=provenance,related_tables={k:len(v[1]) for k,v in tables.items()},validation=dict(unique_ids=True,all_rows_43_fields=True,names_valid=True),scope='configuration only; no combat code analysis')
save(ROOT/'reports'/'character-export.json',report)
print(json.dumps(report,ensure_ascii=True,indent=2))
