import hashlib, json, pathlib, sys
sys.path.insert(0, str(pathlib.Path(__file__).parent))
import research
root = research.ROOT
d = next(p for p in (root/'original').iterdir() if p.is_dir())
manifest = []
for p in d.rglob('*'):
    if not p.is_file(): continue
    h = hashlib.sha256()
    with p.open('rb') as f:
        for b in iter(lambda:f.read(1024*1024), b''): h.update(b)
    manifest.append(dict(path=str(p.relative_to(d)), size=p.stat().st_size, sha256=h.hexdigest()))
research.save(d/'manifest.json', manifest)
research.save(root/'reports/latest-acquisition.json', dict(directory=str(d), package=research.PACKAGE, serial=research.SERIAL, full_resources=False, download_complete='unverified'))
print('Manifest saved:', len(manifest))
