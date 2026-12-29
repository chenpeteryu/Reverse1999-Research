"""Verify pulled 4.2.0/190 art bundles and all extracted art files.

Writes:
  outputs/art-assets/4.2.0-190/extracted-manifest.json
  outputs/art-assets/4.2.0-190/verification.json
  reports/art-assets-420.json
"""
from __future__ import annotations

import datetime
import hashlib
import json
import pathlib
import sys
import time
from collections import Counter, defaultdict

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import art_assets_420_common as C
import extract_art_assets_420 as E

ART_OUT = C.ART_OUT
EXTRACTED = C.EXTRACTED


def main():
    started = time.time()
    plan = C.load_json(ART_OUT / "bundle-plan.json")
    problems = []
    warnings = []

    # 1) Verify planned raw bundles.
    pulled_report = C.load_json(ART_OUT / "bundles-pulled.json")
    pulled = {r["ab_name"]: r for r in pulled_report}
    raw_ok = 0
    raw_missing = 0
    raw_checked = 0
    for name in sorted(plan["bundles"]):
        rec = pulled.get(name)
        if not rec or rec.get("status") not in ("pulled", "already_present"):
            raw_missing += 1
            problems.append(f"raw bundle not pulled: {name} ({rec.get('status') if rec else 'no record'})")
            continue
        path = ROOT / rec["local_path"]
        if not path.exists():
            raw_missing += 1
            problems.append(f"raw bundle missing on disk: {rec['local_path']}")
            continue
        expected_size = plan["bundles"][name].get("resinfo_size")
        expected_md5 = plan["bundles"][name].get("resinfo_md5")
        if expected_size is not None and path.stat().st_size != expected_size:
            problems.append(f"raw bundle size mismatch: {name}")
        actual_md5 = C.md5_file(path)
        if expected_md5 and actual_md5 != expected_md5:
            problems.append(f"raw bundle md5 mismatch: {name}")
        raw_checked += 1
        raw_ok += 1

    # 2) Gather expected extracted files from stage summaries.
    stage_names = ["roles", "icons", "fight", "cards", "effects"]
    stage_summaries = {}
    expected_files = {}
    stage_errors = []
    for stage in stage_names:
        p = ART_OUT / f"extracted-{stage}.json"
        if not p.exists():
            problems.append(f"missing stage summary: {p.name}")
            continue
        doc = C.load_json(p)
        stage_summaries[stage] = {k: v for k, v in doc.items() if k != "results"}
        for result in doc.get("results", []):
            if result.get("status") == "bundle_error":
                stage_errors.append(f"{stage}:{result.get('ab_name')}: {result.get('error')}")
            for f in result.get("files", []):
                expected_files[f["path"]] = f
        if stage == "roles":
            pass

    # 3) Walk extracted tree and validate each file.
    extracted_files = []
    ext_counts = Counter()
    category_counts = Counter()
    category_bytes = defaultdict(int)
    png_ok = 0
    skel_versions = Counter()
    atlas_pages = 0
    atlas_regions = 0
    obj_ok = 0
    obj_count = 0
    for path in sorted(EXTRACTED.rglob("*")):
        if not path.is_file():
            continue
        rel = path.relative_to(ROOT).as_posix()
        size = path.stat().st_size
        digest = C.sha256_file(path)
        rec = {"path": rel, "bytes": size, "sha256": digest}
        extracted_files.append(rec)
        ext = path.suffix.lower()
        ext_counts[ext] += 1
        parts = path.relative_to(EXTRACTED).parts
        category = parts[0] if parts else ""
        if category == "effects" and len(parts) > 1:
            category = "effects/" + parts[1]
        category_counts[category] += 1
        category_bytes[category] += size
        if rel not in expected_files:
            warnings.append(f"extracted file not listed by a stage summary: {rel}")
        elif expected_files[rel]["sha256"] != digest:
            problems.append(f"extracted file sha256 differs from stage summary: {rel}")
        if ext == ".png":
            try:
                with Image.open(path) as img:
                    img.load()
                    if img.size[0] <= 0 or img.size[1] <= 0:
                        problems.append(f"invalid PNG size: {rel}")
                    else:
                        png_ok += 1
            except Exception as exc:
                problems.append(f"PNG decode failed: {rel}: {exc}")
        elif ext == ".skel":
            try:
                parsed = E.parse_skel(path.read_bytes())
                version = parsed.get("version")
                skel_versions[str(version)] += 1
                if not version:
                    warnings.append(f"Spine version not found in {rel}")
            except Exception as exc:
                problems.append(f"skel parse failed: {rel}: {exc}")
        elif ext == ".atlas":
            try:
                atlas = E.parse_atlas(path.read_bytes())
                atlas_pages += len(atlas["pages"])
                atlas_regions += atlas["region_count"]
                if atlas["region_count"] <= 0:
                    problems.append(f"Empty Spine atlas: {rel}")
                # Check page images beside the bundle textures directory.
                textures_dir = path.parent.parent / "textures"
                for page in atlas["pages"]:
                    page_name = pathlib.PurePosixPath(page["image"]).name
                    if not (textures_dir / page_name).exists():
                        problems.append(f"atlas page texture missing for {rel}: {page['image']}")
            except Exception as exc:
                problems.append(f"atlas parse failed: {rel}: {exc}")
        elif ext == ".obj":
            obj_count += 1
            try:
                stats = E.obj_stats(path.read_text(encoding="utf-8", errors="replace"))
                if not stats["indices_valid"]:
                    problems.append(f"invalid OBJ indices: {rel}")
                else:
                    obj_ok += 1
            except Exception as exc:
                problems.append(f"OBJ parse failed: {rel}: {exc}")
        elif ext == ".json":
            try:
                json.loads(path.read_text(encoding="utf-8"))
            except Exception as exc:
                problems.append(f"JSON parse failed: {rel}: {exc}")

    # 4) Verify stage-level bundle coverage against the plan groups.
    group_summary = {}
    for stage, group_name in [
        ("roles", "roles"),
        ("icons", "icons"),
        ("fight", "fight_images"),
        ("cards", "card_atlases"),
    ]:
        stage_doc = stage_summaries.get(stage, {})
        planned = len(plan["groups"][group_name])
        attempted = stage_doc.get("bundlesAttempted")
        group_summary[stage] = {"planned": planned, "attempted": attempted}
        if attempted != planned:
            problems.append(f"stage {stage} attempted {attempted} of planned {planned}")
    effects_doc = stage_summaries.get("effects", {})
    planned_effects = len(plan["groups"]["effect_prefabs"]) + len(plan["groups"]["effect_shared"])
    if effects_doc.get("bundlesAttempted") != planned_effects:
        problems.append(
            f"effects attempted {effects_doc.get('bundlesAttempted')} of planned {planned_effects}"
        )
    if stage_errors:
        problems.extend(stage_errors)

    # 5) Summaries and output files.
    extracted_bytes = sum(r["bytes"] for r in extracted_files)
    C.save_json(ART_OUT / "extracted-manifest.json", extracted_files)
    verification = {
        "stage": "verify",
        "ok": not problems,
        "problems": problems,
        "warnings": warnings[:500],
        "warningCount": len(warnings),
        "counts": {
            "rawBundlesChecked": raw_checked,
            "rawBundlesMissing": raw_missing,
            "extractedFiles": len(extracted_files),
            "extractedBytes": extracted_bytes,
            "extractedMB": round(extracted_bytes / 1e6, 1),
            "pngDecoded": png_ok,
            "extensions": dict(ext_counts),
            "categories": dict(category_counts),
            "categoryBytes": dict(category_bytes),
            "spineSkeletonVersions": dict(skel_versions),
            "atlasPages": atlas_pages,
            "atlasRegions": atlas_regions,
            "objCount": obj_count,
            "objValid": obj_ok,
        },
        "packages": group_summary,
        "elapsedSeconds": round(time.time() - started, 1),
    }
    C.save_json(ART_OUT / "verification.json", verification)

    roles_doc = stage_summaries.get("roles", {})
    icons_doc = stage_summaries.get("icons", {})
    fight_doc = stage_summaries.get("fight", {})
    cards_doc = stage_summaries.get("cards", {})
    effects_doc_summary = stage_summaries.get("effects", {})
    report = {
        "format": "re1999-art-assets-report",
        "stage": "extracted-and-verified",
        "generatedAt": datetime.datetime.now().isoformat(timespec="seconds"),
        "version": plan["version"],
        "snapshot": plan["snapshot"],
        "scope": {
            "characters": "All skin records with role bundles present in the 4.2.0 allmanifest; Spine skeletons, atlases, textures, meshes, materials.",
            "icons": "All skin icon-field IDs matched by asset basename across allmanifest bundles; every occurrence extracted.",
            "handCards": "Four sp_fight_skillcard SpriteAtlas bundles plus singlebg/fight* sprite sheets (skill icons and fight UI art).",
            "effects": "All 846 effect prefab bundles indexed by object counts; 67 effect shared bundles have Texture2D/Sprite images extracted; five representative prefab bundles have detailed materials/textures.",
            "notDone": [
                "Live2D role bundles (340 bundles, 1.5 GB) are indexed only; no Live2D extraction.",
                "Effect prefabs are not rendered; Unity ParticleSystem/shader/animation runtime is not emulated.",
                "No game-server or in-game runtime verification was performed.",
            ],
        },
        "summaries": {
            "plan": plan["summary"],
            "pull": C.load_json(ART_OUT / "pull-report.json") if (ART_OUT / "pull-report.json").exists() else None,
            "roles": roles_doc,
            "icons": icons_doc,
            "fight": fight_doc,
            "cards": {k: v for k, v in cards_doc.items() if k != "spriteIndex"},
            "effects": effects_doc_summary,
            "verification": {
                "ok": verification["ok"],
                "problemCount": len(problems),
                "warningCount": len(warnings),
                **verification["counts"],
            },
        },
        "files": {
            "plan": "outputs/art-assets/4.2.0-190/bundle-plan.json",
            "extractedManifest": "outputs/art-assets/4.2.0-190/extracted-manifest.json",
            "verification": "outputs/art-assets/4.2.0-190/verification.json",
            "skins": "outputs/art-assets/4.2.0-190/skins.json",
            "characters": "outputs/art-assets/4.2.0-190/characters.json",
            "icons": "outputs/art-assets/4.2.0-190/icons.json",
            "cards": "outputs/art-assets/4.2.0-190/cards.json",
            "skillIcons": "outputs/art-assets/4.2.0-190/skill-icons.json",
            "effects": "outputs/art-assets/4.2.0-190/effects.json",
            "extractedRoot": "extracted/art-assets/4.2.0-190/",
        },
    }
    C.save_json(C.REPORT, report)
    print(
        json.dumps(
            {
                "ok": verification["ok"],
                "problems": len(problems),
                "warnings": len(warnings),
                **verification["counts"],
                "elapsedSeconds": verification["elapsedSeconds"],
            },
            ensure_ascii=False,
            indent=2,
        )
    )
    if problems:
        print("FIRST PROBLEMS:")
        for p in problems[:30]:
            print(" ", p)
        sys.exit(1)


if __name__ == "__main__":
    main()
