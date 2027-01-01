"""Install only the runtime icons and lookup table from a supplied handoff."""
import argparse
import hashlib
import json
from pathlib import Path
from zipfile import ZipFile

def install(package, root):
    target = root / "resources" / "buff-ui"
    with ZipFile(package) as archive:
        key, = [n for n in archive.namelist() if n.endswith("/catalog/buff_rows.jsonl")]
        prefix = key.split("catalog/")[0]
        images = {}
        for file in archive.namelist():
            if not file.startswith(prefix+"icons/") or not file.endswith(".png"):
                continue
            name = Path(file).stem
            if not name.isascii() or not name.replace("_","").replace("-","").isalnum() or name in images:
                raise ValueError(file)
            payload = archive.read(file)
            if not payload.startswith(bytes.fromhex("89504e470d0a1a0a")) or payload[16:24].hex()!="0000001c0000001c":
                raise ValueError(file)
            images[name] = payload
        rows, names = {}, {}
        for row in map(json.loads, archive.read(key).splitlines()):
            icon = str(row["iconId"])
            name = row["name"]
            rows[str(row["id"])] = [name, row["desc"], icon if icon in images else ""]
            if icon in images and name:
                names.setdefault(name,set()).add(icon)
        if not images or not rows:
            raise ValueError("Empty buff handoff")
        index = {"rows":rows,"names":{k:next(iter(v)) for k,v in names.items() if len(v)==1}}
        target.mkdir(parents=True,exist_ok=True)
        for name, payload in images.items():
            (target/(name+".png")).write_bytes(payload)
        meta=target/"catalog.json"
        meta.write_text(json.dumps(index,ensure_ascii=False,separators=(",",":")),encoding="utf8")
        print(len(images),len(rows),hashlib.sha256(meta.read_bytes()).hexdigest())

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("package",type=Path)
    parser.add_argument("root",type=Path)
    args=parser.parse_args()
    install(args.package,args.root)
