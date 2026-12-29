"""Probe original APK Lua bundles; restrict output names to hash tags."""
import hashlib, importlib.util, json, pathlib, re, zipfile
ROOT = pathlib.Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('upstream_extract', ROOT/'tools/re1999-tools/lua-bundles/extract.py')
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)
source = next(p for p in (ROOT/'original').glob('*/client-0.apk'))
out = ROOT/'extracted/lua-bytecode'
out.mkdir(parents=True, exist_ok=True)
results = []
with zipfile.ZipFile(source) as z:
    for n in z.namelist():
        if not n.startswith('assets/Android/luabytes/') or n.endswith('/'): continue
        count = [0]
        def emit(tag, script, timestamp):
            if not re.fullmatch(r'[a-fA-F0-9]{32}', tag):
                raise ValueError('Unexpected tag: ' + repr(tag))
            (out/(tag+'.luao')).write_bytes(script)
            count[0] += 1
        try:
            mod.unpack(z.read(n), emit)
            results.append(dict(bundle=n, scripts=count[0], status='extracted'))
        except Exception as e:
            results.append(dict(bundle=n, scripts=count[0], status='failed', error=repr(e)))
        (ROOT/'reports/lua-probe.json').write_text(json.dumps(results, indent=2), encoding='utf-8')
        print(n, results[-1]['status'], count[0], flush=True)
(ROOT/'reports/lua-probe.json').write_text(json.dumps(results, indent=2), encoding='utf-8')
print(json.dumps(results, indent=2))
