"""Install verified local 4.2 default skins, preserving gameplay definitions."""
import hashlib
import json
from pathlib import Path
import shutil

app = Path(__file__).resolve().parents[1]
runtime = app.parent / "outputs/art-assets/4.2.0-190/runtime"

def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def install():
    jobs = []
    for path in sorted(runtime.glob("characters/*/*/manifest.json")):
        m = read(path)
        if not m.get("interfaceArtFragment"):
            continue
        cid = int(m["characterId"])
        skin = int(m["skinId"])
        dst = app / f"resources/interfaces/characters/character_{cid}/definition.json"
        if not dst.exists():
            continue
        doc = read(dst)
        art = m["interfaceArtFragment"]["art"]
        if cid==3066:
            art = read(runtime/"pilots/character_37/character_37.art.json")["art"]
        key = doc["id"]
        res = art["resources"]
        assert key == ("character.37" if cid==3066 else f"character.{cid}")
        res["root"] = f"interfaces/characters/character_{cid}"
        role = m["rolePackages"][0]
        role_dir = runtime / role["path"]
        fight = next(s for s in read(role_dir/"manifest.json")["skeletons"] if s["usage"]=="fight")
        sources = {Path(f).name:role_dir/f for f in (fight["file"],fight["atlas"])}
        sources.update({k:role_dir/v for k,v in fight["pages"].items() if v})
        copies = []
        for entry in res["files"]:
            rel = Path(entry["path"])
            assert not rel.is_absolute() and ".." not in rel.parts and rel.parts[0]=="files"
            src = runtime/"images"/str(cid)/str(skin)/rel.name if rel.parent.name=="images" else sources[rel.name]
            dest = app/"resources"/res["root"]/rel
            if digest(src)!=entry["sha256"] or (dest.exists() and digest(dest)!=entry["sha256"]):
                raise ValueError(f"Conflicting asset: {dest}")
            if not dest.exists():
                copies.append((src,dest))
        art["rosterAssetId"] = key+".roster"
        art["nativeFacing"] = "left" if cid==3066 else "unknown"
        art["animationCatalog"] = {art["battleAssetId"]:dict(spineVersion=fight["version"],
            bones=fight["boneCount"],slots=fight["slotCount"],animations=fight["animations"])}
        original=doc.get("art",{})
        if cid==3066 and "resources" in original:
            for field in ("files","assets"):
                if any(item not in res[field] for item in original["resources"][field]):
                    raise ValueError(f"Preserve custom 37 resources: {dst}")
        if "resources" in original and cid!=3066 and any(original.get(k)!=v for k,v in art.items()):
            raise ValueError(f"Existing custom art: {dst}")
        doc["art"]={**original,**art}
        if doc["art"].get("resourceStatus")=="not-extracted":
            doc["art"]["resourceStatus"]="installed"
        jobs.append((dst,doc,copies))
    if not jobs:
        raise SystemExit("No installed definitions matched runtime skins")
    for dst,doc,copies in jobs:
        for src,dest in copies:
            dest.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(src,dest)
        data=(json.dumps(doc,ensure_ascii=False,indent=2)+chr(10)).encode()
        if data!=dst.read_bytes():
            temp=dst.with_suffix(".art.tmp")
            temp.write_bytes(data)
            temp.replace(dst)
    print("Installed",len(jobs),"skins;",sum(len(c) for _,_,c in jobs),"new files")

if __name__=="__main__":
    install()
