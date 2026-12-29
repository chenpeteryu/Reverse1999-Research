"""Verify portable VFX source packages for 37, 6, 曲娘, 牙仙 (4.2.0 / 190).

Checks:
- package layout and `art.resources` fragment schema (proposed vfx/unity-prefab);
- every declared file exists with matching size and SHA-256; no undeclared files;
- raw bundle closure equals bundle-plan traversal (MD5 + size against resinfo);
- every VFX asset's bundle/prefab/dependencies/inventory/texture references;
- skins[].vfxAssetIds and skills[].effectAssets referential integrity;
- source inventories / textures consistency.
Writes vfx/verification.json and reports/portable-effects-420.json.
"""
from __future__ import annotations

import hashlib
import json
import pathlib
import sys
from collections import Counter

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import art_assets_420_common as C

ART_OUT = ROOT / "outputs" / "art-assets" / "4.2.0-190"
VFX = ART_OUT / "vfx"
INTERFACES = VFX / "interfaces"
SOURCE = VFX / "source"
BUNDLES_DIR = ROOT / "original" / "20261229-091723" / "bundles"

EXPECTED = {
    3066: {
        "interfaceId": "character.37",
        "name": "37",
        "skins": 6,
        "effectDirs": ["v1a4_37", "v1a7_37_bnr", "v2a2_37_qysc", "v3a7_37"],
        "closureBundles": 41,
        "prefabAssets": 117,
        "textures": 53,
    },
    3079: {
        "interfaceId": "character.3079",
        "name": "6",
        "skins": 5,
        "effectDirs": ["v1a4_6", "v2a0_6_hshd", "v2a7_6", "v3a4_6"],
        "closureBundles": 44,
        "prefabAssets": 121,
        "textures": 111,
    },
    3083: {
        "interfaceId": "character.3083",
        "name": "曲娘",
        "skins": 3,
        "effectDirs": ["v1a6_qn", "v2a5_qn"],
        "closureBundles": 30,
        "prefabAssets": 69,
        "textures": 101,
    },
    3053: {
        "interfaceId": "character.3053",
        "name": "牙仙",
        "skins": 5,
        "effectDirs": ["v1a2_yaxian", "v1a5_yaxian", "v2a3_yaxian_yjdzyc", "v3a4_yx"],
        "closureBundles": 36,
        "prefabAssets": 101,
        "textures": 92,
    },
}

GROUP_TO_DIR = {"active_1": "skill1", "active_2": "skill2", "unique": "unique", "passive": "innate"}


def sha256(path: pathlib.Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def md5(path: pathlib.Path) -> str:
    h = hashlib.md5()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def main() -> None:
    problems: list[str] = []
    counts = Counter()
    per_character: dict = {}
    effect_dirs_report: dict = {}

    def require(cond: bool, msg: str) -> None:
        if not cond:
            problems.append(msg)

    index = C.load_json(VFX / "index.json")
    plan = C.load_json(ART_OUT / "bundle-plan.json")["bundles"]
    physical_to_ab = {
        info["physical_file"]: ab for ab, info in plan.items() if info.get("physical_file")
    }

    def plan_closure(root_names):
        seen: set[str] = set()
        stack = list(root_names)
        while stack:
            name = stack.pop()
            if name in seen:
                continue
            info = plan.get(name)
            if not info:
                continue
            seen.add(name)
            for dep in info.get("direct_dependencies", []):
                target = dep[:-4] if dep.endswith(".dat") else dep
                if target in plan and target not in seen:
                    stack.append(target)
        return seen

    chars = index.get("characters", {})
    require(set(chars) == {str(c) for c in EXPECTED}, f"index characters mismatch: {sorted(chars)}")
    union_dirs: set[str] = set()
    all_bundle_basenames: set[str] = set()
    bytes_checked = 0

    for cid in sorted(EXPECTED):
        exp = EXPECTED[cid]
        entry = chars.get(str(cid))
        if not entry:
            problems.append(f"missing index entry for {cid}")
            continue
        identity = exp["interfaceId"]
        require(entry.get("interfaceId") == identity, f"{cid}: interfaceId != {identity}")
        require(entry.get("name") == exp["name"], f"{cid}: name mismatch")
        require(entry.get("skins") == exp["skins"], f"{cid}: skins count mismatch")
        require(sorted(entry.get("effectDirs", [])) == sorted(exp["effectDirs"]), f"{cid}: effectDirs mismatch")
        require(entry.get("closureBundles") == exp["closureBundles"], f"{cid}: closureBundles mismatch")
        require(entry.get("prefabAssets") == exp["prefabAssets"], f"{cid}: prefabAssets mismatch")
        require(entry.get("textures") == exp["textures"], f"{cid}: textures mismatch")
        require(entry.get("unresolvedDependencies") == [], f"{cid}: unresolved dependencies present")

        pkg = ROOT / entry["package"]
        frag_path = ROOT / entry["fragment"]
        require(pkg.is_dir(), f"{cid}: package dir missing")
        require(frag_path.exists(), f"{cid}: fragment missing")
        require(frag_path.resolve() == (pkg / "interface.effects.fragment.json").resolve(), f"{cid}: fragment path mismatch")
        if not pkg.is_dir() or not frag_path.exists():
            continue
        frag = C.load_json(frag_path)
        require(frag.get("format") == "re1999-vfx-interface-fragment", f"{cid}: fragment format unexpected")
        require(frag.get("characterId") == cid, f"{cid}: fragment characterId mismatch")
        require(frag.get("interfaceId") == identity, f"{cid}: fragment interfaceId mismatch")
        require(frag.get("name") == exp["name"], f"{cid}: fragment name mismatch")
        require("vfxAssets" not in frag and "files" not in frag, f"{cid}: legacy top-level vfxAssets/files still present")
        res = (frag.get("art") or {}).get("resources") or {}
        require(bool(res), f"{cid}: art.resources missing")
        expected_root = "interfaces/characters/" + identity.replace(".", "_")
        require(frag.get("root") == expected_root, f"{cid}: fragment root != {expected_root}")
        require(res.get("root") == expected_root, f"{cid}: art.resources.root != {expected_root}")

        # ---- declared files ----
        declared = {}
        for f in res.get("files", []):
            rel = f.get("path")
            require(rel not in declared, f"{cid}: duplicate declared file {rel}")
            declared[rel] = f
        require(len(declared) == len(res.get("files", [])), f"{cid}: duplicate file paths")

        actual_sha: dict[str, str] = {}
        for rel, f in declared.items():
            fp = pkg / rel
            if not fp.exists():
                problems.append(f"{cid}: declared file missing on disk: {rel}")
                continue
            data_sha = sha256(fp)
            actual_sha[rel] = data_sha
            require(fp.stat().st_size == f.get("bytes"), f"{cid}: size mismatch {rel}")
            require(data_sha == f.get("sha256"), f"{cid}: sha256 mismatch {rel}")
            bytes_checked += fp.stat().st_size

        pkg_files_root = pkg / "files"
        disk = {
            str(p.relative_to(pkg)).replace("\\", "/")
            for p in pkg_files_root.rglob("*")
            if p.is_file()
        } if pkg_files_root.is_dir() else set()
        missing_disk = sorted(disk - set(declared))
        missing_decl = sorted(set(declared) - disk)
        require(not missing_disk, f"{cid}: undeclared files on disk: {missing_disk[:5]}")
        require(not missing_decl, f"{cid}: declared but absent: {missing_decl[:5]}")
        extra_top = sorted(
            p.name for p in pkg.iterdir() if p.name not in {"README.md", "interface.effects.fragment.json", "files"}
        )
        require(not extra_top, f"{cid}: unexpected package entries: {extra_top}")

        bundle_files = {rel for rel in declared if rel.startswith("files/bundles/")}
        texture_files = {rel for rel in declared if rel.startswith("files/textures/")}
        inventory_files = {rel for rel in declared if rel.startswith("files/inventories/")}
        require(len(inventory_files) == len(exp["effectDirs"]), f"{cid}: inventory file count mismatch")

        # ---- closure vs bundle-plan ----
        closure = plan_closure(["effects/prefabs/" + d for d in exp["effectDirs"]])
        closure_phys = {plan[name]["physical_file"] for name in closure}
        declared_phys = {rel.rsplit("/", 1)[-1] for rel in bundle_files}
        require(closure_phys == declared_phys, f"{cid}: bundle closure mismatch (plan={len(closure_phys)}, declared={len(declared_phys)})")
        require(len(closure_phys) == exp["closureBundles"], f"{cid}: closure size != expected")
        for physical in sorted(declared_phys):
            ab = physical_to_ab.get(physical)
            if not ab:
                problems.append(f"{cid}: bundle not in plan: {physical}")
                continue
            info = plan[ab]
            rel = "files/bundles/" + physical
            fp = pkg / rel
            if fp.exists():
                require(fp.stat().st_size == info.get("resinfo_size"), f"{cid}: bundle size mismatch {physical} ({ab})")
                require(md5(fp) == info.get("resinfo_md5"), f"{cid}: bundle md5 mismatch {physical} ({ab})")
            orig = BUNDLES_DIR / physical
            if orig.exists():
                require(md5(orig) == info.get("resinfo_md5"), f"{cid}: original bundle md5 mismatch {physical}")
            else:
                problems.append(f"{cid}: original bundle missing {physical}")
            all_bundle_basenames.add(physical)
            counts["bundles"] += 1

        # ---- per-character inventories + assets ----
        dir_inventories: dict[str, dict] = {}
        for d in exp["effectDirs"]:
            inv_rel = f"files/inventories/{d}.json"
            require(inv_rel in declared, f"{cid}: inventory not declared: {inv_rel}")
            inv_path = pkg / inv_rel
            src_inv_path = SOURCE / "inventories" / f"{d}.json"
            require(src_inv_path.exists(), f"{cid}: source inventory missing {d}")
            if not inv_path.exists() or not src_inv_path.exists():
                continue
            require(sha256(inv_path) == sha256(src_inv_path), f"{cid}: package inventory differs from source {d}")
            inv = C.load_json(inv_path)
            dir_inventories[d] = inv
            require(inv.get("effectDir") == d, f"{cid}: inventory effectDir mismatch {d}")
            require(inv.get("abName") == f"effects/prefabs/{d}", f"{cid}: inventory abName mismatch {d}")
            require(inv.get("errors") == [], f"{cid}: inventory errors not empty {d}")
            root_bundle_rel = "files/bundles/" + plan["effects/prefabs/" + d]["physical_file"]
            require(root_bundle_rel in bundle_files, f"{cid}: effect root bundle missing in package {d}")
            require(inv.get("objectCounts", {}).get("ParticleSystem", 0) > 0, f"{cid}: no ParticleSystem in {d}")

        assets = res.get("assets", [])
        require(len(assets) == exp["prefabAssets"], f"{cid}: assets count {len(assets)} != expected")
        asset_by_id: dict[str, dict] = {}
        assets_by_dir: dict[str, list] = {d: [] for d in exp["effectDirs"]}
        for a in assets:
            aid = a.get("id")
            require(isinstance(aid, str) and aid.startswith(identity + ".skin."), f"{cid}: bad asset id {aid}")
            require(aid not in asset_by_id, f"{cid}: duplicate asset id {aid}")
            asset_by_id[aid] = a
            require(a.get("type") == "vfx", f"{cid}/{aid}: type != vfx")
            group_seg = aid.split(".vfx.", 1)[1].split(".", 1)[0] if ".vfx." in aid else ""
            expected_usage = "skill" if group_seg in ("skill1", "skill2", "unique") else group_seg
            require(a.get("usage") == expected_usage, f"{cid}/{aid}: usage {a.get('usage')} != {expected_usage}")
            require(a.get("kind") == "unity-prefab", f"{cid}/{aid}: kind != unity-prefab")
            require(a.get("status") == "not-renderable-with-webview", f"{cid}/{aid}: status unexpected")
            require(a.get("runtimeRequirement") == "unity-particle-runtime", f"{cid}/{aid}: runtimeRequirement unexpected")
            d = a.get("sourceEffectDir")
            require(d in exp["effectDirs"], f"{cid}/{aid}: bad sourceEffectDir {d}")
            if d not in exp["effectDirs"]:
                continue
            assets_by_dir[d].append(a)
            root_phys = plan["effects/prefabs/" + d]["physical_file"]
            require(a.get("bundle") == "files/bundles/" + root_phys, f"{cid}/{aid}: bundle != effect root bundle")
            require(a.get("bundle") in declared, f"{cid}/{aid}: bundle not declared")
            prefab = a.get("prefab", "")
            require(prefab.startswith(f"effects/prefabs/{d}/") and prefab.endswith(".prefab"), f"{cid}/{aid}: bad prefab path {prefab}")
            deps = a.get("dependencies", [])
            require(len(deps) == len(set(deps)), f"{cid}/{aid}: duplicate dependencies")
            require(set(deps) == (bundle_files - {a.get("bundle")}), f"{cid}/{aid}: dependencies != closure minus own bundle")
            require(a.get("sourceInventory") == f"files/inventories/{d}.json", f"{cid}/{aid}: sourceInventory mismatch")
            require(a.get("sourceInventory") in declared, f"{cid}/{aid}: sourceInventory not declared")
            for t in a.get("textureFiles", []):
                require(t in texture_files, f"{cid}/{aid}: textureFile not declared {t}")
            inv = dir_inventories.get(d)
            if inv:
                require(a.get("objectCounts") == inv.get("objectCounts"), f"{cid}/{aid}: objectCounts != inventory")
                expected_tex = {
                    f"files/textures/{inv['slug']}/{pathlib.PurePosixPath(t['file']).name}"
                    for t in inv.get("textures", [])
                }
                require(set(a.get("textureFiles", [])) == expected_tex, f"{cid}/{aid}: textureFiles != effect-dir textures")

        # ---- skins ----
        skins = frag.get("skins", [])
        require(len(skins) == exp["skins"], f"{cid}: skins list length mismatch")
        require(frag.get("defaultSkinId") in {s.get("skinId") for s in skins}, f"{cid}: defaultSkinId not in skins")
        skin_ids = set()
        referenced_by_skins: list[str] = []
        per_skin_asset_count = 0
        for s in skins:
            sid = s.get("skinId")
            require(sid not in skin_ids, f"{cid}: duplicate skin {sid}")
            skin_ids.add(sid)
            require(s.get("isDefault") == (sid == frag.get("defaultSkinId")), f"{cid}/{sid}: isDefault mismatch")
            dirs = s.get("effectDirs", [])
            require(bool(dirs), f"{cid}/{sid}: no effectDirs")
            require(set(dirs) <= set(exp["effectDirs"]), f"{cid}/{sid}: effectDirs outside package")
            union_dirs.update(dirs)
            vfx_ids = s.get("vfxAssetIds", {})
            require(bool(vfx_ids), f"{cid}/{sid}: empty vfxAssetIds")
            skin_asset_ids: list[str] = []
            for group, ids in vfx_ids.items():
                require(isinstance(ids, list) and bool(ids), f"{cid}/{sid}: empty group {group}")
                for aid in ids:
                    require(aid in asset_by_id, f"{cid}/{sid}: asset missing {aid}")
                    prefix = f"{identity}.skin.{sid}.vfx.{group}."
                    require(aid.startswith(prefix), f"{cid}/{sid}: asset id prefix mismatch {aid}")
                    skin_asset_ids.append(aid)
                referenced_by_skins.extend(ids)
            require(len(skin_asset_ids) == len(set(skin_asset_ids)), f"{cid}/{sid}: duplicate asset in skin groups")
            expected_prefabs = set()
            for d in dirs:
                inv = dir_inventories.get(d)
                if inv:
                    for group_prefabs in inv.get("prefabsByGroup", {}).values():
                        expected_prefabs.update(group_prefabs)
            actual_prefabs = {asset_by_id[aid]["prefab"] for aid in skin_asset_ids if aid in asset_by_id}
            require(actual_prefabs == expected_prefabs, f"{cid}/{sid}: prefab coverage mismatch (actual={len(actual_prefabs)}, expected={len(expected_prefabs)})")
            per_skin_asset_count += len(skin_asset_ids)
            counts["skins"] += 1

        require(sorted(referenced_by_skins) == sorted(asset_by_id), f"{cid}: skins vfxAssetIds do not cover assets exactly once")
        require(per_skin_asset_count == len(assets), f"{cid}: per-skin asset sum {per_skin_asset_count} != assets {len(assets)}")

        # ---- skills ----
        skills = frag.get("skills", [])
        skill_refs = 0
        skills_by_group = Counter()
        for s in skills:
            group = s.get("group")
            require(group in GROUP_TO_DIR, f"{cid}: unknown skill group {group}")
            skill_skin = s.get("skillId", 0) // 100
            require(skill_skin in skin_ids, f"{cid}/{s.get('skillId')}: skin {skill_skin} not in skins")
            require(skill_skin == frag.get("defaultSkinId"), f"{cid}/{s.get('skillId')}: skill not on default skin")
            gdir = GROUP_TO_DIR.get(group)
            ids = [e.get("assetId") for e in s.get("effectAssets", [])]
            require(bool(ids), f"{cid}/{s.get('skillId')}: empty effectAssets")
            require(len(ids) == len(set(ids)), f"{cid}/{s.get('skillId')}: duplicate effectAssets")
            for aid in ids:
                require(aid in asset_by_id, f"{cid}/{s.get('skillId')}: asset missing {aid}")
                if gdir:
                    require(aid.startswith(f"{identity}.skin.{skill_skin}.vfx.{gdir}."), f"{cid}/{s.get('skillId')}: asset group mismatch {aid}")
            skin = next((x for x in skins if x.get("skinId") == skill_skin), None)
            if skin and gdir:
                require(set(ids) == set(skin.get("vfxAssetIds", {}).get(gdir, [])), f"{cid}/{s.get('skillId')}: effectAssets != skin vfxAssetIds[{gdir}]")
            skill_refs += len(ids)
            skills_by_group[group] += len(ids)
            counts["skills"] += 1
        require(len(skills) == 10, f"{cid}: expected 10 skill rows, got {len(skills)}")

        # ---- per-dir inventory details ----
        dirs_summary = {}
        for d in exp["effectDirs"]:
            inv = dir_inventories.get(d)
            if not inv:
                continue
            slug = inv["slug"]
            prefabs = {p for group in inv.get("prefabsByGroup", {}).values() for p in group}
            asset_prefabs = {a["prefab"] for a in assets_by_dir[d]}
            require(prefabs == asset_prefabs, f"{cid}/{d}: inventory prefabs != asset prefabs")
            require(len(inv.get("materials", [])) == inv.get("objectCounts", {}).get("Material", 0), f"{cid}/{d}: material count mismatch")
            tex_src = SOURCE / "textures" / slug
            tex_basenames = {pathlib.PurePosixPath(t["file"]).name for t in inv.get("textures", [])}
            if tex_src.is_dir():
                src_files = {p.name for p in tex_src.iterdir() if p.is_file()}
                require(src_files == tex_basenames, f"{cid}/{d}: source texture dir mismatch")
            else:
                problems.append(f"{cid}/{d}: source texture dir missing {slug}")
                src_files = set()
            for t in inv.get("textures", []):
                tpath = ROOT / t["file"]
                require(tpath.exists(), f"{cid}/{d}: texture missing {t['file']}")
                if tpath.exists():
                    require(tpath.stat().st_size == t.get("bytes"), f"{cid}/{d}: texture size mismatch {t['file']}")
                    require(sha256(tpath) == t.get("sha256"), f"{cid}/{d}: texture sha mismatch {t['file']}")
                pkg_tex = pkg / "files" / "textures" / slug / pathlib.PurePosixPath(t["file"]).name
                require(pkg_tex.exists(), f"{cid}/{d}: package texture missing")
                if pkg_tex.exists():
                    require(sha256(pkg_tex) == t.get("sha256"), f"{cid}/{d}: package texture sha mismatch")
            mats_with_tex = sum(
                1 for m in inv.get("materials", []) if any(r.get("path_id") not in (0, None) for r in m.get("texture_references", []))
            )
            counts["textures"] += len(tex_basenames)
            counts["materials"] += len(inv.get("materials", []))
            counts["prefabsUnique"] += len(prefabs)
            dirs_summary[d] = {
                "prefabCount": len(prefabs),
                "textureCount": len(tex_basenames),
                "materialCount": len(inv.get("materials", [])),
                "materialsWithTextureRefs": mats_with_tex,
                "particleSystems": inv.get("objectCounts", {}).get("ParticleSystem", 0),
                "objectCounts": inv.get("objectCounts", {}),
            }
            effect_dirs_report[d] = {
                "characterId": cid,
                **dirs_summary[d],
            }

        counts["filesHashed"] += len(declared)
        counts["skillEffectRefs"] += skill_refs
        counts["characters"] += 1
        pkg_bytes = sum(p.stat().st_size for p in pkg.rglob("*") if p.is_file())
        per_character[str(cid)] = {
            "interfaceId": identity,
            "name": exp["name"],
            "package": entry["package"],
            "skins": exp["skins"],
            "skills": len(skills),
            "skillEffectRefs": skill_refs,
            "skillEffectRefsByGroup": dict(skills_by_group),
            "effectDirs": exp["effectDirs"],
            "closureBundles": len(bundle_files),
            "vfxAssets": len(assets),
            "textures": exp["textures"],
            "packageFilesChecked": len(declared),
            "packageBytes": pkg_bytes,
            "effectDirDetails": dirs_summary,
        }

    require(union_dirs == set(effect_dirs_report), f"source effect dirs mismatch: union={len(union_dirs)} inventories={len(effect_dirs_report)}")
    source_inv_names = {p.stem for p in (SOURCE / "inventories").glob("*.json")}
    require(source_inv_names == set(effect_dirs_report), "extra/missing source inventories")
    counts["effectDirs"] = len(effect_dirs_report)
    counts["uniqueBundles"] = len(all_bundle_basenames)

    result = {
        "format": "re1999-vfx-portable-verification",
        "schemaVersion": "0.1",
        "ok": not problems,
        "problems": problems,
        "version": {"version_name": "4.2.0", "version_code": 190},
        "counts": dict(counts),
        "characters": per_character,
        "effectDirs": effect_dirs_report,
        "bytesChecked": bytes_checked,
        "notes": [
            "Each package is a pre-bake source manifest using `type:\"vfx\", kind:\"unity-prefab\"` inside `art.resources`; r94 accepts only `kind:\"flipbook\"` with fps/frameCount/layers, so these packages are not directly loadable until baked.",
            "Packages contain raw Unity effect prefab bundles plus dependency closure, extracted textures and material/texture-reference inventories; no flipbook frames were baked.",
            "skills[].effectAssets is a filename/group-name heuristic (skill1/skill2/unique/innate/qte) and is not runtime-verified; only the default skin has skill rows.",
            "Non-default skins reference their own prefab groups via skins[].vfxAssetIds; all 408 prefab assets are referenced by skins exactly once.",
        ],
    }

    C.save_json(VFX / "verification.json", result)
    C.save_json(
        ROOT / "reports" / "portable-effects-420.json",
        {
            "format": "re1999-portable-effects-report",
            "stage": "portable-vfx-source-packages-verified",
            "version": {"version_name": "4.2.0", "version_code": 190},
            "selection": {"characters": [3066, 3079, 3083, 3053], "names": ["37", "6", "曲娘", "牙仙"]},
            "verification": "outputs/art-assets/4.2.0-190/vfx/verification.json",
            "vfxIndex": "outputs/art-assets/4.2.0-190/vfx/index.json",
            "handoff": "docs/HANDOFF_CHARACTER_ANIMATION_VFX.md",
            "counts": dict(counts),
        },
    )

    # Attach verification pointer and summary to the vfx index.
    index["verification"] = "outputs/art-assets/4.2.0-190/vfx/verification.json"
    index["summary"] = {
        "characters": counts.get("characters", 0),
        "skins": counts.get("skins", 0),
        "effectDirs": counts.get("effectDirs", 0),
        "skills": counts.get("skills", 0),
        "prefabAssets": sum(v["vfxAssets"] for v in per_character.values()),
        "packageFiles": counts.get("filesHashed", 0),
        "bundles": counts.get("bundles", 0),
        "textures": counts.get("textures", 0),
        "materials": counts.get("materials", 0),
        "uniquePrefabs": counts.get("prefabsUnique", 0),
    }
    C.save_json(VFX / "index.json", index)

    # Cross-link from the top-level 4.2.0 art index.
    art_index_path = ART_OUT / "index.json"
    if art_index_path.exists():
        art_index = C.load_json(art_index_path)
        files = set(art_index.get("files", []))
        files |= {"vfx/", "vfx/index.json", "vfx/verification.json", "vfx/interfaces/", "vfx/source/"}
        art_index["files"] = sorted(files)
        art_index["vfxSummary"] = {
            "characters": index["summary"]["characters"],
            "skins": index["summary"]["skins"],
            "effectDirs": index["summary"]["effectDirs"],
            "skills": index["summary"]["skills"],
            "prefabAssets": index["summary"]["prefabAssets"],
            "uniquePrefabs": index["summary"]["uniquePrefabs"],
            "textures": index["summary"]["textures"],
            "materials": index["summary"]["materials"],
            "closureBundles": index["summary"]["bundles"],
            "uniqueBundles": counts.get("uniqueBundles", 0),
            "packageFiles": index["summary"]["packageFiles"],
            "status": "pre-bake unity-prefab source manifests; no flipbook frames; r94 flipbook validator rejects until baked",
            "index": "outputs/art-assets/4.2.0-190/vfx/index.json",
            "verification": "outputs/art-assets/4.2.0-190/vfx/verification.json",
        }
        runtime_summary = art_index.setdefault("runtimeSummary", {})
        runtime_summary["vfxSourcePackages"] = "outputs/art-assets/4.2.0-190/vfx/index.json"
        runtime_summary["vfxVerification"] = "outputs/art-assets/4.2.0-190/vfx/verification.json"
        C.save_json(art_index_path, art_index)

    print(json.dumps(result, ensure_ascii=False, indent=2))
    if problems:
        sys.exit(1)


if __name__ == "__main__":
    main()
