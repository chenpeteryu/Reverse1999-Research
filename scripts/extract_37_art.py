"""Extract character 37 Spine models, Unity meshes and textures from pulled bundles.

This stage is intentionally offline: it reads only the research snapshot under
original and writes derived files under extracted/37/art.
"""
import hashlib
import io
import json
import pathlib
import re
import sys
from collections import Counter

from PIL import Image
from UnityPy import Environment
from UnityPy.enums import TextureFormat
from UnityPy.export import MeshExporter

from research import ROOT, save

ART_REPORT_DIR = ROOT / "outputs" / "37" / "art"
ART_REPORT = ROOT / "reports" / "latest-37-art.json"
DEST = ROOT / "extracted" / "37" / "art"
PLAN_PATH = ART_REPORT_DIR / "bundle-plan.json"
PULLED_PATH = ART_REPORT_DIR / "pulled-bundles.json"


def sha256_bytes(data):
    return hashlib.sha256(data).hexdigest()


def sha256_file(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def get_key(name):
    key = sum(ord(ch) for ch in name)
    key += 4 if key & 1 else 2
    return key % 256


def safe_filename(name):
    name = re.sub(r'[<>:"/\\|?*\x00-\x1f]', "_", name)
    return name.strip(" .") or "unnamed"


def text_asset_bytes(asset):
    value = asset.m_Script
    if isinstance(value, bytes):
        return value
    # UnityPy decodes binary TextAssets with surrogate escapes for invalid
    # UTF-8 bytes. surrogateescape is the lossless inverse; surrogatepass
    # would expand each undecodable byte into a 3-byte UTF-8 encoding.
    for errors in ("surrogateescape", "surrogatepass"):
        try:
            return value.encode("utf-8", errors)
        except UnicodeEncodeError:
            continue
    return value.encode("latin-1", "replace")


def parse_atlas(raw):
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


def parse_skel(raw):
    match = re.search(rb"(?<![0-9])([0-9]+\.[0-9]+\.[0-9]+)(?![0-9])", raw)
    return {"version": match.group(1).decode("ascii") if match else None}


def obj_stats(text):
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
        "indices_valid": bool(counts["faces"] and min_index and min_index >= 1 and max_index <= counts["vertices"]),
    }


def aabb_record(aabb):
    center = getattr(aabb, "m_Center", None)
    extent = getattr(aabb, "m_Extent", None)
    if center is None or extent is None:
        return None
    return {
        "center": [float(center.x), float(center.y), float(center.z)],
        "extent": [float(extent.x), float(extent.y), float(extent.z)],
    }


def extract_bundle(entry):
    source_path = ROOT / entry["local_path"]
    raw_bundle = source_path.read_bytes()
    magic_offset = raw_bundle.find(b"UnityFS\0")
    derived_skip = get_key(source_path.stem) % 8 + 1
    if magic_offset < 0:
        raise RuntimeError(f"UnityFS header missing in {source_path}")
    if magic_offset != derived_skip:
        # The header offset is authoritative, but record any mismatch.
        pass
    env = Environment()
    env.load_file(io.BytesIO(raw_bundle[magic_offset:]))
    ab_name = entry["ab_name"]
    slug = safe_filename(ab_name.replace("/", "__"))
    bundle_dest = DEST / slug
    (bundle_dest / "spine").mkdir(parents=True, exist_ok=True)
    (bundle_dest / "textures").mkdir(parents=True, exist_ok=True)
    (bundle_dest / "meshes").mkdir(parents=True, exist_ok=True)

    objects = []
    texture_ids = {}
    textures = []
    meshes = []
    spines = []
    materials = []
    text_bytes = []
    type_counts = Counter(obj.type.name for obj in env.objects)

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
        objects.append(item)
        if type_name == "Texture2D":
            img = data.image
            out = bundle_dest / "textures" / (safe_filename(name) + ".png")
            img.save(out)
            fmt = int(getattr(data, "m_TextureFormat", 0))
            rec = {
                "name": name,
                "path_id": path_id,
                "width": int(data.m_Width),
                "height": int(data.m_Height),
                "format": TextureFormat(fmt).name if fmt in TextureFormat._value2member_map_ else str(fmt),
                "mip_count": int(getattr(data, "m_MipCount", 0) or 0),
                "file": str(out.relative_to(ROOT)),
                "png_size": out.stat().st_size,
                "png_sha256": sha256_file(out),
                "pillow_mode": img.mode,
                "pillow_size": list(img.size),
            }
            textures.append(rec)
            if path_id is not None:
                texture_ids[path_id] = name
        elif type_name == "Mesh":
            obj_text = MeshExporter.export_mesh(data, "obj")
            out = bundle_dest / "meshes" / (safe_filename(name) + ".obj")
            out.write_text(obj_text, encoding="utf-8")
            submeshes = getattr(data, "m_SubMeshes", []) or []
            vertex_data = getattr(data, "m_VertexData", None)
            vertex_count = getattr(vertex_data, "m_VertexCount", None) if vertex_data else None
            rec = {
                "name": name,
                "path_id": path_id,
                "file": str(out.relative_to(ROOT)),
                "obj_size": out.stat().st_size,
                "obj_sha256": sha256_file(out),
                "vertex_count_field": vertex_count,
                "submesh_count": len(submeshes),
                "submesh_vertex_counts": [getattr(s, "vertexCount", None) for s in submeshes],
                "index_format": int(getattr(data, "m_IndexFormat", 0) or 0),
                "local_aabb": aabb_record(getattr(data, "m_LocalAABB", None)),
                **obj_stats(obj_text),
            }
            meshes.append(rec)
        elif type_name == "TextAsset":
            raw = text_asset_bytes(data)
            raw_object = obj.get_raw_data() if hasattr(obj, "get_raw_data") else b""
            raw_verified = bool(raw) and raw in raw_object
            lower = name.lower()
            if lower.endswith(".skel"):
                suffix, kind = ".skel", "spine_skeleton_binary"
            elif lower.endswith(".atlas"):
                suffix, kind = ".atlas", "spine_atlas_text"
            elif raw.lstrip().startswith(b"{"):
                suffix, kind = ".json", "json_text_asset"
            else:
                suffix, kind = ".bin", "binary_text_asset"
            stem = safe_filename(name[:-5] if lower.endswith(".skel") or lower.endswith(".atlas") else name)
            out = bundle_dest / "spine" / (stem + suffix)
            out.write_bytes(raw)
            rec = {
                "name": name,
                "path_id": path_id,
                "kind": kind,
                "bytes": len(raw),
                "sha256": sha256_bytes(raw),
                "file": str(out.relative_to(ROOT)),
                "raw_bytes_verified_in_unity_object": raw_verified,
            }
            if suffix == ".skel":
                rec.update(parse_skel(raw))
            elif suffix == ".atlas":
                rec["atlas"] = parse_atlas(raw)
            elif kind == "json_text_asset":
                try:
                    payload = json.loads(raw.decode("utf-8"))
                    skeleton = payload.get("skeleton", {})
                    animations = payload.get("animations", {})
                    rec["spine_json"] = {
                        "version": skeleton.get("spine"),
                        "bones": len(payload.get("bones", [])),
                        "slots": len(payload.get("slots", [])),
                        "animations": list(animations.keys()) if isinstance(animations, dict) else [],
                    }
                    if skeleton.get("spine"):
                        rec["version"] = skeleton["spine"]
                except Exception as exc:
                    rec["json_error"] = repr(exc)
            else:
                rec["head_hex"] = raw[:16].hex()
            spines.append(rec)
            text_bytes.append((name, raw))
        elif type_name == "Material":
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
            materials.append({"name": name, "path_id": path_id, "texture_references": refs})

    inventory = {
        "ab_name": ab_name,
        "physical_file": entry["physical_file"],
        "local_bundle": entry["local_path"],
        "bundle_md5": entry["actual_md5"],
        "bundle_sha256": entry["actual_sha256"],
        "magic_offset": magic_offset,
        "derived_skip": derived_skip,
        "object_counts": dict(type_counts),
        "textures": textures,
        "meshes": meshes,
        "spine_text_assets": spines,
        "materials": materials,
        "gameobject_names": [x["name"] for x in objects if x.get("type") == "GameObject"],
        "objects": objects,
    }
    inventory_path = ART_REPORT_DIR / "inventory" / (slug + ".json")
    inventory_path.parent.mkdir(parents=True, exist_ok=True)
    save(inventory_path, inventory)
    extracted_files = []
    for folder in ("spine", "textures", "meshes"):
        for path in sorted((bundle_dest / folder).glob("*")):
            if path.is_file():
                extracted_files.append(
                    {
                        "path": str(path.relative_to(ROOT)),
                        "bytes": path.stat().st_size,
                        "sha256": sha256_file(path),
                    }
                )
    return {
        "ab_name": ab_name,
        "slug": slug,
        "inventory": str(inventory_path.relative_to(ROOT)),
        "textures": len(textures),
        "meshes": len(meshes),
        "spine_text_assets": len(spines),
        "materials": len(materials),
        "files": extracted_files,
        "texture_dimensions": [[t["name"], t["width"], t["height"]] for t in textures],
        "mesh_vertices": [m["vertices"] for m in meshes],
        "skel_versions": [s.get("version") for s in spines if s["kind"] == "spine_skeleton_binary"],
    }


def write_effect_records(plan):
    effect_bundles = []
    for name in plan.get("effect_bundle_names", []):
        info = plan["bundles"][name]
        effect_bundles.append(
            {
                "ab_name": name,
                "physical_file": info.get("physical_file"),
                "resinfo_size": info.get("resinfo_size"),
                "remote_present": info.get("remote_present"),
                "assets": info.get("assets", []),
                "direct_dependencies": info.get("direct_dependencies", []),
                "scope": "manifest record only; effect bundle not pulled or rendered",
            }
        )
    payload = {
        "character_id": 3066,
        "version": {"version_name": plan.get("version_name"), "version_code": plan.get("version_code")},
        "source_plan": str(PLAN_PATH.relative_to(ROOT)),
        "configured_effect_records": plan.get("effect_config_records", {}),
        "effect_bundles": effect_bundles,
        "shared_effect_records": plan.get("shared_effect_records", {}),
        "timeline_assets": plan.get("shared_effect_records", {}).get("rolestimeline", {}).get("matching_assets", []),
        "note": "These are configuration and manifest records, not decoded effect prefabs or runtime verification.",
    }
    save(ART_REPORT_DIR / "effects-records.json", payload)
    return payload


def verify(manifest, inventories):
    problems = []
    for item in manifest:
        path = ROOT / item["path"]
        if not path.exists():
            problems.append(f"missing: {item['path']}")
        elif sha256_file(path) != item["sha256"]:
            problems.append(f"hash mismatch: {item['path']}")
    texture_count = mesh_count = skel_count = 0
    for record in inventories:
        inv_path = ROOT / record["inventory"]
        inv = json.loads(inv_path.read_text(encoding="utf-8"))
        for texture in inv["textures"]:
            texture_count += 1
            path = ROOT / texture["file"]
            with Image.open(path) as img:
                img.load()
                if list(img.size) != [texture["width"], texture["height"]]:
                    problems.append(f"texture size mismatch: {texture['file']}")
        for mesh in inv["meshes"]:
            mesh_count += 1
            if not mesh["indices_valid"]:
                problems.append(f"invalid OBJ indices: {mesh['file']}")
            if mesh["faces"] <= 0 or mesh["vertices"] <= 0:
                problems.append(f"empty mesh: {mesh['file']}")
        for spine in inv["spine_text_assets"]:
            if not spine.get("raw_bytes_verified_in_unity_object"):
                problems.append(f"TextAsset raw bytes not verified: {spine['file']}")
            if spine["kind"] == "spine_skeleton_binary":
                skel_count += 1
                if not spine.get("version"):
                    problems.append(f"missing spine version: {spine['file']}")
    return {
        "files_checked": len(manifest),
        "textures_checked": texture_count,
        "meshes_checked": mesh_count,
        "spine_skeletons_checked": skel_count,
        "problems": problems,
        "ok": not problems,
    }


def main():
    plan = json.loads(PLAN_PATH.read_text(encoding="utf-8"))
    pulled = json.loads(PULLED_PATH.read_text(encoding="utf-8"))
    role_bundles = [
        entry
        for entry in pulled
        if entry["status"] == "pulled"
        and entry["ab_name"].startswith(("roles/", "rolesstory/", "roles_special/"))
    ]
    if not role_bundles:
        raise RuntimeError("No pulled character 37 role bundles found")
    manifests = []
    records = []
    for entry in sorted(role_bundles, key=lambda x: x["ab_name"]):
        record = extract_bundle(entry)
        records.append(record)
        manifests.extend(record["files"])
        print(
            f"Extracted {entry['ab_name']}: textures={record['textures']} "
            f"meshes={record['meshes']} spine={record['spine_text_assets']}",
            flush=True,
        )
    save(ART_REPORT_DIR / "extracted-manifest.json", manifests)
    effects = write_effect_records(plan)
    verification = verify(manifests, records)
    summary = {
        "stage": "extract",
        "version": {"version_name": plan.get("version_name"), "version_code": plan.get("version_code")},
        "bundle_count": len(records),
        "texture_count": sum(r["textures"] for r in records),
        "mesh_count": sum(r["meshes"] for r in records),
        "spine_text_asset_count": sum(r["spine_text_assets"] for r in records),
        "extracted_file_count": len(manifests),
        "bundles": records,
        "verification": verification,
        "effect_bundle_records": len(effects["effect_bundles"]),
        "shared_effect_asset_count": sum(
            len(v.get("matching_assets", []))
            for v in plan.get("shared_effect_records", {}).values()
        ),
    }
    save(ART_REPORT_DIR / "extraction-summary.json", summary)
    previous_report = {}
    if ART_REPORT.exists():
        previous_report = json.loads(ART_REPORT.read_text(encoding="utf-8"))
    save(
        ART_REPORT,
        {
            **previous_report,
            "stage": "extract",
            "last_snapshot": plan.get("snapshot"),
            "version_name": plan.get("version_name"),
            "version_code": plan.get("version_code"),
            "bundle_count": summary["bundle_count"],
            "texture_count": summary["texture_count"],
            "mesh_count": summary["mesh_count"],
            "spine_text_asset_count": summary["spine_text_asset_count"],
            "extraction_summary": str((ART_REPORT_DIR / "extraction-summary.json").relative_to(ROOT)),
            "verification": verification,
        },
    )
    print(json.dumps({k: v for k, v in summary.items() if k != "bundles"}, ensure_ascii=False, indent=2))
    if not verification["ok"]:
        sys.exit(1)


if __name__ == "__main__":
    main()
