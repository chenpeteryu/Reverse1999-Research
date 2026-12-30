#!/usr/bin/env python3
"""Validate self-contained art.resources in character/stage interface JSON.

Each interface must carry its own files under resources/interfaces/... and
declare them in art.resources; asset ids may not be borrowed from installed
Resource Packs or another interface.
"""

from __future__ import annotations

import hashlib
import json
import re
import sys
from pathlib import Path
from typing import Any

APP_ROOT = Path(__file__).resolve().parents[1]
RESOURCES_ROOT = APP_ROOT / "resources"
CHARACTERS_DIR = APP_ROOT / "data" / "characters"
STAGES_DIR = APP_ROOT / "data" / "stages"
ASSET_ID_RE = re.compile(r"^[a-z0-9][a-z0-9._-]{1,127}$")
SHA256_RE = re.compile(r"^[0-9a-f]{64}$")


def load_json(path: Path) -> Any:
    return json.loads(path.read_text(encoding="utf-8-sig"))


def safe_relative(value: Any) -> bool:
    if not isinstance(value, str) or not value:
        return False
    if "\\" in value or value.startswith("/") or ":" in value:
        return False
    return all(part not in ("", ".", "..") for part in value.split("/"))


def validate_document(
    path: Path,
    kind: str,
    errors: list[str],
    asset_owner: dict[str, str],
    root_owner: dict[str, str],
) -> dict[str, Any]:
    doc = load_json(path)
    fragment = path.parent / "runtime.fragment.json"
    if path.name=="definition.json" and fragment.is_file():
        fx = load_json(fragment)
        base = doc["art"]["resources"]
        extra = fx["art"]["resources"]
        if fx["interfaceId"]!=doc["id"] or extra["root"]!=base["root"]:
            errors.append(f"{fragment}: wrong interface or root")
            return
        for key in ("files","assets"):
            base[key].extend(extra[key])
        skills = {s["id"]:s for s in doc["skills"]}
        for row in fx["skills"]:
            if row["id"] not in skills:
                errors.append(f"{fragment}: unknown skill {row['id']}")
                continue
            skills[row["id"]].setdefault("effectAssets",[]).extend(row["effectAssets"])
    label = f"{kind}:{path.name}"
    art = doc.get("art")
    resources = art.get("resources") if isinstance(art, dict) else None
    if not isinstance(resources, dict):
        errors.append(f"{label}: missing art.resources")
        return {}
    root_rel = resources.get("root")
    if not safe_relative(root_rel) or not str(root_rel).startswith("interfaces/"):
        errors.append(f"{label}: art.resources.root must be a safe path under interfaces/")
        return {}
    root = RESOURCES_ROOT / root_rel
    if not root.is_dir() or root.is_symlink():
        errors.append(f"{label}: interface art root missing: {root_rel}")
        return {}
    root_key = root_rel.lower()
    for existing_root, owner in root_owner.items():
        if root_key == existing_root or root_key.startswith(existing_root + "/") or existing_root.startswith(root_key + "/"):
            errors.append(f"{label}: art.resources.root {root_rel} overlaps {owner}'s {existing_root}")
            return {}
    root_owner[root_key] = label

    declared: dict[str, str] = {}
    files = resources.get("files")
    if not isinstance(files, list) or not files:
        errors.append(f"{label}: art.resources.files must be non-empty")
        files = []
    for i, entry in enumerate(files):
        at = f"{label}: art.resources.files[{i}]"
        if not isinstance(entry, dict):
            errors.append(f"{at}: must be an object")
            continue
        rel = entry.get("path")
        size = entry.get("bytes")
        digest = entry.get("sha256")
        if not safe_relative(rel) or not str(rel).startswith("files/") or rel.lower() in declared:
            errors.append(f"{at}: invalid/duplicate path")
            continue
        if not isinstance(size, int) or size < 0:
            errors.append(f"{at}: bytes must be a non-negative integer")
            continue
        if not isinstance(digest, str) or not SHA256_RE.fullmatch(digest):
            errors.append(f"{at}: sha256 must be 64 lowercase hex characters")
            continue
        file_path = root / rel
        if not file_path.is_file() or file_path.is_symlink():
            errors.append(f"{at}: missing file {rel}")
            continue
        actual = file_path.read_bytes()
        if len(actual) != size:
            errors.append(f"{at}: byte size mismatch for {rel}")
            continue
        if hashlib.sha256(actual).hexdigest() != digest:
            errors.append(f"{at}: SHA-256 mismatch for {rel}")
            continue
        declared[rel.lower()] = str(rel)

    actual_files = {
        p.relative_to(root).as_posix().lower()
        for p in (root / "files").rglob("*")
        if p.is_file()
    } if (root / "files").is_dir() else set()
    for extra in sorted(actual_files - set(declared)):
        errors.append(f"{label}: file exists under files/ but is not declared in art.resources.files: {extra}")

    assets = resources.get("assets")
    if not isinstance(assets, list) or not assets:
        errors.append(f"{label}: art.resources.assets must be non-empty")
        assets = []
    local_assets: dict[str, dict[str, Any]] = {}
    for i, asset in enumerate(assets):
        at = f"{label}: art.resources.assets[{i}]"
        if not isinstance(asset, dict):
            errors.append(f"{at}: must be an object")
            continue
        asset_id = asset.get("id")
        if not isinstance(asset_id, str) or not ASSET_ID_RE.fullmatch(asset_id):
            errors.append(f"{at}: invalid id")
            continue
        if asset_id in local_assets:
            errors.append(f"{at}: duplicate local assetId {asset_id}")
            continue
        if asset_id in asset_owner and asset_owner[asset_id] != label:
            errors.append(f"{at}: assetId {asset_id} already owned by {asset_owner[asset_id]}")
        asset_owner[asset_id] = label
        local_assets[asset_id] = asset
        if not isinstance(asset.get("usage"), str) or not asset.get("usage"):
            errors.append(f"{at}: usage is required")
        asset_type = asset.get("type")
        if asset_type == "spine":
            if asset.get("skeletonFormat") not in ("binary", "json"):
                errors.append(f"{at}: skeletonFormat must be binary/json")
            if not isinstance(asset.get("spineVersion"), str) or not asset.get("spineVersion"):
                errors.append(f"{at}: spineVersion is required")
            pages = asset.get("pages")
            if not isinstance(pages, dict) or not pages:
                errors.append(f"{at}: pages must be a non-empty object")
                pages = {}
            for field, value in [("skeleton", asset.get("skeleton")), ("atlas", asset.get("atlas")),
                                 *[(f"pages.{k}", v) for k, v in pages.items()]]:
                if not isinstance(value, str) or value.lower() not in declared:
                    errors.append(f"{at}: {field} must reference a declared file")
        elif asset_type == "vfx":
            fps, count = asset.get("fps"), asset.get("frameCount")
            layers = asset.get("layers")
            if (asset.get("kind") != "flipbook" or asset.get("usage") != "skill" or
                type(fps) is not int or not 1 <= fps <= 240 or type(count) is not int or not 1 <= count <= 4096
                or not isinstance(layers,list) or not 1 <= len(layers) <= 16):
                errors.append(f"{at}: invalid flipbook metadata")
                continue
            for layer in layers:
                frames = layer.get("frames") if isinstance(layer,dict) else None
                if (not isinstance(frames,list) or len(frames)!=count or
                    any(not isinstance(p,str) or not p.endswith(".png") or p.lower() not in declared for p in frames)):
                    errors.append(f"{at}: invalid flipbook frames")
        elif asset_type == "image":
            value = asset.get("path")
            if not isinstance(value, str) or value.lower() not in declared:
                errors.append(f"{at}: path must reference a declared file")
        else:
            errors.append(f"{at}: unsupported asset type {asset_type!r}")

    if kind == "character":
        for skill in doc.get("skills",[]):
            for fx in skill.get("effectAssets",[]):
                if local_assets.get(fx.get("assetId"),{}).get("type") not in ("image","vfx"):
                    errors.append(f"{label}: invalid skill effect reference")
        battle_id = art.get("battleAssetId")
        if not isinstance(battle_id, str) or battle_id not in local_assets:
            errors.append(f"{label}: art.battleAssetId must be declared in this interface")
        elif local_assets[battle_id].get("type") != "spine":
            errors.append(f"{label}: art.battleAssetId must reference a spine asset")
        for field, usage in [("formationAssetId","formation"),("rosterAssetId","roster")]:
            if field in art:
                asset = local_assets.get(art[field], {})
                if asset.get("type") != "image" or asset.get("usage") != usage:
                    errors.append(f"{label}: invalid {field} reference")
        if art.get("nativeFacing","unknown") not in ("left","right","unknown"):
            errors.append(f"{label}: invalid nativeFacing")
        if "animationCatalog" in art:
            anims = art["animationCatalog"].get(battle_id, {}).get("animations")
            if not isinstance(anims,list) or not all(isinstance(a.get("name"),str) for a in anims):
                errors.append(f"{label}: invalid animationCatalog")
        portrait_id = art.get("portraitAssetId")
        if portrait_id:
            if portrait_id not in local_assets or local_assets[portrait_id].get("type") != "image":
                errors.append(f"{label}: art.portraitAssetId must reference a local image asset")
    else:
        chapter = doc.get("chapter") if isinstance(doc.get("chapter"), dict) else {}
        scene = doc.get("scene") if isinstance(doc.get("scene"), dict) else {}
        for field, asset_id in [
            ("chapter.coverAssetId", chapter.get("coverAssetId")),
            ("scene.backgroundAssetId", scene.get("backgroundAssetId")),
        ]:
            if not isinstance(asset_id, str) or asset_id not in local_assets:
                errors.append(f"{label}: {field} must be declared in this stage interface")
            elif local_assets[asset_id].get("type") != "image":
                errors.append(f"{label}: {field} must reference a local image asset")
    return local_assets


def main() -> int:
    errors: list[str] = []
    asset_owner: dict[str, str] = {}
    root_owner: dict[str, str] = {}
    count = 0
    for category in ("characters", "enemies", "stages"):
        for path in sorted((RESOURCES_ROOT / "interfaces" / category).glob("*/definition.json")):
            doc = load_json(path)
            resources = doc.get("art", {}).get("resources")
            if resources is None and doc.get("format") == "local-v1":
                continue
            if not resources or resources.get("root") != path.parent.relative_to(RESOURCES_ROOT).as_posix():
                errors.append(f"{path}: expected art root inside its own package")
                continue
            validate_document(path, "stage" if category=="stages" else "character", errors, asset_owner, root_owner)
            count += 1
    for path in sorted(CHARACTERS_DIR.glob("*.json")):
        validate_document(path, "character", errors, asset_owner, root_owner)
        count += 1
    for path in sorted((CHARACTERS_DIR.parent / "addons").glob("*.json")):
        if "resources" in load_json(path).get("art", {}):
            validate_document(path, "character", errors, asset_owner, root_owner)
            count += 1
    for path in sorted(STAGES_DIR.glob("*.json")):
        validate_document(path, "stage", errors, asset_owner, root_owner)
        count += 1
    if errors:
        for error in errors:
            print(f"[FAIL] {error}")
        print(f"interface art: {len(errors)} error(s) across {count} interface(s)")
        return 1
    print(f"interface art: OK ({count} interfaces, {len(asset_owner)} local assets)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
