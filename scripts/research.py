"""Read-only acquisition and local inspection of the installed client."""
import argparse, datetime, hashlib, json, pathlib, subprocess, zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
ADB = r'D:\Program Files\Netease\MuMu\nx_main\adb.exe'
SERIAL = '127.0.0.1:16384'
PACKAGE = 'com.shenlan.m.reverse1999.bilibili'
REMOTE = f'/sdcard/Android/data/{PACKAGE}/files/ResLib/Android'

def adb(*args, timeout=120):
    p = subprocess.run([ADB, '-s', SERIAL, *args], capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=timeout)
    if p.returncode:
        raise RuntimeError(p.stderr + p.stdout)
    return p.stdout

def save(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2), encoding='utf-8')

def acquire(full=False):
    subprocess.run([ADB, 'connect', SERIAL], check=True, timeout=30)
    stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
    dest = ROOT / 'original' / stamp
    dest.mkdir(parents=True)
    info = adb('shell', 'dumpsys', 'package', PACKAGE)
    (dest / 'package.txt').write_text(info, encoding='utf-8')
    paths = adb('shell', 'pm', 'path', PACKAGE).splitlines()
    for i, path in enumerate(paths):
        if path.startswith('package:'):
            adb('pull', path[8:], str(dest / f'client-{i}.apk'), timeout=1200)
    # List only this game's public resource directory. No account/private-data collection.
    listing = adb('shell', 'find', REMOTE, '-type', 'f', timeout=300)
    (dest / 'remote-files.txt').write_text(listing, encoding='utf-8')
    (dest / 'resource-size.txt').write_text(adb('shell', 'du', '-sh', REMOTE), encoding='utf-8')
    for name in ['configs', 'localhash', '2585de5ae8274f5d0061316a8569a344', '6787b87da0c8171c35300565253691c2_mass']:
        try:
            adb('pull', REMOTE + '/' + name, str(dest / name), timeout=300)
        except RuntimeError as e:
            (dest / (name + '-error.txt')).write_text(str(e), encoding='utf-8')
    if full:
        adb('pull', REMOTE, str(dest / 'Android'), timeout=7200)
    manifest = []
    for p in dest.rglob('*'):
        if p.is_file():
            h = hashlib.sha256()
            with p.open('rb') as f:
                for block in iter(lambda: f.read(1024*1024), b''): h.update(block)
            manifest.append(dict(path=str(p.relative_to(dest)), size=p.stat().st_size, sha256=h.hexdigest()))
    save(dest / 'manifest.json', manifest)
    save(ROOT / 'reports' / 'latest-acquisition.json', dict(directory=str(dest), full_resources=full, package=PACKAGE, serial=SERIAL, download_complete='unverified'))
    inspect(dest)
    print(dest)

def inspect(source):
    entries = []
    for apk in source.glob('*.apk'):
        with zipfile.ZipFile(apk) as z:
            all_names = z.namelist()
            save(ROOT / 'reports' / (apk.stem + '-entries.json'), all_names)
            for n in all_names:
                if any(s in n.lower() for s in ['lua', 'metadata', 'mobilevideo', 'json', 'resinfo', 'globalgamemanagers']):
                    entries.append(dict(apk=apk.name, path=n, size=z.getinfo(n).file_size))
    save(ROOT / 'reports' / 'apk-candidates.json', entries)

if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('command', choices=['snapshot', 'full'])
    a = p.parse_args()
    acquire(a.command == 'full')
