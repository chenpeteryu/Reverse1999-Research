"""Index (but do not extract) the 4.2.0/190 live2d/roles bundles."""
import hashlib
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import art_assets_420_common as C

manifest, common, by_name = C.load_manifest()
remote = C.load_remote_files()
skins = C.load_table_rows("skin_config.json")
live2d_values = {str(s.get("live2d")) for s in skins if s.get("live2d")}

bundles = []
total = 0
for entry in sorted(manifest, key=lambda e: e["abName"]):
    name = entry["abName"]
    if not name.startswith("live2d/roles/"):
        continue
    md5 = hashlib.md5(name.encode()).hexdigest() + ".dat"
    rec = common.get("bundles/" + md5, {})
    size = rec.get("size") or 0
    total += size
    bundle_leaf = name.rsplit("/", 1)[-1]
    matched_skin_live2d = sorted(
        {v for v in live2d_values if v and (v in name or bundle_leaf in v or v in bundle_leaf)}
    )
    bundles.append(
        {
            "abName": name,
            "physicalFile": md5,
            "remotePresent": ("bundles/" + md5) in remote,
            "resinfoSize": rec.get("size"),
            "resinfoMd5": rec.get("md5"),
            "assets": entry.get("assets", []),
            "directDependencies": entry.get("directDependencies", []),
            "matchedSkinLive2dValues": matched_skin_live2d[:20],
        }
    )

doc = {
    "version": {"version_name": "4.2.0", "version_code": 190},
    "snapshot": "original/20261229-091723",
    "count": len(bundles),
    "totalResinfoBytes": total,
    "totalResinfoMB": round(total / 1e6, 1),
    "extractionStatus": "not-extracted",
    "note": "Live2D bundles are indexed only in this delivery. They are not in the pulled closure and have no decoded Cubism assets. The matchedSkinLive2dValues field is a name-substring hint, not proof of the runtime binding.",
    "bundles": bundles,
}
C.save_json(C.ART_OUT / "live2d.json", doc)
print(json.dumps({k: v for k, v in doc.items() if k != "bundles"}, ensure_ascii=False, indent=2))
