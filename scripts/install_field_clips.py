"""Install verified transparent layers only. No raw Unity assets are published."""
from pathlib import Path
import json
import re
import shutil
import sys

def load(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))

def install(source,root):
    output=root/"extensions/field/runtime"
    output.mkdir(parents=True,exist_ok=True)
    inventory={}
    missing=set()
    clips={}
    def resolve(path):
        if not path:return None
        name=Path(path).stem
        if not re.fullmatch(r"[a-zA-Z0-9_]+",name):raise ValueError(name)
        if name in clips:return clips[name]
        folder=source/"renders"/name
        if not (folder/"report.json").exists():
            missing.add(path)
            return None
        report=load(folder/"report.json")
        clip=load(folder/"clip.json")
        if (clip["assetId"]!=name or not report["prefabAssetName"].endswith("/"+path+".prefab")
            or not all(l["nonEmptyPixels"]>0 for l in report["layers"])
            or any("InternalErrorShader" in x for x in report["shaderNames"])):
            raise ValueError(name)
        for i,layer in enumerate(clip["layers"]):
            dest=output/name/f"layer{i}"
            dest.mkdir(parents=True,exist_ok=True)
            for j in range(clip["frameCount"]):
                file=folder/dest.name/f"{j:04}.png"
                if not file.is_file():raise FileNotFoundError(file)
                shutil.copy2(file,dest/file.name)
        clip["ortho"]=report["finalOrthoSize"]
        clips[name]=clip
        return clip
    for row in load(source/"fields.json"):
        if not row["loop"]:continue
        loop=resolve(row["loop"])
        close=resolve(row["close"])
        if loop:
            inventory[row["id"]]={"id":row["id"],"name":row["name"],"loop":loop,"close":close,
                                   "closeTime":row.get("closeTime",0),"pos":row["pos"]}
    result={"bindings":{"electricField":[30001,30002,30003]},"rows":inventory}
    (output/"index.json").write_text(json.dumps(result,ensure_ascii=False),encoding="utf8")
    print(len(inventory),"IDs",len(clips),"clips",sorted(missing))

if __name__=="__main__":
    install(Path(sys.argv[1]),Path(sys.argv[2]))
