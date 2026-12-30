"""Merge verified local runtime frames and exported timeline tracks, preserving gameplay."""
import ast
import hashlib
import json
import re
import shutil
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WORK = ROOT / "work"
PACKAGES = Path("resources/interfaces/characters")


def tracks(archive):
    with zipfile.ZipFile(archive) as z:
        name, = [p for p in z.namelist() if p.endswith("/manifests/unique-timeline-all-tracks.txt")]
        lines = z.read(name).decode("utf-8-sig").splitlines()
    result = {}
    for line in lines:
        if not line.strip():
            continue
        if line.startswith("==="):
            current = result[line.strip("= ")] = []
            continue
        m = re.fullmatch(r"\s*([\d.]+)\.\.\s*([\d.]+) t=\s*(\d+).*?: (\[.*\])\s*", line)
        if not m:
            raise ValueError(line)
        start, end = [round(1000 * float(x)) for x in m.groups()[:2]]
        params = ast.literal_eval(m[4])
        if not isinstance(params, list) or not all(isinstance(p, str) for p in params):
            raise ValueError(line)
        current.append(dict(type=int(m[3]), startMs=start, durationMs=end-start, params=params))
    return result


def route_flights(doc, flights):
    for skill in doc["skills"]:
        for fx in skill.get("effectAssets", []):
            ms = flights.get((skill["id"],fx["assetId"]))
            if ms:
                fx.update(anchor="target", flightMs=ms)


def install(source, dest, timelines, backup, flights):
    read = lambda p: json.loads(p.read_text(encoding="utf-8-sig"))
    path = dest / "definition.json"
    old = read(path)
    new = read(source / path.name)
    for doc in [old, new]:
        for skill in doc["skills"]:
            skill.pop("presentationEvents", None)
        if doc["art"]["resources"]["root"] != (PACKAGES / dest.name).relative_to("resources").as_posix():
            raise ValueError(dest)
    route_flights(new, flights)
    for skill in new["skills"]:
        if skill.get("timeline") in timelines:
            skill["presentationEvents"] = timelines[skill["timeline"]]
    def baseline(doc):
        clone = json.loads(json.dumps(doc))
        for skill in clone["skills"]:
            skill.pop("effectAssets", None)
            skill.pop("presentationEvents", None)
        art = clone["art"]["resources"]
        art["assets"] = [a for a in art["assets"] if a["type"] != "vfx"]
        art["files"] = [f for f in art["files"] if not f["path"].startswith("files/vfx/")]
        return clone
    if baseline(old) != baseline(new):
        raise ValueError(f"Snapshot diverged from live package: {dest}")
    backup.mkdir(parents=True, exist_ok=True)
    with (backup / (dest.name + ".json")).open("xb") as saved:
        saved.write(path.read_bytes())
    for item in new["art"]["resources"]["files"]:
        if not item["path"].startswith("files/vfx/"):
            continue
        src, target = [(root / item["path"]).resolve() for root in (source, dest)]
        if not src.is_relative_to(source.resolve()) or not target.is_relative_to(dest.resolve()):
            raise ValueError(item["path"])
        target.parent.mkdir(parents=True, exist_ok=True)
        if not target.exists():
            shutil.copyfile(src, target)
        if hashlib.sha256(target.read_bytes()).hexdigest() != item["sha256"].lower():
            raise ValueError(target)
    resources = new["art"]["resources"]
    fragment = dict(interfaceId=new["id"], art=dict(resources=dict(
        root=resources["root"],
        assets=[x for x in resources["assets"] if x["type"]=="vfx"],
        files=[x for x in resources["files"] if x["path"].startswith("files/vfx/")])) ,
        skills=[dict(id=x["id"],effectAssets=x["effectAssets"]) for x in new["skills"] if x.get("effectAssets")])
    sidecar = dest / "runtime.fragment.json"
    if sidecar.exists() and read(sidecar)!=fragment:
        raise ValueError(f"Existing effects differ: {sidecar}")
    clean = baseline(new)
    clean_skills = {x["id"]:x for x in clean["skills"]}
    for x in new["skills"]:
        if "presentationEvents" in x:
            clean_skills[x["id"]]["presentationEvents"]=x["presentationEvents"]
    fragment_tmp = sidecar.with_suffix(".tmp")
    fragment_tmp.write_text(json.dumps(fragment,ensure_ascii=False,indent=2)+"\n",encoding="utf8")
    fragment_tmp.replace(sidecar)
    tmp = path.with_suffix(".presentation.tmp")
    tmp.write_text(json.dumps(clean, ensure_ascii=False, indent=2)+"\n", encoding="utf8")
    tmp.replace(path)
    print(dest.name, sum(len(s.get("presentationEvents", [])) for s in new["skills"]), flush=True)


if __name__ == "__main__":
    import tempfile
    from runtime_vfx_420 import bind_flights
    jobs = json.loads((WORK/"vfx-four-char/active-assets.json").read_text(encoding="utf8"))
    flights = bind_flights(jobs["assets"])
    timeline = tracks(WORK / "R99-VFX-Four-Char-Handoff-v1.zip")
    backup = Path(tempfile.mkdtemp(prefix="presentation-backup-", dir=WORK))
    print(backup, flush=True)
    for key in (3066, 3079, 3083, 3053):
        relative = PACKAGES / f"character_{key}"
        install(WORK / "debug-snapshot-vfx-four/app" / relative, ROOT / "app" / relative, timeline, backup, flights)
