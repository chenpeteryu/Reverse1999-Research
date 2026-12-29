"""Name config columns and preserve mechanical links; no rules evaluation."""
import collections, hashlib, json, pathlib, re, zipfile
from collect_37 import ROOT,OUT,save

tables={};schemas={};errors=[]
with zipfile.ZipFile(OUT/'client-config-tables.zip') as z:
    for name in z.namelist():
        obj=json.loads(z.read(name))
        if isinstance(obj,list) and len(obj)==2 and isinstance(obj[1],list):tables[name[:-5]]=obj
with zipfile.ZipFile(OUT/'client-battle-and-schema-source.zip') as z:
    for name in z.namelist():
        if '/excel2json/lua_' not in name:continue
        text=z.read(name).decode('utf8')
        m=re.search(r'local fields = \{(.*?)\n\}',text,re.S)
        if m:schemas['json_'+name.rsplit('/lua_',1)[1][:-4]]={k:int(v)-1 for k,v in re.findall(r'^\s*(\w+) = (\d+),?\s*$',m[1],re.M)}

def named(key,row):
    fields=schemas.get(key,{})
    return {k:row[i] for k,i in fields.items() if i<len(row)}

def tokens(value):
    if isinstance(value,int) and not isinstance(value,bool):return {value}
    if isinstance(value,str) and re.fullmatch(r'[\d#|;,._+\- ]*',value):return {int(n) for n in re.findall(r'\d+',value)}
    return set()

mechanical={k for k in tables if re.search(r'^json_(?:character(?:_|$)|skill(?:_|$)|fight(?:_|$)|destiny(?:_|$)|talent(?:_|$)|attribute(?:_|$)|skin$)',k)}
selected=collections.defaultdict(dict)
for key in sorted(mechanical):
    _,rows=tables[key]
    for i,row in enumerate(rows):
        if not isinstance(row,list):continue
        record=named(key,row)
        reasons=[]
        if any(record.get(k)==3066 for k in ['heroId','characterId','character','roleId']):reasons.append('explicit character reference = 3066')
        if key=='json_character' and record.get('id')==3066:reasons.append('character primary key')
        ids=tokens(record.get('id'))
        if any(str(n).startswith('3066') for n in ids):reasons.append('ID prefix candidate 3066; association not independently verified')
        if any(any(n==3066 or (len(str(n))>=6 and str(n).startswith('3066')) for n in tokens(v)) for v in row):reasons.append('numeric token candidate')
        if reasons:selected[key][i]=reasons

# Conservative numeric closure into core effect tables; matches are candidates, not semantic assertions.
targets=['json_skill','json_skill_effect','json_skill_buff','json_skill_bufftype','json_skill_eff_desc']
lookup=collections.defaultdict(list)
for key in targets:
    for i,row in enumerate(tables.get(key,['',[]])[1]):
        if isinstance(row,list):
            for n in tokens(named(key,row).get('id')):lookup[n].append((key,i))
front=[(k,i) for k,rs in selected.items() for i in rs];seen=set(front);edges=[]
while front:
    key,i=front.pop()
    row=tables[key][1][i]
    for value in row:
        for n in tokens(value):
            if n<10000:continue
            for target,j in lookup.get(n,[]):
                if (target,j)==(key,i):continue
                edges.append(dict(source_table=key,source_row=i+1,value=n,target_table=target,target_row=j+1,status='numeric match; unverified semantics'))
                if (target,j) not in seen:
                    seen.add((target,j));front.append((target,j));selected[target][j]=['transitive numeric reference candidate']

summary={}
for key,rs in sorted(selected.items()):
    records=[]
    for i,reasons in sorted(rs.items()):
        raw=tables[key][1][i];fields=schemas.get(key,{})
        if fields and len(raw)!=max(fields.values())+1:errors.append(dict(table=key,row=i+1,raw_columns=len(raw),schema_columns=max(fields.values())+1))
        records.append(dict(source_row_one_based=i+1,selection_reasons=reasons,values=named(key,raw),raw=raw))
    save(OUT/'config_37'/(key+'.json'),dict(table=key,fields_one_based={k:v+1 for k,v in schemas.get(key,{}).items()},records=records))
    summary[key]=len(records)
save(OUT/'reference-candidates.json',edges)
save(OUT/'config-schema-validation.json',dict(selected_tables=len(summary),schema_missing=[k for k in summary if k not in schemas],row_width_mismatches=errors))
with zipfile.ZipFile(OUT/'client-battle-and-schema-source.zip') as z:
    files=[n for n in z.namelist() if n.endswith('/FightQteEntityItem37.lua') or n.endswith('/lua_character.lua') or n.endswith('/FightConfig.lua') or n.endswith('/FightEnum.lua') or n.endswith('/lua_skill.lua') or n.endswith('/lua_skill_effect.lua') or n.endswith('/lua_skill_buff.lua')]
    for n in files:
        path=OUT/'code_entrypoints'/n;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(z.read(n))
decomp=json.loads((OUT/'decompile-report.json').read_text(encoding='utf8'))
report=dict(character_id=3066,character_name='37',config_tables=summary,selected_records=sum(summary.values()),references=len(edges),decompiled=len(decomp),exceptions=sum(x['error'] is not None for x in decomp),diagnostic_files=sum(bool(x['diagnostics']) for x in decomp),scope='client files only; numeric links are candidates; no mechanics interpretation')
save(OUT/'collection-summary.json',report)
print(json.dumps(report,ensure_ascii=True,indent=2))
