"""python scripts/r170_merge.py BASE.json R169-02.zip OUTPUT.json"""
import sys,json,hashlib,zipfile
from decimal import Decimal
from pathlib import Path
base,package,out=map(Path,sys.argv[1:])
data=json.loads(base.read_bytes())
with zipfile.ZipFile(package) as z:
    sums={k:v for v,k in (line.split('  ',1) for line in z.read('SHA256SUMS.txt').decode('utf8').splitlines())}
    def load(name):
        buf=z.read(name+'.json')
        if hashlib.sha256(buf).hexdigest()!=sums[name+'.json']:raise ValueError(name)
        return json.loads(buf)
    ready,pending,markers=map(load,['ready','pending','markers'])
def merge(group,key,value):
    if data.setdefault(group,{}).setdefault(key,value)!=value:raise ValueError('Conflict '+key)
for key,track in ready['timelines'].items():
    merge('timelines',key,track)
for key,name in ready['skills'].items():
    merge('skills',key,name)
for key,row in pending.items():
    name=row['timeline']
    hits=[m for m in markers[name] if m['type']==3 and Decimal(m['params'][3] or '0')>0]
    if not hits or any(m['params'][10]!='30006' for m in hits):raise ValueError(name)
    track=[dict(ms=m['startMs'],ratio=m['params'][3],last=m['params'][5],special={}) for m in hits]
    if row['ms']!=[h['ms'] for h in track] or row['weights']!=[h['ratio'] for h in track]:raise ValueError(key)
    merge('skills',key,name)
    merge('timelines',name,track)
    merge('primaryExclusion',key,'30006')
for key,name in data['skills'].items():
    hits=data['timelines'][name]
    ratios=[Decimal(h['ratio']) for h in hits]
    if min(ratios)<=0 or sum(ratios)!=1 or [h['ms'] for h in hits]!=sorted(h['ms'] for h in hits):raise ValueError(key)
out.write_text(json.dumps(data),encoding='utf8')
print(len(data['skills']),len(data['timelines']))
