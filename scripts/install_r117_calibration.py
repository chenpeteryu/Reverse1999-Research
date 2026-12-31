from pathlib import Path
import json,zipfile
if not __debug__:
 raise RuntimeError("Run without -O to enforce package checks")
z=zipfile.ZipFile("work/R117-All-VFX-Handoff-v1.zip")
prefix="R117-All-VFX-Handoff-v1/"
root=Path("app/resources/interfaces/characters")
m=json.loads(z.read(prefix+"manifests/scale_mismatch.json"))["assets"]
count=0
for name in z.namelist():
 if name.startswith(prefix+"runtime/") and not name.endswith("/"):
  path=root/name.removeprefix(prefix+"runtime/")
  assert path.resolve().is_relative_to(root.resolve())
  raw=z.read(name)
  if path.suffix==".json":
   installed=json.loads(path.read_bytes())
   if path.name=="camera.json":
    installed.pop("vfxOrthoSize",None)
    installed.pop("vfxRootWidthVh",None)
   assert json.loads(raw)==installed,path
  else: assert raw==path.read_bytes(),path
  count+=1
assert count==9792 and len(m)==40
print(count,flush=True)
pending={}
for name in z.namelist():
 if name.endswith("/camera.json"):
  path=root/Path(name).parent.name/"camera.json"
  data=json.loads(z.read(name))
  assert path.resolve().is_relative_to(root.resolve()) and path.parent.name.startswith("character_")
  data["vfxOrthoSize"]={a["asset_id"]:a["finalOrthoSize"] for a in m if a["character_dir"]==path.parent.name}
  previous=data.copy()
  profile=json.loads(z.read(prefix+"manifests/scale_profile_37.json"))
  reference="character.37.skin.306601.vfx.unique.01"
  if reference in data["vfxOrthoSize"]:
   width=next(row["expectedWidthVh"] for row in profile["rows"] if row["ms"]==2170)
   data["vfxRootWidthVh"]={reference:width}
  if path.exists(): assert json.loads(path.read_bytes()) in (previous,data,json.loads(z.read(name)))
  pending[path]=data
  print(path,[v["frames"][0]["points"].get("caster") for v in data["tracks"].values()])

assert len(pending)==8 and sum(len(data["vfxOrthoSize"]) for data in pending.values())==40
for path,data in pending.items():
 if not path.exists() or json.loads(path.read_bytes())!=data:
  path.write_text(json.dumps(data,separators=(",",":")),encoding="utf8")
