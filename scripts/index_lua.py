import json, pathlib, re
ROOT = pathlib.Path(__file__).resolve().parents[1]
rows=[]
for p in (ROOT/'extracted/lua-bytecode').glob('*.luao'):
    b=p.read_bytes()
    # Debug source names are hints, not proof of executed behavior.
    names=re.findall(rb'@(?:modules|booter|framework|config)[A-Za-z0-9_./-]*\.lua', b)
    rows.append(dict(file=p.name, size=len(b), debug_sources=list(dict.fromkeys(n.decode('ascii') for n in names)), luajit_header=b.startswith(b'\x1bLJ')))
(ROOT/'reports/lua-index.json').write_text(json.dumps(rows,ensure_ascii=False,indent=2),encoding='utf-8')
print('Indexed',len(rows),'scripts')
