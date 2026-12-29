"""Copy all 4.2.0 role Spine assets into a runtime-ready role package layout.

Each unique roles/* bundle becomes:
  outputs/art-assets/4.2.0-190/runtime/roles/<slug>/files/spine/*.skel|atlas
  outputs/art-assets/4.2.0-190/runtime/roles/<slug>/files/textures/*.png
  outputs/art-assets/4.2.0-190/runtime/roles/<slug>/manifest.json

Meshes/materials stay in extracted/art-assets (not needed for Spine runtime).
"""
from __future__ import annotations

import json
import pathlib
import shutil
import sys
from collections import Counter

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import art_assets_420_common as C

ART_OUT = ROOT / "outputs" / "art-assets" / "4.2.0-190"
EXTRACTED_ROLES = ROOT / "extracted" / "art-assets" / "4.2.0-190" / "roles"
RUNTIME = ART_OUT / "runtime"
ROLE_RUNTIME = RUNTIME / "roles"


def copy_file(src: pathlib.Path, dst: pathlib.Path) -> None:
    dst.parent.mkdir(parents=True, exist_ok=True)
    if dst.exists():
        # Compare content quickly by size; overwrite if different.
        if dst.stat().st_size == src.stat().st_size and C.sha256_file(dst) == C.sha256_file(src):
            return
    shutil.copy2(src, dst)


def main() -> None:
    skins_doc = C.load_json(ART_OUT / "skins.json")
    role_bundles = sorted({b for s in skins_doc["skins"] for b in s["roleBundles"]})
    print("role bundles", len(role_bundles), flush=True)
    runtime = {}
    counts = Counter()
    for index, ab_name in enumerate(role_bundles, 1):
        slug = ab_name.replace("/", "__")
        src = EXTRACTED_ROLES / slug
        dst = ROLE_RUNTIME / slug
        inv_path = ART_OUT / "inventories" / "roles" / (slug + ".json")
        if not src.exists() or not inv_path.exists():
            counts["missing_source"] += 1
            continue
        inv = C.load_json(inv_path)
        spine_assets = inv.get("spine_text_assets", [])
        skeletons = []
        for asset in spine_assets:
            kind = asset.get("kind")
            if kind not in ("spine_skeleton_binary", "json_text_asset"):
                continue
            rel = pathlib.PurePosixPath(asset["file"])
            # source path is ROOT/extracted/art-assets/.../roles/<slug>/spine/<name>
            src_file = ROOT / asset["file"]
            if not src_file.exists():
                # Defensive: resolve by basename under the bundle's spine dir.
                src_file = src / "spine" / pathlib.PurePosixPath(asset["file"]).name
            if not src_file.exists():
                continue
            copy_file(src_file, dst / "files" / "spine" / src_file.name)
            usage = (
                "fight" if "_fight" in src_file.name
                else "room" if "_room" in src_file.name
                else "ui" if "_ui" in src_file.name
                else "unknown"
            )
            skeletons.append(
                {
                    "file": "files/spine/" + src_file.name,
                    "format": "binary" if kind == "spine_skeleton_binary" else "json",
                    "usage": usage,
                    "sourceName": asset.get("name"),
                }
            )
        # Find atlas assets and page mappings from the inventory.
        atlas_assets = [a for a in spine_assets if a.get("kind") == "spine_atlas_text"]
        for atlas in atlas_assets:
            src_file = ROOT / atlas["file"]
            if not src_file.exists():
                src_file = src / "spine" / pathlib.PurePosixPath(atlas["file"]).name
            if not src_file.exists():
                continue
            copy_file(src_file, dst / "files" / "spine" / src_file.name)
        # Copy all extracted textures for this bundle and build page name -> runtime path.
        textures = inv.get("textures", [])
        texture_paths = {}
        for texture in textures:
            src_file = ROOT / texture["file"]
            if not src_file.exists():
                src_file = src / "textures" / pathlib.PurePosixPath(texture["file"]).name
            if not src_file.exists():
                continue
            copy_file(src_file, dst / "files" / "textures" / src_file.name)
            texture_paths[src_file.name] = "files/textures/" + src_file.name
        # Attach atlas/pages to each skeleton; prefer matching atlas stem, else the only atlas.
        atlas_info = []
        for atlas in atlas_assets:
            pages = []
            for page in atlas.get("atlas", {}).get("pages", []):
                page_name = pathlib.PurePosixPath(page["image"]).name
                pages.append({"page": page_name, "file": texture_paths.get(page_name)})
            atlas_info.append(
                {
                    "file": "files/spine/" + pathlib.PurePosixPath(atlas["file"]).name,
                    "pages": pages,
                    "regionCount": atlas.get("atlas", {}).get("region_count"),
                }
            )
        for sk in skeletons:
            stem = pathlib.PurePosixPath(sk["file"]).stem
            base_stem = stem
            for suffix in ("_fight", "_room", "_ui", "_s"):
                if base_stem.endswith(suffix):
                    base_stem = base_stem[: -len(suffix)]
                    break
            chosen = None
            for atlas in atlas_info:
                if pathlib.PurePosixPath(atlas["file"]).stem == base_stem:
                    chosen = atlas
                    break
            if chosen is None and len(atlas_info) == 1:
                chosen = atlas_info[0]
            if chosen:
                sk["atlas"] = chosen["file"]
                sk["pages"] = {p["page"]: p["file"] for p in chosen["pages"] if p["file"]}
        manifest = {
            "abName": ab_name,
            "slug": slug,
            "source": {
                "extracted": str(src.relative_to(ROOT)).replace("\\", "/"),
                "version": {"version_name": "4.2.0", "version_code": 190},
            },
            "skeletons": skeletons,
            "atlases": atlas_info,
            "files": {
                "spine": sorted(p.name for p in (dst / "files" / "spine").glob("*") if p.is_file()),
                "textures": sorted(p.name for p in (dst / "files" / "textures").glob("*") if p.is_file()),
            },
        }
        C.save_json(dst / "manifest.json", manifest)
        runtime[ab_name] = {
            "slug": slug,
            "path": "runtime/roles/" + slug,
            "skeletons": len(skeletons),
            "atlases": len(atlas_info),
            "textures": len(textures),
        }
        counts["bundles"] += 1
        counts["skeletons"] += len(skeletons)
        counts["atlases"] += len(atlas_info)
        counts["textures"] += len(textures)
        if index % 100 == 0 or index == len(role_bundles):
            print(f"{index}/{len(role_bundles)} {counts}", flush=True)
    C.save_json(RUNTIME / "roles-index.json", {
        "version": {"version_name": "4.2.0", "version_code": 190},
        "roleCount": len(runtime),
        "counts": dict(counts),
        "roles": runtime,
    })
    print(json.dumps({"roleCount": len(runtime), **counts}, ensure_ascii=False, indent=2), flush=True)


if __name__ == "__main__":
    main()
