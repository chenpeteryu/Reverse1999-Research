"""Extract selected enemy/stage art from pulled 4.2.0 bundles (offline)."""
from __future__ import annotations

import hashlib
import io
import json
import pathlib
import re
import sys
from collections import Counter, defaultdict

from PIL import Image, ImageDraw
from UnityPy import Environment
from UnityPy.export import MeshExporter
from UnityPy.enums import TextureFormat

ROOT = pathlib.Path(__file__).resolve().parents[1]
ART_OUT = ROOT / "outputs" / "basic-test" / "art"
REPORT = ROOT / "reports" / "basic-test-art.json"
EXTRACTED = ROOT / "extracted" / "basic-test" / "art"
PLAN = ART_OUT / "bundle-plan.json"
PULLED = ART_OUT / "bundles-pulled.json"

# Root assets to extract. Dependencies remain in the raw snapshot for provenance
# and future shader/scene work, but are not bulk-exported here.
ROOT_FILTERS = {
    "roles/v2a2_640123_hd": {"mode": "all"},
    "scenes/v2a2_m_s254_dwehyl": {"mode": "all"},
    "singlebg/headicon_monster": {"mode": "names", "names": {"640123"}},
    "singlebg/dungeon_basics": {"mode": "names", "names": {"pic_108"}},
    "singlebg/dungeon": {"mode": "names", "names": {"pic_108_lock"}},
}


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: pathlib.Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def save_json(path: pathlib.Path, value) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(
        json.dumps(value, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )


def safe_filename(name: str) -> str:
    name = re.sub(r'[<>:"/\\|?*\x00-\x1f]', "_", name)
    return name.strip(" .") or "unnamed"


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
            counts["faces"]
            and min_index
            and min_index >= 1
            and max_index <= counts["vertices"]
        ),
    }


def unique_path(directory: pathlib.Path, stem: str, suffix: str, used: set) -> pathlib.Path:
    candidate_stem = safe_filename(stem)
    name = candidate_stem + suffix
    index = 2
    while name.lower() in used:
        name = f"{candidate_stem}__{index}{suffix}"
        index += 1
    used.add(name.lower())
    return directory / name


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
            ref["resolved_texture"] = texture_ids[ref["path_id"]]
    return {
        "name": str(getattr(data, "m_Name", "") or ""),
        "path_id": path_id,
        "texture_references": refs,
    }


def extract_bundle(entry, bundle_record, out_root):
    raw = (ROOT / bundle_record["local_path"]).read_bytes()
    offset = raw.find(b"UnityFS\0")
    if offset < 0:
        raise RuntimeError(f"UnityFS header not found: {bundle_record['local_path']}")
    env = Environment()
    env.load_file(io.BytesIO(raw[offset:]))
    ab_name = entry["ab_name"]
    filter_spec = ROOT_FILTERS[ab_name]
    slug = safe_filename(ab_name.replace("/", "__"))
    bundle_dest = out_root / slug
    for sub in ("textures", "meshes", "spine"):
        (bundle_dest / sub).mkdir(parents=True, exist_ok=True)

    type_counts = Counter(obj.type.name for obj in env.objects)
    objects = []
    textures = []
    meshes = []
    spine_assets = []
    materials = []
    sprites = []
    texture_ids = {}
    mesh_path_ids = {}
    used_texture_names = set()
    used_mesh_names = set()
    used_spine_names = set()

    # Read object metadata first so sprite -> texture and material references resolve.
    for obj in env.objects:
        type_name = obj.type.name
        path_id = getattr(obj, "path_id", None)
        item = {"path_id": path_id, "type": type_name}
        try:
            data = obj.read()
        except Exception as exc:
            item["error"] = repr(exc)
            objects.append(item)
            continue
        name = str(getattr(data, "m_Name", None) or getattr(data, "name", None) or "")
        item["name"] = name
        if type_name == "Texture2D":
            item["width"] = int(getattr(data, "m_Width", 0) or 0)
            item["height"] = int(getattr(data, "m_Height", 0) or 0)
            texture_ids[path_id] = name
        elif type_name == "Mesh":
            mesh_path_ids[path_id] = name
            item["vertices"] = int(
                getattr(getattr(data, "m_VertexData", None), "m_VertexCount", 0) or 0
            )
        elif type_name == "Sprite":
            rect = getattr(data, "m_Rect", None)
            item["rect"] = (
                [int(getattr(rect, k, 0)) for k in ("x", "y", "width", "height")]
                if rect is not None
                else None
            )
        objects.append(item)

    for obj in env.objects:
        type_name = obj.type.name
        path_id = getattr(obj, "path_id", None)
        try:
            data = obj.read()
        except Exception:
            continue
        name = str(getattr(data, "m_Name", None) or getattr(data, "name", None) or "")
        selected = (
            filter_spec["mode"] == "all"
            or (filter_spec["mode"] == "names" and name in filter_spec["names"])
        )

        if type_name == "Texture2D" and selected:
            img = data.image
            out = unique_path(
                bundle_dest / "textures", name, ".png", used_texture_names
            )
            img.save(out)
            fmt = int(getattr(data, "m_TextureFormat", 0))
            rec = {
                "name": name,
                "path_id": path_id,
                "width": int(data.m_Width),
                "height": int(data.m_Height),
                "format": (
                    TextureFormat(fmt).name
                    if fmt in TextureFormat._value2member_map_
                    else str(fmt)
                ),
                "mip_count": int(getattr(data, "m_MipCount", 0) or 0),
                "file": str(out.relative_to(ROOT)).replace("\\", "/"),
                "png_size": out.stat().st_size,
                "png_sha256": sha256_file(out),
                "pillow_mode": img.mode,
                "pillow_size": list(img.size),
            }
            textures.append(rec)

        elif type_name == "Sprite" and selected:
            rect = getattr(data, "m_Rect", None)
            tex_ref = getattr(data, "m_RD", None)
            tex_ref = getattr(tex_ref, "texture", None) if tex_ref is not None else None
            sprites.append(
                {
                    "name": name,
                    "path_id": path_id,
                    "rect": (
                        [int(getattr(rect, k, 0)) for k in ("x", "y", "width", "height")]
                        if rect is not None
                        else None
                    ),
                    "texture_path_id": int(getattr(tex_ref, "m_PathID", 0) or 0),
                }
            )

        elif type_name == "Mesh" and selected:
            obj_text = MeshExporter.export_mesh(data, "obj")
            out = unique_path(bundle_dest / "meshes", name, ".obj", used_mesh_names)
            out.write_text(obj_text, encoding="utf-8")
            rec = {
                "name": name,
                "path_id": path_id,
                "file": str(out.relative_to(ROOT)).replace("\\", "/"),
                "obj_size": out.stat().st_size,
                "obj_sha256": sha256_file(out),
                "scene_mesh_notes": "Unity Mesh export; material/shader/animation not baked",
                **obj_stats(obj_text),
            }
            meshes.append(rec)

        elif type_name == "TextAsset" and selected:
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
            stem = (
                name[:-5]
                if lower.endswith(".skel") or lower.endswith(".atlas")
                else name
            )
            out = unique_path(bundle_dest / "spine", stem, suffix, used_spine_names)
            out.write_bytes(raw_bytes)
            rec = {
                "name": name,
                "path_id": path_id,
                "kind": kind,
                "bytes": len(raw_bytes),
                "sha256": sha256_bytes(raw_bytes),
                "file": str(out.relative_to(ROOT)).replace("\\", "/"),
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
                    rec["spine_json"] = {
                        "version": skeleton.get("spine"),
                        "bones": len(payload.get("bones", [])),
                        "slots": len(payload.get("slots", [])),
                        "animations": list(payload.get("animations", {}).keys()),
                    }
                except Exception as exc:
                    rec["json_error"] = repr(exc)
            spine_assets.append(rec)

        elif type_name == "Material":
            materials.append(material_record(data, path_id, texture_ids))

    inventory = {
        "ab_name": ab_name,
        "physical_file": entry["physical_file"],
        "local_bundle": bundle_record["local_path"],
        "bundle_md5": bundle_record["actual_md5"],
        "bundle_sha256": bundle_record["actual_sha256"],
        "bundle_size": bundle_record["actual_size"],
        "metadata_source": bundle_record.get("metadata_source"),
        "magic_offset": offset,
        "object_counts": dict(type_counts),
        "textures": textures,
        "sprites": sprites,
        "meshes": meshes,
        "spine_text_assets": spine_assets,
        "materials": materials,
        "gameobject_names": [
            item["name"] for item in objects if item.get("type") == "GameObject"
        ],
        "objects": objects,
    }
    inventory_path = ART_OUT / "inventory" / (slug + ".json")
    save_json(inventory_path, inventory)
    return {
        "ab_name": ab_name,
        "slug": slug,
        "inventory": str(inventory_path.relative_to(ROOT)).replace("\\", "/"),
        "textures": textures,
        "meshes": meshes,
        "spine_text_assets": spine_assets,
        "sprites": sprites,
        "materials": materials,
        "gameobject_count": len(inventory["gameobject_names"]),
    }


def build_contact_sheet(records, output_path):
    items = []
    for record in records:
        if record["ab_name"] == "roles/v2a2_640123_hd":
            for t in record["textures"]:
                items.append(("enemy " + t["name"], t["file"]))
        elif record["ab_name"] == "scenes/v2a2_m_s254_dwehyl":
            for t in record["textures"]:
                items.append(("scene " + t["name"], t["file"]))
        elif record["ab_name"] == "singlebg/headicon_monster":
            for t in record["textures"]:
                items.append(("icon " + t["name"], t["file"]))
        elif record["ab_name"] in ("singlebg/dungeon_basics", "singlebg/dungeon"):
            for t in record["textures"]:
                items.append(("chapter " + t["name"], t["file"]))
    if not items:
        return None
    cell_w, cell_h = 320, 300
    cols = 4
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
        draw.text((x + 10, y + 8), label[:42], fill=(240, 240, 240))
        draw.rectangle([x, y, x + cell_w - 1, y + cell_h - 1], outline=(70, 76, 88))
    output_path.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(output_path)
    return output_path


def main():
    plan = json.loads(PLAN.read_text(encoding="utf-8"))
    pulled = json.loads(PULLED.read_text(encoding="utf-8"))
    by_name = {item["ab_name"]: item for item in pulled}
    records = []
    for ab_name in ROOT_FILTERS:
        if ab_name not in by_name:
            raise RuntimeError(f"Missing pulled root bundle: {ab_name}")
        entry = by_name[ab_name]
        if entry.get("status") != "pulled":
            raise RuntimeError(f"Root bundle not pulled: {ab_name}")
        record = extract_bundle(entry, entry, EXTRACTED)
        records.append(record)
        print(
            f"Extracted {ab_name}: textures={len(record['textures'])} "
            f"meshes={len(record['meshes'])} spine={len(record['spine_text_assets'])}",
            flush=True,
        )

    preview = build_contact_sheet(records, ART_OUT / "preview-contact-sheet.png")
    files = []
    for path in sorted(EXTRACTED.rglob("*")):
        if path.is_file():
            files.append(
                {
                    "path": path.relative_to(ROOT).as_posix(),
                    "size": path.stat().st_size,
                    "sha256": sha256_file(path),
                }
            )
    save_json(ART_OUT / "extracted-manifest.json", files)

    problems = []
    texture_count = 0
    for record in records:
        for texture in record["textures"]:
            texture_count += 1
            path = ROOT / texture["file"]
            with Image.open(path) as img:
                img.load()
                if list(img.size) != [texture["width"], texture["height"]]:
                    problems.append(f"texture size mismatch: {texture['file']}")
            if sha256_file(path) != texture["png_sha256"]:
                problems.append(f"texture hash mismatch: {texture['file']}")
        for mesh in record["meshes"]:
            if not mesh["indices_valid"] or mesh["vertices"] <= 0 or mesh["faces"] <= 0:
                problems.append(f"invalid mesh export: {mesh['file']}")
        for asset in record["spine_text_assets"]:
            if not asset.get("raw_bytes_verified_in_unity_object"):
                problems.append(f"unverified TextAsset bytes: {asset['file']}")
            if asset["kind"] == "spine_skeleton_binary" and not asset.get("version"):
                problems.append(f"missing Spine version: {asset['file']}")

    summary = {
        "stage": "extract",
        "source_snapshot": plan["snapshot"],
        "source_version": plan["version"],
        "root_bundle_count": len(records),
        "texture_count": texture_count,
        "mesh_count": sum(len(record["meshes"]) for record in records),
        "spine_text_asset_count": sum(
            len(record["spine_text_assets"]) for record in records
        ),
        "material_count": sum(len(record["materials"]) for record in records),
        "extracted_file_count": len(files),
        "preview_contact_sheet": str(preview.relative_to(ROOT)).replace("\\", "/")
        if preview
        else None,
        "bundles": [
            {
                "ab_name": r["ab_name"],
                "slug": r["slug"],
                "inventory": r["inventory"],
                "texture_files": r["textures"],
                "mesh_count": len(r["meshes"]),
                "spine_assets": r["spine_text_assets"],
                "material_count": len(r["materials"]),
            }
            for r in records
        ],
        "problems": problems,
        "ok": not problems,
    }
    save_json(ART_OUT / "extraction-summary.json", summary)
    save_json(REPORT, summary)
    print(
        json.dumps(
            {key: value for key, value in summary.items() if key != "bundles"},
            ensure_ascii=False,
            indent=2,
        )
    )
    if problems:
        sys.exit(1)


if __name__ == "__main__":
    main()
