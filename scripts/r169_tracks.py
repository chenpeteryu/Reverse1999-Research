"""Build a local presentation index from the archived R167-01 handoff."""
import hashlib,json,sys,zipfile
from decimal import Decimal
from pathlib import Path
def build(ticket):
    with zipfile.ZipFile(ticket) as z:
        hashes={line.split('  ',1)[1]:line.split('  ',1)[0] for line in z.read('SHA256SUMS.txt').decode('utf-8-sig').splitlines()}
        def read(name):
            raw=z.read(name)
            if hashlib.sha256(raw).hexdigest()!=hashes[name]:raise ValueError(name)
            return json.loads(raw)
        direct,tracks,review=map(read,['direct.json','tracks.json','review.json'])
    if direct.keys() & review.keys():raise ValueError('ambiguous skill')
    chosen={}
    for key,row in direct.items():
        name=row['timeline']
        hits=tracks[name]
        weights=[Decimal(h['ratio']) for h in hits]
        times=[h['ms'] for h in hits]
        if (len(hits)<2 or min(weights)<=0 or sum(weights)!=1 or times!=sorted(times) or
            times!=row['ms'] or [h['ratio'] for h in hits]!=row['weights'] or
            any(h['special'] or (h['last']=='1')!=(i==len(hits)-1) for i,h in enumerate(hits))):
            raise ValueError(key)
        chosen[name]=hits
    for name in list(chosen):
        for suffix in ['_1','_2']:
            if tracks.get(name+suffix)==chosen[name]:chosen[name+suffix]=tracks[name+suffix]
    return {'skills':{k:v['timeline'] for k,v in direct.items()},'timelines':chosen}
if __name__=='__main__':
    Path(sys.argv[2]).write_text(json.dumps(build(sys.argv[1])),encoding='utf8')
