"""Extract planned 4.2.0/190 art assets offline from pulled snapshot bundles.

Stages:
  roles   - 649 character/skin Spine bundles: textures, skel/atlas, meshes, materials
  icons   - skin icon bundles: matching Sprite/Texture2D occurrences
  fight   - singlebg/fight* bundles: all individual fight sprites (skill icons)
  cards   - four sp_fight_skillcard SpriteAtlas bundles: pages + frame sprites
  effects - all prefab bundle type inventories + selected prefab/shared textures

No game runtime, shader or particle renderer is emulated. Extraction failures
are recorded per bundle and never silently converted into success.
"""
from __future__ import annotations

import argparse
import concurrent.futures
import io
import json
import pathlib
import re
import sys
import time
import traceback
from collections import Counter
from dataclasses import dataclass

from PIL import Image, ImageDraw
from UnityPy import Environment
from UnityPy.enums import TextureFormat
from UnityPy.export import MeshExporter

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import art_assets_420_common as C

EXTRACTED = C.EXTRACTED
ART_OUT = C.ART_OUT

REPRESENTATIVE_EFFECT_DIRS = {
    "v1a4_37",
    "v1a7_37_bnr",
    "v2a2_37_qysc",
    "v3a7_37",
    "v4a2_bzd",
}


def unique_path(directory: pathlib.Path, stem: str, suffix: str, used: set[str]) -> pathlib.Path:
    stem = C.safe_name(stem)
    name = stem + suffix
    index = 2
    while name.lower() in used:
        name = f"{stem}__{index}{suffix}"
        index += 1
    used.add(name.lower())
    return directory / name


def parse_atlas(raw: bytes) -> dict:
    text = raw.decode("utf-8", "replace")
    pages = []
    current = None
    for line in text.splitlines():
        stripped = line.strip()
        if line and not line[0].isspace() and stripped.lower().endswith(".png"):
            current = {"image": stripped, "properties": {}, "regions": 0}
            pages.append(current)
        elif current is not None and ":" in stripped:
            key, value = stripped.split(":", 1)
            if key in {"size", "format", "filter", "repeat", "pma"}:
                current["properties"][key] = value.strip()
            if key == "bounds":
                current["regions"] += 1
    return {
        "pages": pages,
        "region_count": sum(page["regions"] for page in pages),
        "is_multipage": len(pages) > 1,
    }


def parse_skel(raw: bytes) -> dict:
    match = re.search(rb"(?<![0-9])([0-9]+\.[0-9]+\.[0-9]+)(?![0-9])", raw)
    return {"version": match.group(1).decode("ascii") if match else None}


def text_asset_bytes(asset) -> bytes:
    value = asset.m_Script
    if isinstance(value, bytes):
        return value
    for errors in ("surrogateescape", "surrogatepass"):
        try:
            return value.encode("utf-8", errors)
        except UnicodeEncodeError:
            continue
    return value.encode("latin-1", "replace")


def obj_stats(text: str) -> dict:
    counts = Counter()
    max_index = 0
    min_index = None
    for line in text.splitlines():
        if line.startswith("v "):
            counts["vertices"] += 1
        elif line.startswith("vt "):
            counts["uvs"] += 1
        elif line.startswith("vn "):
            counts["normals"] += 1
        elif line.startswith("f "):
            counts["faces"] += 1
            for token in line.split()[1:]:
                first = token.split("/", 1)[0]
                if first:
                    value = int(first)
                    max_index = max(max_index, value)
                    min_index = value if min_index is None else min(min_index, value)
    return {
        "vertices": counts["vertices"],
        "uvs": counts["uvs"],
        "normals": counts["normals"],
        "faces": counts["faces"],
        "min_face_index": min_index,
        "max_face_index": max_index,
        "indices_valid": bool(
            counts["faces"] and min_index and min_index >= 1 and max_index <= counts["vertices"]
        ),
    }


def load_bundle_env(local_path: pathlib.Path):
    raw = local_path.read_bytes()
    offset = raw.find(b"UnityFS\0")
    if offset < 0:
        raise RuntimeError(f"UnityFS header missing: {local_path}")
    env = Environment()
    env.load_file(io.BytesIO(raw[offset:]))
    return env, raw, offset


def list_extracted_files(directory: pathlib.Path) -> list[dict]:
    files = []
    for path in sorted(directory.rglob("*")):
        if path.is_file():
            files.append(
                {
                    "path": path.relative_to(ROOT).as_posix(),
                    "bytes": path.stat().st_size,
                    "sha256": C.sha256_file(path),
                }
            )
    return files


def save_inventory(kind: str, slug: str, payload: dict) -> str:
    path = ART_OUT / "inventories" / kind / (slug + ".json")
    C.save_json(path, payload)
    return path.relative_to(ROOT).as_posix()


def material_record(data, path_id, texture_ids):
    refs = []
    props = getattr(data, "m_SavedProperties", None)
    for pair in getattr(props, "m_TexEnvs", []) if props else []:
        try:
            key, value = pair
            pptr = value.m_Texture
            refs.append(
                {
                    "property": str(key),
                    "file_id": int(getattr(pptr, "m_FileID", 0) or 0),
                    "path_id": int(getattr(pptr, "m_PathID", 0) or 0),
                }
            )
        except Exception:
            continue
    for ref in refs:
        if ref["file_id"] == 0 and ref["path_id"] in texture_ids:
            ref["resolved_in_bundle"] = texture_ids[ref["path_id"]]
    return {
        "name": str(getattr(data, "m_Name", "") or ""),
        "path_id": path_id,
        "texture_references": refs,
    }


def extract_role_bundle(args: tuple[str, str]) -> dict:
    ab_name, local_path_str = args
    local_path = pathlib.Path(local_path_str)
    slug = C.safe_name(ab_name.replace("/", "__"))
    dest = EXTRACTED / "roles" / slug
    started = time.time()
    try:
        (dest / "textures").mkdir(parents=True, exist_ok=True)
        (dest / "spine").mkdir(parents=True, exist_ok=True)
        (dest / "meshes").mkdir(parents=True, exist_ok=True)
        env, _raw, offset = load_bundle_env(local_path)
        type_counts = Counter(obj.type.name for obj in env.objects)
        texture_ids = {}
        textures = []
        meshes = []
        spine_assets = []
        materials = []
        gameobject_names = []
        errors = []
        used_textures = set()
        used_meshes = set()
        used_spines = set()
        for obj in env.objects:
            type_name = obj.type.name
            path_id = getattr(obj, "path_id", None)
            try:
                data = obj.read()
            except Exception as exc:
                errors.append({"type": type_name, "path_id": path_id, "error": repr(exc)})
                continue
            name = str(getattr(data, "m_Name", None) or getattr(data, "name", None) or "")
            if type_name == "Texture2D":
                texture_ids[path_id] = name
                try:
                    img = data.image
                    out = unique_path(dest / "textures", name, ".png", used_textures)
                    img.save(out)
                    with Image.open(out) as check:
                        check.load()
                        if list(check.size) != [int(data.m_Width), int(data.m_Height)]:
                            errors.append({"type": "Texture2D", "name": name, "error": "saved size mismatch"})
                    fmt = int(getattr(data, "m_TextureFormat", 0))
                    textures.append(
                        {
                            "name": name,
                            "path_id": path_id,
                            "width": int(data.m_Width),
                            "height": int(data.m_Height),
                            "format": TextureFormat(fmt).name if fmt in TextureFormat._value2member_map_ else str(fmt),
                            "mip_count": int(getattr(data, "m_MipCount", 0) or 0),
                            "file": out.relative_to(ROOT).as_posix(),
                            "png_size": out.stat().st_size,
                            "png_sha256": C.sha256_file(out),
                            "pillow_mode": img.mode,
                        }
                    )
                except Exception as exc:
                    errors.append({"type": "Texture2D", "name": name, "error": repr(exc)})
            elif type_name == "Mesh":
                try:
                    obj_text = MeshExporter.export_mesh(data, "obj")
                    out = unique_path(dest / "meshes", name, ".obj", used_meshes)
                    out.write_text(obj_text, encoding="utf-8")
                    stats = obj_stats(obj_text)
                    meshes.append(
                        {
                            "name": name,
                            "path_id": path_id,
                            "file": out.relative_to(ROOT).as_posix(),
                            "obj_size": out.stat().st_size,
                            "obj_sha256": C.sha256_file(out),
                            **stats,
                        }
                    )
                except Exception as exc:
                    errors.append({"type": "Mesh", "name": name, "error": repr(exc)})
            elif type_name == "TextAsset":
                try:
                    raw_bytes = text_asset_bytes(data)
                    raw_object = obj.get_raw_data() if hasattr(obj, "get_raw_data") else b""
                    raw_verified = bool(raw_bytes) and raw_bytes in raw_object
                    lower = name.lower()
                    if lower.endswith(".skel"):
                        suffix, kind = ".skel", "spine_skeleton_binary"
                    elif lower.endswith(".atlas"):
                        suffix, kind = ".atlas", "spine_atlas_text"
                    elif raw_bytes.lstrip().startswith(b"{"):
                        suffix, kind = ".json", "json_text_asset"
                    else:
                        suffix, kind = ".bin", "binary_text_asset"
                    stem = name[:-5] if lower.endswith((".skel", ".atlas")) else name
                    out = unique_path(dest / "spine", stem, suffix, used_spines)
                    out.write_bytes(raw_bytes)
                    rec = {
                        "name": name,
                        "path_id": path_id,
                        "kind": kind,
                        "bytes": len(raw_bytes),
                        "sha256": C.sha256_file(out),
                        "file": out.relative_to(ROOT).as_posix(),
                        "raw_bytes_verified_in_unity_object": raw_verified,
                    }
                    if suffix == ".skel":
                        rec.update(parse_skel(raw_bytes))
                    elif suffix == ".atlas":
                        rec["atlas"] = parse_atlas(raw_bytes)
                    elif kind == "json_text_asset":
                        try:
                            payload = json.loads(raw_bytes.decode("utf-8"))
                            skeleton = payload.get("skeleton", {})
                            animations = payload.get("animations", {})
                            rec["spine_json"] = {
                                "version": skeleton.get("spine"),
                                "bones": len(payload.get("bones", [])),
                                "slots": len(payload.get("slots", [])),
                                "animations": list(animations.keys()) if isinstance(animations, dict) else [],
                            }
                        except Exception as exc:
                            rec["json_error"] = repr(exc)
                    spine_assets.append(rec)
                except Exception as exc:
                    errors.append({"type": "TextAsset", "name": name, "error": repr(exc)})
            elif type_name == "Material":
                try:
                    materials.append(material_record(data, path_id, texture_ids))
                except Exception as exc:
                    errors.append({"type": "Material", "name": name, "error": repr(exc)})
            elif type_name == "GameObject":
                gameobject_names.append(name)

        # Cross-check atlas page references against texture files extracted from this bundle.
        texture_basenames = {t["name"] + ".png" for t in textures}
        for spine in spine_assets:
            atlas = spine.get("atlas")
            if atlas:
                for page in atlas.get("pages", []):
                    page_name = pathlib.PurePosixPath(page["image"]).name
                    page["texture_present"] = page_name in texture_basenames
        inventory = {
            "ab_name": ab_name,
            "slug": slug,
            "local_bundle": "original/20261229-091723/bundles/" + C.bundle_physical(ab_name),
            "magic_offset": offset,
            "object_counts": dict(type_counts),
            "textures": textures,
            "meshes": meshes,
            "spine_text_assets": spine_assets,
            "materials": materials,
            "gameobject_names": gameobject_names,
            "errors": errors,
        }
        inventory_path = save_inventory("roles", slug, inventory)
        files = list_extracted_files(dest)
        return {
            "ab_name": ab_name,
            "slug": slug,
            "status": "ok" if not errors else "ok_with_object_errors",
            "inventory": inventory_path,
            "counts": {
                "textures": len(textures),
                "meshes": len(meshes),
                "spine_text_assets": len(spine_assets),
                "materials": len(materials),
                "object_errors": len(errors),
            },
            "texture_dimensions": [[t["name"], t["width"], t["height"]] for t in textures],
            "skel_versions": [s.get("version") for s in spine_assets if s["kind"] == "spine_skeleton_binary"],
            "files": files,
            "elapsed": round(time.time() - started, 3),
        }
    except Exception as exc:
        return {
            "ab_name": ab_name,
            "slug": slug,
            "status": "bundle_error",
            "error": repr(exc),
            "traceback": traceback.format_exc()[-2000:],
            "elapsed": round(time.time() - started, 3),
        }


def extract_icon_bundle(args: tuple[str, str, list[str]]) -> dict:
    ab_name, local_path_str, target_ids = args
    local_path = pathlib.Path(local_path_str)
    target = set(target_ids)
    slug = C.safe_name(ab_name.replace("/", "__"))
    dest = EXTRACTED / "icons" / slug
    started = time.time()
    try:
        (dest / "sprites").mkdir(parents=True, exist_ok=True)
        (dest / "textures").mkdir(parents=True, exist_ok=True)
        env, _raw, _offset = load_bundle_env(local_path)
        type_counts = Counter(obj.type.name for obj in env.objects)
        sprite_records = []
        texture_records = []
        errors = []
        sprite_names = set()
        used_sprite_names = set()
        used_texture_names = set()
        # First read Sprite objects so we know which IDs are handled as cropped sprites.
        pending_textures = []
        for obj in env.objects:
            type_name = obj.type.name
            try:
                data = obj.read()
            except Exception as exc:
                errors.append({"type": type_name, "error": repr(exc)})
                continue
            name = str(getattr(data, "m_Name", None) or getattr(data, "name", None) or "")
            norm = name.rsplit(".", 1)[0]
            if type_name == "Sprite" and norm in target:
                try:
                    img = data.image
                    out = unique_path(dest / "sprites", name, ".png", used_sprite_names)
                    img.save(out)
                    with Image.open(out) as check:
                        check.load()
                        size = list(check.size)
                    rect = getattr(data, "m_Rect", None)
                    rd = getattr(data, "m_RD", None)
                    trect = getattr(rd, "textureRect", None) if rd is not None else None
                    sprite_records.append(
                        {
                            "name": name,
                            "normalizedName": norm,
                            "kind": "sprite",
                            "file": out.relative_to(ROOT).as_posix(),
                            "size": size,
                            "sha256": C.sha256_file(out),
                            "rect": [float(getattr(rect, k, 0)) for k in ("x", "y", "width", "height")] if rect else None,
                            "textureRect": [float(getattr(trect, k, 0)) for k in ("x", "y", "width", "height")] if trect else None,
                        }
                    )
                    sprite_names.add(norm)
                except Exception as exc:
                    errors.append({"type": "Sprite", "name": name, "error": repr(exc)})
            elif type_name == "Texture2D" and norm in target and norm not in sprite_names:
                pending_textures.append((obj, data, name, norm))
        for _obj, data, name, norm in pending_textures:
            if norm in sprite_names:
                continue
            try:
                img = data.image
                out = unique_path(dest / "textures", name, ".png", used_texture_names)
                img.save(out)
                with Image.open(out) as check:
                    check.load()
                    size = list(check.size)
                texture_records.append(
                    {
                        "name": name,
                        "normalizedName": norm,
                        "kind": "texture",
                        "file": out.relative_to(ROOT).as_posix(),
                        "size": size,
                        "width": int(getattr(data, "m_Width", 0) or 0),
                        "height": int(getattr(data, "m_Height", 0) or 0),
                        "sha256": C.sha256_file(out),
                    }
                )
            except Exception as exc:
                errors.append({"type": "Texture2D", "name": name, "error": repr(exc)})
        # Some IDs may be paired Sprite+Texture2D; pick only sprites in that case.
        inventory = {
            "ab_name": ab_name,
            "slug": slug,
            "local_bundle": "original/20261229-091723/bundles/" + C.bundle_physical(ab_name),
            "object_counts": dict(type_counts),
            "target_id_count": len(target),
            "sprites": sprite_records,
            "textures": texture_records,
            "errors": errors,
        }
        inventory_path = save_inventory("icons", slug, inventory)
        files = list_extracted_files(dest)
        return {
            "ab_name": ab_name,
            "slug": slug,
            "status": "ok" if not errors else "ok_with_object_errors",
            "inventory": inventory_path,
            "counts": {"sprites": len(sprite_records), "textures": len(texture_records), "errors": len(errors)},
            "extractedNames": sorted(sprite_names | {t["normalizedName"] for t in texture_records}),
            "files": files,
            "elapsed": round(time.time() - started, 3),
        }
    except Exception as exc:
        return {
            "ab_name": ab_name,
            "slug": slug,
            "status": "bundle_error",
            "error": repr(exc),
            "traceback": traceback.format_exc()[-2000:],
            "elapsed": round(time.time() - started, 3),
        }


def extract_fight_bundle(args: tuple[str, str]) -> dict:
    ab_name, local_path_str = args
    local_path = pathlib.Path(local_path_str)
    slug = C.safe_name(ab_name.replace("/", "__"))
    dest = EXTRACTED / "fight" / slug
    started = time.time()
    try:
        (dest / "sprites").mkdir(parents=True, exist_ok=True)
        (dest / "textures").mkdir(parents=True, exist_ok=True)
        env, _raw, _offset = load_bundle_env(local_path)
        type_counts = Counter(obj.type.name for obj in env.objects)
        sprites = []
        textures = []
        errors = []
        used_sprite_names = set()
        used_texture_names = set()
        all_sprite_objects = []
        texture_objects = []
        for obj in env.objects:
            if obj.type.name == "Sprite":
                all_sprite_objects.append(obj)
            elif obj.type.name == "Texture2D":
                texture_objects.append(obj)
        sprite_object_names = set()
        for obj in all_sprite_objects:
            try:
                data = obj.read()
                name = str(getattr(data, "m_Name", "") or "")
                sprite_object_names.add(name.rsplit(".", 1)[0])
                img = data.image
                out = unique_path(dest / "sprites", name, ".png", used_sprite_names)
                img.save(out)
                with Image.open(out) as check:
                    check.load()
                    size = list(check.size)
                rect = getattr(data, "m_Rect", None)
                sprites.append(
                    {
                        "name": name,
                        "file": out.relative_to(ROOT).as_posix(),
                        "size": size,
                        "sha256": C.sha256_file(out),
                        "rect": [float(getattr(rect, k, 0)) for k in ("x", "y", "width", "height")] if rect else None,
                    }
                )
            except Exception as exc:
                errors.append({"type": "Sprite", "error": repr(exc)})
        # Only keep standalone textures not already represented by a Sprite.
        for obj in texture_objects:
            try:
                data = obj.read()
                name = str(getattr(data, "m_Name", "") or "")
                norm = name.rsplit(".", 1)[0]
                if norm in sprite_object_names:
                    continue
                img = data.image
                out = unique_path(dest / "textures", name, ".png", used_texture_names)
                img.save(out)
                with Image.open(out) as check:
                    check.load()
                    size = list(check.size)
                textures.append(
                    {
                        "name": name,
                        "file": out.relative_to(ROOT).as_posix(),
                        "size": size,
                        "width": int(getattr(data, "m_Width", 0) or 0),
                        "height": int(getattr(data, "m_Height", 0) or 0),
                        "sha256": C.sha256_file(out),
                    }
                )
            except Exception as exc:
                errors.append({"type": "Texture2D", "error": repr(exc)})
        inventory = {
            "ab_name": ab_name,
            "slug": slug,
            "local_bundle": "original/20261229-091723/bundles/" + C.bundle_physical(ab_name),
            "object_counts": dict(type_counts),
            "sprites": sprites,
            "textures": textures,
            "errors": errors,
        }
        inventory_path = save_inventory("fight", slug, inventory)
        files = list_extracted_files(dest)
        return {
            "ab_name": ab_name,
            "slug": slug,
            "status": "ok" if not errors else "ok_with_object_errors",
            "inventory": inventory_path,
            "counts": {"sprites": len(sprites), "textures": len(textures), "errors": len(errors)},
            "files": files,
            "elapsed": round(time.time() - started, 3),
        }
    except Exception as exc:
        return {
            "ab_name": ab_name,
            "slug": slug,
            "status": "bundle_error",
            "error": repr(exc),
            "traceback": traceback.format_exc()[-2000:],
            "elapsed": round(time.time() - started, 3),
        }


def extract_card_bundle(args: tuple[str, str]) -> dict:
    ab_name, local_path_str = args
    local_path = pathlib.Path(local_path_str)
    slug = C.safe_name(ab_name.replace("/", "__"))
    dest = EXTRACTED / "cards" / slug
    started = time.time()
    try:
        (dest / "textures").mkdir(parents=True, exist_ok=True)
        (dest / "sprites").mkdir(parents=True, exist_ok=True)
        env, _raw, _offset = load_bundle_env(local_path)
        type_counts = Counter(obj.type.name for obj in env.objects)
        textures = []
        sprites = []
        atlas_records = []
        errors = []
        used_texture_names = set()
        used_sprite_names = set()
        for obj in env.objects:
            type_name = obj.type.name
            try:
                data = obj.read()
            except Exception as exc:
                errors.append({"type": type_name, "error": repr(exc)})
                continue
            name = str(getattr(data, "m_Name", None) or getattr(data, "name", None) or "")
            if type_name == "Texture2D":
                try:
                    img = data.image
                    out = unique_path(dest / "textures", name, ".png", used_texture_names)
                    img.save(out)
                    with Image.open(out) as check:
                        check.load()
                        size = list(check.size)
                    textures.append(
                        {
                            "name": name,
                            "path_id": getattr(obj, "path_id", None),
                            "file": out.relative_to(ROOT).as_posix(),
                            "size": size,
                            "width": int(getattr(data, "m_Width", 0) or 0),
                            "height": int(getattr(data, "m_Height", 0) or 0),
                            "format": str(getattr(data, "m_TextureFormat", "")),
                            "sha256": C.sha256_file(out),
                        }
                    )
                except Exception as exc:
                    errors.append({"type": "Texture2D", "name": name, "error": repr(exc)})
            elif type_name == "Sprite":
                try:
                    img = data.image
                    out = unique_path(dest / "sprites", name, ".png", used_sprite_names)
                    img.save(out)
                    with Image.open(out) as check:
                        check.load()
                        size = list(check.size)
                    rect = getattr(data, "m_Rect", None)
                    rd = getattr(data, "m_RD", None)
                    trect = getattr(rd, "textureRect", None) if rd is not None else None
                    sprites.append(
                        {
                            "name": name,
                            "path_id": getattr(obj, "path_id", None),
                            "file": out.relative_to(ROOT).as_posix(),
                            "size": size,
                            "sha256": C.sha256_file(out),
                            "rect": [float(getattr(rect, k, 0)) for k in ("x", "y", "width", "height")] if rect else None,
                            "textureRect": [float(getattr(trect, k, 0)) for k in ("x", "y", "width", "height")] if trect else None,
                            "pixelsToUnits": float(getattr(data, "m_PixelsToUnits", 0) or 0),
                            "atlasTags": [str(x) for x in (getattr(data, "m_AtlasTags", []) or [])],
                        }
                    )
                except Exception as exc:
                    errors.append({"type": "Sprite", "name": name, "error": repr(exc)})
            elif type_name == "SpriteAtlas":
                try:
                    packed = getattr(data, "m_PackedSprites", None)
                    names = getattr(data, "m_PackedSpriteNamesToIndex", None)
                    atlas_records.append(
                        {
                            "name": name,
                            "path_id": getattr(obj, "path_id", None),
                            "packedSpriteCount": len(packed) if packed is not None else None,
                            "packedSpriteNames": [str(x) for x in list(names or [])[:300]],
                        }
                    )
                except Exception as exc:
                    errors.append({"type": "SpriteAtlas", "name": name, "error": repr(exc)})
        inventory = {
            "ab_name": ab_name,
            "slug": slug,
            "local_bundle": "original/20261229-091723/bundles/" + C.bundle_physical(ab_name),
            "object_counts": dict(type_counts),
            "textures": textures,
            "sprites": sprites,
            "spriteAtlases": atlas_records,
            "errors": errors,
        }
        inventory_path = save_inventory("cards", slug, inventory)
        files = list_extracted_files(dest)
        return {
            "ab_name": ab_name,
            "slug": slug,
            "status": "ok" if not errors else "ok_with_object_errors",
            "inventory": inventory_path,
            "counts": {"textures": len(textures), "sprites": len(sprites), "atlases": len(atlas_records), "errors": len(errors)},
            "spriteNames": [s["name"] for s in sprites],
            "files": files,
            "elapsed": round(time.time() - started, 3),
        }
    except Exception as exc:
        return {
            "ab_name": ab_name,
            "slug": slug,
            "status": "bundle_error",
            "error": repr(exc),
            "traceback": traceback.format_exc()[-2000:],
            "elapsed": round(time.time() - started, 3),
        }


def extract_effect_prefab(args: tuple[str, str, bool]) -> dict:
    ab_name, local_path_str, representative = args
    local_path = pathlib.Path(local_path_str)
    slug = C.safe_name(ab_name.replace("/", "__"))
    started = time.time()
    dest = EXTRACTED / "effects" / "prefabs" / slug
    try:
        env, _raw, _offset = load_bundle_env(local_path)
        type_counts = Counter(obj.type.name for obj in env.objects)
        textures = []
        materials = []
        errors = []
        if representative:
            (dest / "textures").mkdir(parents=True, exist_ok=True)
            used_texture_names = set()
            texture_ids = {}
            for obj in env.objects:
                type_name = obj.type.name
                try:
                    data = obj.read()
                except Exception as exc:
                    errors.append({"type": type_name, "error": repr(exc)})
                    continue
                name = str(getattr(data, "m_Name", None) or "")
                if type_name == "Texture2D":
                    texture_ids[getattr(obj, "path_id", None)] = name
                    try:
                        img = data.image
                        out = unique_path(dest / "textures", name, ".png", used_texture_names)
                        img.save(out)
                        textures.append(
                            {
                                "name": name,
                                "file": out.relative_to(ROOT).as_posix(),
                                "size": list(img.size),
                                "sha256": C.sha256_file(out),
                            }
                        )
                    except Exception as exc:
                        errors.append({"type": "Texture2D", "name": name, "error": repr(exc)})
                elif type_name == "Material":
                    try:
                        materials.append(material_record(data, getattr(obj, "path_id", None), texture_ids))
                    except Exception as exc:
                        errors.append({"type": "Material", "name": name, "error": repr(exc)})
        inventory = {
            "ab_name": ab_name,
            "slug": slug,
            "role": "prefab",
            "local_bundle": "original/20261229-091723/bundles/" + C.bundle_physical(ab_name),
            "object_counts": dict(type_counts),
            "detailed": representative,
            "textures": textures,
            "materials": materials,
            "errors": errors,
            "note": "Particle systems/shaders are serialized Unity data only; no runtime rendering was performed.",
        }
        inventory_path = save_inventory("effects_prefabs", slug, inventory)
        files = list_extracted_files(dest) if dest.exists() else []
        return {
            "ab_name": ab_name,
            "slug": slug,
            "kind": "prefab",
            "representative": representative,
            "status": "ok" if not errors else "ok_with_object_errors",
            "inventory": inventory_path,
            "counts": {
                "object_types": len(type_counts),
                "textures": len(textures),
                "materials": len(materials),
                "errors": len(errors),
            },
            "object_counts": dict(type_counts),
            "files": files,
            "elapsed": round(time.time() - started, 3),
        }
    except Exception as exc:
        return {
            "ab_name": ab_name,
            "slug": slug,
            "kind": "prefab",
            "representative": representative,
            "status": "bundle_error",
            "error": repr(exc),
            "traceback": traceback.format_exc()[-2000:],
            "elapsed": round(time.time() - started, 3),
        }


def extract_effect_shared(args: tuple[str, str]) -> dict:
    ab_name, local_path_str = args
    local_path = pathlib.Path(local_path_str)
    slug = C.safe_name(ab_name.replace("/", "__"))
    started = time.time()
    dest = EXTRACTED / "effects" / "shared" / slug
    try:
        (dest / "textures").mkdir(parents=True, exist_ok=True)
        env, _raw, _offset = load_bundle_env(local_path)
        type_counts = Counter(obj.type.name for obj in env.objects)
        textures = []
        sprites = []
        errors = []
        used_texture_names = set()
        used_sprite_names = set()
        for obj in env.objects:
            type_name = obj.type.name
            if type_name not in ("Texture2D", "Sprite"):
                continue
            try:
                data = obj.read()
            except Exception as exc:
                errors.append({"type": type_name, "error": repr(exc)})
                continue
            name = str(getattr(data, "m_Name", None) or "")
            try:
                img = data.image
                if type_name == "Sprite":
                    out = unique_path(dest / "textures", name, ".png", used_sprite_names)
                    sprites.append(
                        {
                            "name": name,
                            "file": out.relative_to(ROOT).as_posix(),
                            "size": list(img.size),
                            "sha256": None,
                        }
                    )
                else:
                    out = unique_path(dest / "textures", name, ".png", used_texture_names)
                    textures.append(
                        {
                            "name": name,
                            "file": out.relative_to(ROOT).as_posix(),
                            "size": list(img.size),
                            "width": int(getattr(data, "m_Width", 0) or 0),
                            "height": int(getattr(data, "m_Height", 0) or 0),
                            "sha256": None,
                        }
                    )
                img.save(out)
                with Image.open(out) as check:
                    check.load()
                digest = C.sha256_file(out)
                if type_name == "Sprite":
                    sprites[-1]["sha256"] = digest
                else:
                    textures[-1]["sha256"] = digest
            except Exception as exc:
                errors.append({"type": type_name, "name": name, "error": repr(exc)})
        inventory = {
            "ab_name": ab_name,
            "slug": slug,
            "role": "shared",
            "local_bundle": "original/20261229-091723/bundles/" + C.bundle_physical(ab_name),
            "object_counts": dict(type_counts),
            "textures": textures,
            "sprites": sprites,
            "errors": errors,
            "note": "Only Texture2D/Sprite images are exported. Meshes, AnimationClips, materials and particle systems are indexed by object_counts/name lists elsewhere.",
        }
        inventory_path = save_inventory("effects_shared", slug, inventory)
        files = list_extracted_files(dest)
        return {
            "ab_name": ab_name,
            "slug": slug,
            "kind": "shared",
            "status": "ok" if not errors else "ok_with_object_errors",
            "inventory": inventory_path,
            "counts": {"textures": len(textures), "sprites": len(sprites), "errors": len(errors)},
            "object_counts": dict(type_counts),
            "files": files,
            "elapsed": round(time.time() - started, 3),
        }
    except Exception as exc:
        return {
            "ab_name": ab_name,
            "slug": slug,
            "kind": "shared",
            "status": "bundle_error",
            "error": repr(exc),
            "traceback": traceback.format_exc()[-2000:],
            "elapsed": round(time.time() - started, 3),
        }


def load_available_bundles(plan: dict) -> dict[str, str]:
    pulled_path = ART_OUT / "bundles-pulled.json"
    available = {}
    if pulled_path.exists():
        for record in C.load_json(pulled_path):
            if record.get("status") in ("pulled", "already_present"):
                p = C.find_raw_bundle(record["physical_file"])
                if p.exists():
                    available[record["ab_name"]] = str(p)
    return available


def run_pool(worker, tasks, label: str, max_workers: int = 4) -> list[dict]:
    results = []
    started = time.time()
    total = len(tasks)
    print(f"{label}: {total} tasks, workers={max_workers}", flush=True)
    with concurrent.futures.ProcessPoolExecutor(max_workers=max_workers) as pool:
        futures = {pool.submit(worker, task): task for task in tasks}
        done = 0
        for future in concurrent.futures.as_completed(futures):
            try:
                result = future.result()
            except Exception as exc:
                task = futures[future]
                result = {
                    "ab_name": task[0] if task else None,
                    "status": "worker_error",
                    "error": repr(exc),
                    "traceback": traceback.format_exc()[-2000:],
                }
            results.append(result)
            done += 1
            if done % 10 == 0 or done == total:
                ok = sum(1 for r in results if str(r.get("status", "")).startswith("ok"))
                err = sum(1 for r in results if r.get("status") == "bundle_error")
                print(
                    f"{label}: {done}/{total} ok={ok} bundle_errors={err} elapsed={time.time()-started:.1f}s",
                    flush=True,
                )
            if result.get("status") in ("bundle_error", "worker_error"):
                print(f"ERROR {result.get('ab_name')}: {result.get('error')}", flush=True)
    results.sort(key=lambda r: str(r.get("ab_name") or ""))
    return results


def make_contact_sheet(items: list[tuple[str, str]], output_path: pathlib.Path, cell_w=220, cell_h=320, cols=4):
    if not items:
        return None
    rows = (len(items) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * cell_w, rows * cell_h), (24, 27, 32))
    draw = ImageDraw.Draw(sheet)
    for index, (label, rel_file) in enumerate(items):
        x = (index % cols) * cell_w
        y = (index // cols) * cell_h
        with Image.open(ROOT / rel_file) as image:
            image = image.convert("RGBA")
            image.thumbnail((cell_w - 20, cell_h - 42), Image.Resampling.LANCZOS)
            bg = Image.new("RGBA", image.size, (45, 48, 56, 255))
            bg.alpha_composite(image)
            sheet.paste(bg.convert("RGB"), (x + 10, y + 30))
        draw.text((x + 8, y + 8), label[:38], fill=(240, 240, 240))
        draw.rectangle([x, y, x + cell_w - 1, y + cell_h - 1], outline=(70, 76, 88))
    output_path.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(output_path)
    return output_path


def stage_roles(available: dict[str, str], limit: int | None = None):
    tasks = sorted(
        (name, path)
        for name, path in available.items()
        if name.startswith("roles/") and not name.startswith(("roles_special/", "rolesstory/", "roles_bust/"))
    )
    if limit:
        tasks = tasks[:limit]
    results = run_pool(extract_role_bundle, tasks, "roles", max_workers=4)
    summary = {
        "stage": "roles",
        "bundlesAttempted": len(results),
        "bundlesOk": sum(1 for r in results if r.get("status", "").startswith("ok")),
        "bundleErrors": sum(1 for r in results if r.get("status") == "bundle_error"),
        "textures": sum(r.get("counts", {}).get("textures", 0) for r in results),
        "meshes": sum(r.get("counts", {}).get("meshes", 0) for r in results),
        "spineTextAssets": sum(r.get("counts", {}).get("spine_text_assets", 0) for r in results),
        "materials": sum(r.get("counts", {}).get("materials", 0) for r in results),
        "objectErrors": sum(r.get("counts", {}).get("object_errors", 0) for r in results),
        "files": sum(len(r.get("files", [])) for r in results),
        "results": results,
    }
    C.save_json(ART_OUT / "extracted-roles.json", summary)
    print(json.dumps({k: v for k, v in summary.items() if k != "results"}, ensure_ascii=False, indent=2), flush=True)
    return summary


def stage_icons(available: dict[str, str], limit: int | None = None):
    icons_doc = C.load_json(ART_OUT / "icons.json")
    target_ids = sorted(icons_doc["iconAssets"].keys())
    tasks = sorted((name, path, target_ids) for name, path in available.items() if name in set(icons_doc["bundles"]))
    if limit:
        tasks = tasks[:limit]
    results = run_pool(extract_icon_bundle, tasks, "icons", max_workers=4)
    summary = {
        "stage": "icons",
        "bundlesAttempted": len(results),
        "bundlesOk": sum(1 for r in results if r.get("status", "").startswith("ok")),
        "bundleErrors": sum(1 for r in results if r.get("status") == "bundle_error"),
        "sprites": sum(r.get("counts", {}).get("sprites", 0) for r in results),
        "textures": sum(r.get("counts", {}).get("textures", 0) for r in results),
        "objectErrors": sum(r.get("counts", {}).get("errors", 0) for r in results),
        "files": sum(len(r.get("files", [])) for r in results),
        "results": results,
    }
    C.save_json(ART_OUT / "extracted-icons.json", summary)
    print(json.dumps({k: v for k, v in summary.items() if k != "results"}, ensure_ascii=False, indent=2), flush=True)
    return summary


def stage_fight(available: dict[str, str], limit: int | None = None):
    plan = C.load_json(ART_OUT / "bundle-plan.json")
    names = set(plan["groups"]["fight_images"])
    tasks = sorted((name, path) for name, path in available.items() if name in names)
    if limit:
        tasks = tasks[:limit]
    results = run_pool(extract_fight_bundle, tasks, "fight", max_workers=4)
    summary = {
        "stage": "fight",
        "bundlesAttempted": len(results),
        "bundlesOk": sum(1 for r in results if r.get("status", "").startswith("ok")),
        "bundleErrors": sum(1 for r in results if r.get("status") == "bundle_error"),
        "sprites": sum(r.get("counts", {}).get("sprites", 0) for r in results),
        "textures": sum(r.get("counts", {}).get("textures", 0) for r in results),
        "objectErrors": sum(r.get("counts", {}).get("errors", 0) for r in results),
        "files": sum(len(r.get("files", [])) for r in results),
        "results": results,
    }
    C.save_json(ART_OUT / "extracted-fight.json", summary)
    print(json.dumps({k: v for k, v in summary.items() if k != "results"}, ensure_ascii=False, indent=2), flush=True)
    return summary


def stage_cards(available: dict[str, str]):
    plan = C.load_json(ART_OUT / "bundle-plan.json")
    names = sorted(plan["groups"]["card_atlases"])
    tasks = [(name, available[name]) for name in names if name in available]
    results = run_pool(extract_card_bundle, tasks, "cards", max_workers=2)
    summary = {
        "stage": "cards",
        "bundlesAttempted": len(results),
        "bundlesOk": sum(1 for r in results if r.get("status", "").startswith("ok")),
        "bundleErrors": sum(1 for r in results if r.get("status") == "bundle_error"),
        "textures": sum(r.get("counts", {}).get("textures", 0) for r in results),
        "sprites": sum(r.get("counts", {}).get("sprites", 0) for r in results),
        "atlases": sum(r.get("counts", {}).get("atlases", 0) for r in results),
        "objectErrors": sum(r.get("counts", {}).get("errors", 0) for r in results),
        "files": sum(len(r.get("files", [])) for r in results),
        "results": results,
    }
    # Preview sheets and sprite index from inventories.
    previews = []
    sprite_index = {}
    for name in names:
        slug = C.safe_name(name.replace("/", "__"))
        inv_path = ART_OUT / "inventories" / "cards" / (slug + ".json")
        if not inv_path.exists():
            continue
        inv = C.load_json(inv_path)
        sprite_index[name] = [s["name"] for s in inv.get("sprites", [])]
        items = [(s["name"], s["file"]) for s in inv.get("sprites", [])]
        if len(items) > 60 and "skillcard" not in name.lower():
            items = items[:60]
        out = make_contact_sheet(items, ART_OUT / "previews" / f"cards-{slug}.png", cell_w=210, cell_h=300, cols=5)
        if out:
            previews.append(out.relative_to(ROOT).as_posix())
    summary["previews"] = previews
    summary["spriteIndex"] = sprite_index
    C.save_json(ART_OUT / "extracted-cards.json", summary)
    print(json.dumps({k: v for k, v in summary.items() if k != "results"}, ensure_ascii=False, indent=2), flush=True)
    return summary


def stage_effects(available: dict[str, str], limit: int | None = None):
    plan = C.load_json(ART_OUT / "bundle-plan.json")
    prefab_names = sorted(plan["groups"]["effect_prefabs"])
    shared_names = sorted(plan["groups"]["effect_shared"])
    prefab_tasks = []
    for name in prefab_names:
        if name not in available:
            continue
        dirname = name.split("/")[2]
        prefab_tasks.append((name, available[name], dirname in REPRESENTATIVE_EFFECT_DIRS))
    if limit:
        prefab_tasks = prefab_tasks[:limit]
    prefab_results = run_pool(extract_effect_prefab, prefab_tasks, "effects-prefabs", max_workers=4)
    shared_tasks = [(name, available[name]) for name in shared_names if name in available]
    if limit:
        shared_tasks = shared_tasks[:limit]
    shared_results = run_pool(extract_effect_shared, shared_tasks, "effects-shared", max_workers=3)
    results = prefab_results + shared_results
    summary = {
        "stage": "effects",
        "bundlesAttempted": len(results),
        "bundlesOk": sum(1 for r in results if r.get("status", "").startswith("ok")),
        "bundleErrors": sum(1 for r in results if r.get("status") == "bundle_error"),
        "prefabBundles": len(prefab_results),
        "sharedBundles": len(shared_results),
        "representativePrefabBundles": sum(1 for r in prefab_results if r.get("representative")),
        "textures": sum(r.get("counts", {}).get("textures", 0) for r in results),
        "sprites": sum(r.get("counts", {}).get("sprites", 0) for r in results),
        "materialsDetailed": sum(r.get("counts", {}).get("materials", 0) for r in results),
        "objectErrors": sum(r.get("counts", {}).get("errors", 0) for r in results),
        "files": sum(len(r.get("files", [])) for r in results),
        "results": results,
    }
    C.save_json(ART_OUT / "extracted-effects.json", summary)
    print(json.dumps({k: v for k, v in summary.items() if k != "results"}, ensure_ascii=False, indent=2), flush=True)
    return summary


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--stage", choices=["roles", "icons", "fight", "cards", "effects", "all"], required=True)
    parser.add_argument("--limit", type=int, default=None, help="Debug only: limit number of bundles per stage")
    args = parser.parse_args()
    plan = C.load_json(ART_OUT / "bundle-plan.json")
    available = load_available_bundles(plan)
    print("available pulled bundles:", len(available), flush=True)
    if args.stage in ("roles", "all"):
        stage_roles(available, args.limit)
    if args.stage in ("icons", "all"):
        stage_icons(available, args.limit)
    if args.stage in ("fight", "all"):
        stage_fight(available, args.limit)
    if args.stage in ("cards", "all"):
        stage_cards(available)
    if args.stage in ("effects", "all"):
        stage_effects(available, args.limit)


if __name__ == "__main__":
    main()
