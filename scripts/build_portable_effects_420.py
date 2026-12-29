"""Build portable VFX source packages for 37, 6, 曲娘 and 牙仙 (4.2.0/190).

Each character gets a self-contained proposed-interface package under
outputs/art-assets/4.2.0-190/vfx/interfaces/character_<tag>/:
  files/bundles/*.dat       raw prefab bundle + dependency closure
  files/textures/<slug>/*.png extracted prefab-bundle textures
  files/inventories/*.json  object/material/texture inventories
  interface.effects.fragment.json  proposed vfx assets + skill effectAssets
  README.md

VFX assets use the pre-bake `type:"vfx", kind:"unity-prefab"` form. They are
source-ready for a Unity/baker but are NOT valid r94 flipbook interface assets:
r94 requires `type:"vfx", kind:"flipbook"` with fps/frameCount/layers frames.
"""
from __future__ import annotations

import json
import pathlib
import shutil
import sys
import time
from collections import Counter, defaultdict

from PIL import Image
from UnityPy import Environment

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import art_assets_420_common as C

ART_OUT = ROOT / "outputs" / "art-assets" / "4.2.0-190"
VFX = ART_OUT / "vfx"
INTERFACES = VFX / "interfaces"
SOURCE = VFX / "source"
CHARACTERS = ROOT / "database" / "characters" / "4.2.0-190"
SNAPSHOT = ROOT / "original" / "20261229-091723"

# Skin -> effect prefab directory names (verified by prefab names / skin naming;
# the automatic folder-name heuristic missed qn/yaxian default skins).
TARGETS = {
    3066: {
        "interface": "character.37",
        "skins": {
            306601: ["v1a4_37"],
            306602: ["v1a4_37"],
            306603: ["v1a7_37_bnr"],
            306604: ["v2a2_37_qysc"],
            306605: ["v3a7_37"],
            30660001: ["v1a4_37"],
        },
    },
    3079: {
        "interface": "character.3079",
        "skins": {
            307901: ["v1a4_6"],
            307902: ["v1a4_6"],
            307903: ["v2a0_6_hshd"],
            307904: ["v2a7_6"],
            307905: ["v3a4_6"],
        },
    },
    3083: {
        "interface": "character.3083",
        "skins": {
            308301: ["v1a6_qn"],
            308302: ["v1a6_qn"],
            308303: ["v2a5_qn"],
        },
    },
    3053: {
        "interface": "character.3053",
        "skins": {
            305301: ["v1a2_yaxian"],
            305302: ["v1a2_yaxian"],
            305303: ["v1a5_yaxian"],
            305304: ["v2a3_yaxian_yjdzyc"],
            305305: ["v3a4_yx"],
        },
    },
}

SKILL_EFFECT_GROUP = {
    "active_1": "skill1",
    "active_2": "skill2",
    "unique": "unique",
    "passive": "innate",
}


def classify_prefab(asset_name: str) -> str:
    low = asset_name.lower()
    if "skill1" in low:
        return "skill1"
    if "skill2" in low:
        return "skill2"
    if "unique" in low:
        return "unique"
    if "innate" in low:
        return "innate"
    if "qte" in low:
        return "qte"
    return "other"


def resolve_dependency(dep: str, bundles: dict):
    target = dep[:-4] if dep.endswith(".dat") else dep
    return target if target in bundles else None


def closure_of(roots, bundles):
    seen = set()
    stack = list(roots)
    unresolved = []
    while stack:
        name = stack.pop()
        if name in seen:
            continue
        seen.add(name)
        info = bundles.get(name)
        if not info:
            unresolved.append(name)
            continue
        for dep in info.get("direct_dependencies", []):
            target = resolve_dependency(dep, bundles)
            if target is None:
                unresolved.append(dep)
            elif target not in seen:
                stack.append(target)
    return sorted(seen), sorted(set(unresolved))


def extract_source_dir(effect_dir: str, plan: dict, pulled: dict) -> dict:
    ab_name = "effects/prefabs/" + effect_dir
    info = plan["bundles"][ab_name]
    slug = ab_name.replace("/", "__")
    raw_path = SNAPSHOT / "bundles" / info["physical_file"]
    if not raw_path.exists():
        raise RuntimeError(f"missing raw prefab bundle {raw_path}")
    dest_tex = SOURCE / "textures" / slug
    dest_tex.mkdir(parents=True, exist_ok=True)
    raw = raw_path.read_bytes()
    offset = raw.find(b"UnityFS\0")
    if offset < 0:
        raise RuntimeError(f"missing UnityFS header: {raw_path}")
    env = Environment()
    env.load_file(__import__("io").BytesIO(raw[offset:]))
    object_counts = Counter(obj.type.name for obj in env.objects)
    textures = []
    textures_ids = {}
    errors = []
    used = set()

    for obj in env.objects:
        if obj.type.name != "Texture2D":
            continue
        try:
            data = obj.read()
            name = str(getattr(data, "m_Name", "") or "")
            stem = C.safe_name(name)
            filename = stem + ".png"
            index = 2
            while filename.lower() in used:
                filename = f"{stem}__{index}.png"
                index += 1
            used.add(filename.lower())
            out = dest_tex / filename
            img = data.image
            img.save(out)
            with Image.open(out) as check:
                check.load()
            textures_ids[getattr(obj, "path_id", None)] = name
            textures.append(
                {
                    "name": name,
                    "file": str(out.relative_to(ROOT)).replace("\\", "/"),
                    "width": int(getattr(data, "m_Width", 0) or 0),
                    "height": int(getattr(data, "m_Height", 0) or 0),
                    "bytes": out.stat().st_size,
                    "sha256": C.sha256_file(out),
                }
            )
        except Exception as exc:
            errors.append({"type": "Texture2D", "error": repr(exc)})

    materials = []
    for obj in env.objects:
        if obj.type.name != "Material":
            continue
        try:
            data = obj.read()
            props = getattr(data, "m_SavedProperties", None)
            refs = []
            for pair in getattr(props, "m_TexEnvs", []) if props else []:
                try:
                    key, value = pair
                    pptr = value.m_Texture
                    ref = {
                        "property": str(key),
                        "file_id": int(getattr(pptr, "m_FileID", 0) or 0),
                        "path_id": int(getattr(pptr, "m_PathID", 0) or 0),
                    }
                    if ref["file_id"] == 0 and ref["path_id"] in textures_ids:
                        ref["resolved_texture"] = textures_ids[ref["path_id"]]
                    refs.append(ref)
                except Exception:
                    continue
            materials.append(
                {
                    "name": str(getattr(data, "m_Name", "") or ""),
                    "path_id": getattr(obj, "path_id", None),
                    "texture_references": refs,
                }
            )
        except Exception as exc:
            errors.append({"type": "Material", "error": repr(exc)})

    assets = info.get("assets", [])
    prefabs_by_group = defaultdict(list)
    for asset in assets:
        if asset.lower().endswith(".prefab"):
            prefabs_by_group[classify_prefab(asset)].append(asset)

    inventory = {
        "effectDir": effect_dir,
        "abName": ab_name,
        "slug": slug,
        "physicalFile": info["physical_file"],
        "rawBundle": str(raw_path.relative_to(ROOT)).replace("\\", "/"),
        "resinfoSize": info.get("resinfo_size"),
        "resinfoMd5": info.get("resinfo_md5"),
        "objectCounts": dict(object_counts),
        "textures": textures,
        "materials": materials,
        "prefabsByGroup": dict(prefabs_by_group),
        "allAssets": assets,
        "dependencies": info.get("direct_dependencies", []),
        "errors": errors,
    }
    inv_path = SOURCE / "inventories" / (effect_dir + ".json")
    C.save_json(inv_path, inventory)
    return inventory


def main():
    started = time.time()
    plan = C.load_json(ART_OUT / "bundle-plan.json")
    bundles = plan["bundles"]
    pulled = {r["ab_name"]: r for r in C.load_json(ART_OUT / "bundles-pulled.json")}
    chars_by_id = {}
    for path in sorted(CHARACTERS.glob("character_*.json")):
        doc = C.load_json(path)
        if doc.get("numericId") in TARGETS:
            chars_by_id[int(doc["numericId"])] = doc
    skins_doc = C.load_json(ART_OUT / "skins.json")
    skins_by_id = {s["skinId"]: s for s in skins_doc["skins"]}

    all_dirs = sorted({d for t in TARGETS.values() for ds in t["skins"].values() for d in ds})
    print("target effect dirs", len(all_dirs), all_dirs, flush=True)
    inventories = {}
    for i, d in enumerate(all_dirs, 1):
        inventories[d] = extract_source_dir(d, plan, pulled)
        inv = inventories[d]
        print(
            f"[{i}/{len(all_dirs)}] {d}: prefabs={sum(len(v) for v in inv['prefabsByGroup'].values())} "
            f"textures={len(inv['textures'])} materials={len(inv['materials'])} errors={len(inv['errors'])}",
            flush=True,
        )

    index_chars = {}
    for cid, target in TARGETS.items():
        doc = chars_by_id[cid]
        identity = target["interface"]
        package_name = identity.replace(".", "_")
        pkg_dir = INTERFACES / package_name
        if pkg_dir.exists():
            shutil.rmtree(pkg_dir)
        files_dir = pkg_dir / "files"
        (files_dir / "bundles").mkdir(parents=True, exist_ok=True)
        (files_dir / "textures").mkdir(parents=True, exist_ok=True)
        (files_dir / "inventories").mkdir(parents=True, exist_ok=True)

        # All prefab bundles used by this character's skins, then their closure.
        roots = sorted(
            {
                "effects/prefabs/" + d
                for ds in target["skins"].values()
                for d in ds
            }
        )
        closure, unresolved = closure_of(roots, bundles)
        dep_files = []
        dep_manifest = []
        for bname in closure:
            info = bundles.get(bname)
            if not info:
                continue
            physical = info["physical_file"]
            src = SNAPSHOT / "bundles" / physical
            if not src.exists():
                raise RuntimeError(f"closure bundle missing: {bname} {physical}")
            dst = files_dir / "bundles" / physical
            shutil.copy2(src, dst)
            expected_md5 = info.get("resinfo_md5")
            actual_md5 = C.md5_file(dst)
            if expected_md5 and actual_md5 != expected_md5:
                raise RuntimeError(f"closure md5 mismatch {bname}")
            rel = "files/bundles/" + physical
            dep_files.append(rel)
            dep_manifest.append(
                {
                    "abName": bname,
                    "physicalFile": physical,
                    "path": rel,
                    "bytes": dst.stat().st_size,
                    "sha256": C.sha256_file(dst),
                    "resinfoSize": info.get("resinfo_size"),
                    "md5Matches": (actual_md5 == expected_md5) if expected_md5 else None,
                }
            )

        # Copy textures and inventories used by this character's effect dirs.
        dir_inventory_paths = {}
        for d in sorted({d for ds in target["skins"].values() for d in ds}):
            inv = inventories[d]
            slug = inv["slug"]
            for tex in inv["textures"]:
                src = ROOT / tex["file"]
                dst = files_dir / "textures" / slug / pathlib.PurePosixPath(tex["file"]).name
                dst.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(src, dst)
            src_inv = SOURCE / "inventories" / (d + ".json")
            dst_inv = files_dir / "inventories" / (d + ".json")
            shutil.copy2(src_inv, dst_inv)
            dir_inventory_paths[d] = "files/inventories/" + d + ".json"

        # Build vfx assets (one per prefab) for every skin.
        default_skin = int(doc["art"]["sourceSkin"]["id"])
        vfx_assets = []
        skin_records = []
        skin_group_ids = {}
        for skin_id, dirs in target["skins"].items():
            skin = skins_by_id.get(skin_id, {})
            asset_ids_by_group = defaultdict(list)
            for d in dirs:
                inv = inventories[d]
                info = bundles["effects/prefabs/" + d]
                pref_bundle_physical = info["physical_file"]
                # dependencies = whole closure except this prefab bundle itself
                deps_for_asset = [
                    f
                    for f in dep_files
                    if pathlib.PurePosixPath(f).name != pref_bundle_physical
                ]
                group_indexes = Counter()
                for group in ("skill1", "skill2", "unique", "innate", "qte", "other"):
                    for asset in inv["prefabsByGroup"].get(group, []):
                        group_indexes[group] += 1
                        asset_id = (
                            f"{identity}.skin.{skin_id}.vfx.{group}.{group_indexes[group]:02d}"
                        )
                        rec = {
                            "id": asset_id,
                            "type": "vfx",
                            "usage": "skill" if group in ("skill1", "skill2", "unique") else group,
                            "kind": "unity-prefab",
                            "status": "not-renderable-with-webview",
                            "runtimeRequirement": "unity-particle-runtime",
                            "bundle": "files/bundles/" + pref_bundle_physical,
                            "prefab": asset,
                            "dependencies": deps_for_asset,
                            "sourceEffectDir": d,
                            "sourceInventory": dir_inventory_paths[d],
                            "objectCounts": inv["objectCounts"],
                            "textureFiles": [
                                "files/textures/" + inv["slug"] + "/" + pathlib.PurePosixPath(t["file"]).name
                                for t in inv["textures"]
                            ],
                            "sourceEvidence": "prefab filename + effect directory name; candidate binding, runtime-unverified",
                        }
                        vfx_assets.append(rec)
                        asset_ids_by_group[group].append(asset_id)
            skin_group_ids[skin_id] = {k: sorted(v) for k, v in asset_ids_by_group.items()}
            skin_records.append(
                {
                    "skinId": skin_id,
                    "name": skin.get("name") or skin.get("skinName"),
                    "isDefault": skin_id == default_skin,
                    "effectDirs": dirs,
                    "vfxAssetIds": {k: sorted(v) for k, v in asset_ids_by_group.items()},
                    "mappingStatus": "heuristic-prefab-name-unverified",
                }
            )

        # Map default-skin skills to effect groups; skills in DB JSON already have group.
        skills_out = []
        for skill in doc.get("skills", []):
            group = skill.get("group")
            eff_group = SKILL_EFFECT_GROUP.get(group)
            ids = skin_group_ids.get(default_skin, {}).get(eff_group, []) if eff_group else []
            skills_out.append(
                {
                    "skillId": skill.get("id"),
                    "name": skill.get("name"),
                    "group": group,
                    "effectAssets": [{"assetId": aid} for aid in ids],
                    "mappingStatus": "heuristic-prefab-name-unverified" if ids else "no-candidate",
                }
            )

        # File manifest for the interface fragment (bundles + textures + inventories).
        file_entries = []
        for rel in sorted(dep_files):
            p = pkg_dir / rel
            file_entries.append(
                {
                    "path": rel,
                    "bytes": p.stat().st_size,
                    "sha256": C.sha256_file(p),
                }
            )
        for d in sorted({d for ds in target["skins"].values() for d in ds}):
            inv = inventories[d]
            for tex in inv["textures"]:
                rel = "files/textures/" + inv["slug"] + "/" + pathlib.PurePosixPath(tex["file"]).name
                p = pkg_dir / rel
                file_entries.append(
                    {
                        "path": rel,
                        "bytes": p.stat().st_size,
                        "sha256": C.sha256_file(p),
                        "mediaType": "image/png",
                    }
                )
            rel = dir_inventory_paths[d]
            p = pkg_dir / rel
            file_entries.append(
                {
                    "path": rel,
                    "bytes": p.stat().st_size,
                    "sha256": C.sha256_file(p),
                    "mediaType": "application/json",
                }
            )

        fragment = {
            "format": "re1999-vfx-interface-fragment",
            "schemaVersion": "0.1",
            "status": "pre-bake source manifest; not loadable by r94 flipbook validator",
            "interfaceCompatibility": {
                "r94RuntimeArt": "not-directly-loadable: r94 requires type=vfx kind=flipbook with fps/frameCount/layers; these unity-prefab assets are baker inputs only",
            },
            "characterId": cid,
            "interfaceId": identity,
            "name": doc.get("name"),
            "nameEn": doc.get("nameEn"),
            "defaultSkinId": default_skin,
            "root": "interfaces/characters/" + package_name,
            "skins": skin_records,
            "skills": skills_out,
            "art": {
                "resources": {
                    "root": "interfaces/characters/" + package_name,
                    "files": file_entries,
                    "assets": vfx_assets,
                }
            },
            "mappingEvidence": {
                "skinEffectDirs": "directory-name + prefab-name evidence; corrected for qn/yaxian default skins",
                "skillGroupToEffectGroup": SKILL_EFFECT_GROUP,
                "skillTiming": "not supplied; prefab->skill binding is candidate only",
                "note": "All prefabs are Unity ParticleSystem prefabs. No flipbook frames have been baked.",
            },
        }
        C.save_json(pkg_dir / "interface.effects.fragment.json", fragment)

        readme = [
            f"# {doc.get('name')} ({cid}) VFX source package",
            "",
            f"- Interface ID: `{identity}`",
            f"- Default skin: `{default_skin}`",
            f"- Effect directories: {sorted({d for ds in target['skins'].values() for d in ds})}",
            f"- Prefab bundles + dependency closure: {len(closures := dep_files)} files",
            f"- VFX assets (one per prefab): {len(vfx_assets)}",
            f"- Extracted textures: {sum(len(inventories[d]['textures']) for d in sorted({x for ds in target['skins'].values() for x in ds}))}",
            "",
            "`interface.effects.fragment.json` is a pre-bake source manifest using `type:\"vfx\"`,",
            "`kind:\"unity-prefab\"`. It is NOT loadable by the r94 interface: r94 only accepts",
            "`kind:\"flipbook\"` with fps/frameCount/layers frames (see docs/R94_RUNTIME_ART.md).",
            "Use this package as a self-contained source for a Unity/baker; the skills[].effectAssets",
            "mapping is heuristic (prefab filenames) and is not runtime-verified.",
            "",
            "Files are self-contained under `files/`: raw bundles (including closure), extracted prefab",
            "textures, and per-effect-dir inventories with materials/texture references/object counts.",
        ]
        (pkg_dir / "README.md").write_text("\n".join(readme) + "\n", encoding="utf-8")

        index_chars[str(cid)] = {
            "id": cid,
            "interfaceId": identity,
            "name": doc.get("name"),
            "package": str(pkg_dir.relative_to(ROOT)).replace("\\", "/"),
            "fragment": str((pkg_dir / "interface.effects.fragment.json").relative_to(ROOT)).replace("\\", "/"),
            "effectDirs": sorted({d for ds in target["skins"].values() for d in ds}),
            "skins": len(target["skins"]),
            "closureBundles": len(dep_files),
            "prefabAssets": len(vfx_assets),
            "textures": sum(len(inventories[d]["textures"]) for d in sorted({x for ds in target["skins"].values() for x in ds})),
            "unresolvedDependencies": unresolved,
        }
        print(f"{identity}: skins={len(target['skins'])} vfxAssets={len(vfx_assets)} closure={len(dep_files)}", flush=True)

    C.save_json(
        VFX / "index.json",
        {
            "version": {"version_name": "4.2.0", "version_code": 190},
            "generatedStatus": "source-packages-parsed; no rendered flipbooks",
            "selection": {"characters": [3066, 3079, 3083, 3053], "names": ["37", "6", "曲娘", "牙仙"]},
            "characters": index_chars,
            "documents": {
                "handoff": "docs/HANDOFF_CHARACTER_ANIMATION_VFX.md",
                "proposedSchema": "outputs/art-assets/4.2.0-190/vfx/proposed-schema.json",
            },
            "notes": [
                "Packages are pre-bake source manifests using vfx kind='unity-prefab'; r94 only accepts kind='flipbook' with fps/frameCount/layers, so these are not directly loadable until baked.",
                "Raw prefab bundles, dependency closure, extracted textures and inventories are self-contained per character package.",
                "Skills -> effectAssets mapping is heuristic by prefab group names (skill1/skill2/unique/innate); timing and exact binding are not runtime-verified.",
                "No flipbook frames were fabricated; a Unity/particle baker is still required for playable WebView2 effects.",
            ],
        },
    )
    print(f"done in {time.time()-started:.1f}s", flush=True)


if __name__ == "__main__":
    main()
