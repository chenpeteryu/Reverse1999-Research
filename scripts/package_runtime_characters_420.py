"""Assemble per-character/skin runtime manifests, images and interface fragments.

Uses the runtime role packages (Spine + metadata) and extracted icon sprites.
- Every character/skin manifest points to one or more runtime role packages and
  lists avatar / roster portrait / formation illustration images.
- Default skins of all 145 playable characters get a self-contained
  interface-art fragment for re1999-character v0.1 (Spine + portrait + formation).
- Pilots for character 37 and character 3003 are materialized under runtime/pilots/.
"""
from __future__ import annotations

import json
import pathlib
import shutil
import sys
from collections import Counter, defaultdict

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import art_assets_420_common as C

ART_OUT = ROOT / "outputs" / "art-assets" / "4.2.0-190"
RUNTIME = ART_OUT / "runtime"
ROLES = RUNTIME / "roles"
IMAGES = RUNTIME / "images"
CHARS = RUNTIME / "characters"
PILOTS = RUNTIME / "pilots"
ICON_EXTRACTED = ROOT / "extracted" / "art-assets" / "4.2.0-190" / "icons"

AVATAR_PREFIXES = [
    "singlebg/headicon_small",
    "singlebg/headicon_monster",
    "singlebg/headicon_room",
    "singlebg/headskinicon_small",
    "singlebg/handbookheroicon",
    "singlebg/headicon_middle",
]
PORTRAIT_PREFIXES = [
    "singlebg/headicon_middle",
    "singlebg/headicon_large",
    "singlebg/headskinicon_middle",
    "singlebg/headskinicon_small",
    "singlebg/handbookheroicon",
    "singlebg/headicon_img",
]
FORMATION_PREFIXES = [
    "singlebg/headicon_img",
    "singlebg/headicon_large",
    "singlebg/headicon_middle",
    "singlebg/characterdestiny",
    "singlebg/data_pic",
    "singlebg/headskinicon_small",
]


def find_icon_file(icon_id, icon_assets, prefixes):
    hits = icon_assets.get(str(icon_id), [])
    ordered = []
    for prefix in prefixes:
        for hit in hits:
            if hit["bundle"].startswith(prefix):
                ordered.append(hit)
    for hit in hits:
        if hit not in ordered:
            ordered.append(hit)
    for hit in ordered:
        bundle = hit["bundle"]
        slug = bundle.replace("/", "__")
        stem = hit["asset"].rsplit("/", 1)[-1].rsplit(".", 1)[0]
        for sub in ("sprites", "textures"):
            path = ICON_EXTRACTED / slug / sub / (stem + ".png")
            if path.exists():
                with Image.open(path) as im:
                    return {
                        "iconId": str(icon_id),
                        "bundle": bundle,
                        "asset": hit["asset"],
                        "sourcePath": path.relative_to(ROOT).as_posix(),
                        "width": im.size[0],
                        "height": im.size[1],
                        "sha256": C.sha256_file(path),
                        "bytes": path.stat().st_size,
                    }
    return None


def copy_image(record, dest, runtime_relative):
    if record is None:
        return None
    return record


def main():
    chars_doc = C.load_json(ART_OUT / "characters.json")
    skins_doc = C.load_json(ART_OUT / "skins.json")
    icons_doc = C.load_json(ART_OUT / "icons.json")
    icon_assets = icons_doc["iconAssets"]
    chars_by_id = {c["numericId"]: c for c in chars_doc["characters"]}
    default_skins = {c["defaultSkinId"]: c for c in chars_doc["characters"]}

    role_manifests = {}
    if ROLES.exists():
        for role_dir in sorted(ROLES.iterdir()):
            if role_dir.is_dir() and (role_dir / "manifest.json").exists():
                role_manifests[role_dir.name] = C.load_json(role_dir / "manifest.json")

    def role_summary(bundle):
        slug = bundle.replace("/", "__")
        m = role_manifests.get(slug)
        if not m:
            return {"abName": bundle, "slug": slug, "path": "roles/" + slug, "missing": True}
        return {
            "abName": bundle,
            "slug": slug,
            "path": "roles/" + slug,
            "manifest": "roles/" + slug + "/manifest.json",
            "skeletons": len(m.get("skeletons", [])),
            "atlases": len(m.get("atlases", [])),
            "textures": len(m.get("files", {}).get("textures", [])),
        }

    def primary_bundle(skin):
        folder = skin.get("folderName") or ""
        spine = skin.get("spine") or ""
        primary_root = "roles/" + (folder or spine.split("/", 1)[0])
        if primary_root in skin.get("roleBundles", []):
            return primary_root
        return skin["roleBundles"][0] if skin.get("roleBundles") else None

    def collect_animations(bundle):
        slug = bundle.replace("/", "__")
        m = role_manifests.get(slug)
        if not m:
            return [], None, []
        fight = [sk for sk in m.get("skeletons", []) if sk.get("usage") == "fight"]
        target = fight[0] if fight else (m.get("skeletons") or [None])[0]
        if not target:
            return [], None, m
        names = [a["name"] for a in target.get("animations", [])]
        return names, target, m

    def interface_identity(character):
        # The pre-existing 37 interface deliberately uses the short display ID.
        if int(character["numericId"]) == 3066:
            return "character.37"
        return str(character.get("id") or f"character.{character['numericId']}")

    def make_art_fragment(character, skin, runtime_slug, avatar, portrait, formation, animations):
        cid = character["numericId"]
        identity = interface_identity(character)
        interface_name = identity.replace(".", "_")
        sid = skin["skinId"]
        slug = runtime_slug
        role_dir = ROLES / slug
        manifest = role_manifests.get(slug, {})
        fight = next((sk for sk in manifest.get("skeletons", []) if sk.get("usage") == "fight"), None)
        if not fight and manifest.get("skeletons"):
            fight = manifest["skeletons"][0]
        if not fight:
            return None
        atlas = fight.get("atlas") or (manifest.get("atlases") or [{}])[0].get("file")
        pages = fight.get("pages", {})
        if not atlas:
            return None
        interface_root = f"interfaces/characters/{interface_name}"
        files = []
        assets = []
        # Spine files actually referenced by this skin's primary fight asset.
        referenced = [
            ("files/spine/" + pathlib.PurePosixPath(fight["file"]).name, slug, fight["file"]),
            ("files/spine/" + pathlib.PurePosixPath(atlas).name, slug, atlas),
        ]
        for dest_rel, pkg_slug, pkg_rel in referenced:
            p = ROLES / pkg_slug / pkg_rel
            files.append(
                {
                    "path": dest_rel,
                    "bytes": p.stat().st_size,
                    "sha256": C.sha256_file(p),
                }
            )
        page_map = {}
        for page_name, page_rel in pages.items():
            if not page_rel:
                continue
            p = ROLES / slug / page_rel
            if not p.exists():
                continue
            dest_rel = "files/textures/" + page_name
            page_map[page_name] = dest_rel
            files.append(
                {
                    "path": dest_rel,
                    "bytes": p.stat().st_size,
                    "sha256": C.sha256_file(p),
                    "mediaType": "image/png",
                }
            )
        if avatar:
            files.append(
                {
                    "path": "files/images/avatar.png",
                    "bytes": avatar["bytes"],
                    "sha256": avatar["sha256"],
                    "mediaType": "image/png",
                }
            )
            assets.append(
                {"id": f"{identity}.portrait", "type": "image", "usage": "portrait", "path": "files/images/avatar.png"}
            )
        if formation:
            files.append(
                {
                    "path": "files/images/formation.png",
                    "bytes": formation["bytes"],
                    "sha256": formation["sha256"],
                    "mediaType": "image/png",
                }
            )
            assets.append(
                {"id": f"{identity}.formation", "type": "image", "usage": "formation", "path": "files/images/formation.png"}
            )
        if portrait:
            files.append(
                {
                    "path": "files/images/portrait.png",
                    "bytes": portrait["bytes"],
                    "sha256": portrait["sha256"],
                    "mediaType": "image/png",
                }
            )
            assets.insert(
                1,
                {"id": f"{identity}.roster", "type": "image", "usage": "roster", "path": "files/images/portrait.png"},
            )
        assets.insert(
            0,
            {
                "id": f"{identity}.skin.{sid}.fight",
                "type": "spine",
                "usage": "fight",
                "skeleton": "files/spine/" + pathlib.PurePosixPath(fight["file"]).name,
                "skeletonFormat": fight.get("format", "binary"),
                "spineVersion": fight.get("version") or "4.2.36",
                "atlas": "files/spine/" + pathlib.PurePosixPath(atlas).name,
                "pages": page_map,
                "tags": ["character", str(cid), f"skin:{sid}"],
            },
        )
        hints = {}
        for key, name in [
            ("idle", "idle"),
            ("hit", "hit"),
            ("die", "die"),
            ("skill1", "skill1"),
            ("skill1_1", "skill1_1"),
            ("skill2", "skill2"),
            ("unique", "unique"),
            ("unique_1", "unique_1"),
        ]:
            if name in animations:
                hints[key] = name
        if hints:
            hints["mappingStatus"] = "presentation-hint-unverified"
        return {
            "root": interface_root,
            "note": "Merge this art block into the character interface and copy files/ under app/resources/interfaces/characters/character_<id>/.",
            "art": {
                "battleAssetId": f"{identity}.skin.{sid}.fight",
                "portraitAssetId": f"{identity}.portrait" if avatar else None,
                "formationAssetId": f"{identity}.formation" if formation else None,
                "animations": hints,
                "availableSourceAnimations": animations,
                "resources": {"root": interface_root, "files": files, "assets": assets},
            },
        }

    def write_pilot(cid):
        c = chars_by_id[cid]
        skin_id = c["defaultSkinId"]
        skin = next(s for s in skins_doc["skins"] if s["skinId"] == skin_id)
        bundle = primary_bundle(skin)
        if not bundle:
            return None
        slug = bundle.replace("/", "__")
        pkg = role_manifests.get(slug)
        if not pkg:
            return None
        fight = next((sk for sk in pkg["skeletons"] if sk.get("usage") == "fight"), None)
        if not fight:
            return None
        atlas = fight.get("atlas") or pkg["atlases"][0]["file"]
        interface_name = interface_identity(c).replace(".", "_")
        pilot_dir = PILOTS / interface_name
        (pilot_dir / "files" / "spine").mkdir(parents=True, exist_ok=True)
        (pilot_dir / "files" / "textures").mkdir(parents=True, exist_ok=True)
        (pilot_dir / "files" / "images").mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROLES / slug / fight["file"], pilot_dir / "files" / "spine" / pathlib.PurePosixPath(fight["file"]).name)
        shutil.copy2(ROLES / slug / atlas, pilot_dir / "files" / "spine" / pathlib.PurePosixPath(atlas).name)
        for page_name, page_rel in fight.get("pages", {}).items():
            if page_rel and (ROLES / slug / page_rel).exists():
                shutil.copy2(ROLES / slug / page_rel, pilot_dir / "files" / "textures" / page_name)
        # Images are already materialized under runtime/images/<cid>/<skin>/.
        for name in ("avatar.png", "portrait.png", "formation.png"):
            src = IMAGES / str(cid) / str(skin_id) / name
            if src.exists():
                shutil.copy2(src, pilot_dir / "files" / "images" / name)
        manifest = C.load_json(CHARS / str(cid) / str(skin_id) / "manifest.json")
        fragment = build_fragment_for_skin(c, skin, bundle, images_for_skin(cid, skin_id))
        C.save_json(pilot_dir / f"{interface_name}.art.json", fragment)
        C.save_json(pilot_dir / "manifest.json", manifest)
        return {
            "characterId": cid,
            "skinId": skin_id,
            "path": str(pilot_dir.relative_to(ROOT)).replace("\\", "/"),
            "files": sorted(p.relative_to(pilot_dir).as_posix() for p in pilot_dir.rglob("*") if p.is_file()),
        }

    # Cache for images and fragments to keep the main loop deterministic.
    image_records = {}
    fragments = {}

    def images_for_skin(cid, skin_id):
        return image_records.get((cid, skin_id), {})

    def build_fragment_for_skin(character, skin, bundle, images):
        slug = bundle.replace("/", "__")
        animations, _target, _manifest = collect_animations(bundle)
        return make_art_fragment(
            character,
            skin,
            slug,
            images.get("avatar"),
            images.get("portrait"),
            images.get("formation"),
            animations,
        )

    def icon_id_for_skin(skin, fields):
        icon_assets_map = skin.get("iconAssets", {})
        for field in fields:
            rec = icon_assets_map.get(field)
            if rec and rec.get("id"):
                return rec["id"]
        return None

    counts = Counter()
    for skin in skins_doc["skins"]:
        cid = skin["characterId"]
        sid = skin["skinId"]
        character = chars_by_id.get(cid)
        bundle = primary_bundle(skin)
        skin_packages = [role_summary(b) for b in skin.get("roleBundles", [])]
        images = {}
        avatar_id = icon_id_for_skin(skin, ["headIcon", "itemIcon", "skinGetIcon", "retangleIcon"])
        formation_id = icon_id_for_skin(skin, ["drawing", "largeIcon", "itemIcon", "headIcon"])
        icon_map = {
            "avatar": find_icon_file(avatar_id, icon_assets, AVATAR_PREFIXES),
            "portrait": find_icon_file(avatar_id, icon_assets, PORTRAIT_PREFIXES),
            "formation": find_icon_file(formation_id, icon_assets, FORMATION_PREFIXES),
        }
        img_dir = IMAGES / str(cid) / str(sid)
        img_dir.mkdir(parents=True, exist_ok=True)
        for kind, rec in icon_map.items():
            if rec is None:
                images[kind] = None
                counts[f"missing_{kind}"] += 1
                continue
            src = ROOT / rec["sourcePath"]
            dst_name = {"avatar": "avatar.png", "portrait": "portrait.png", "formation": "formation.png"}[kind]
            dst = img_dir / dst_name
            if not dst.exists() or C.sha256_file(dst) != rec["sha256"]:
                shutil.copy2(src, dst)
            images[kind] = {
                "path": f"images/{cid}/{sid}/{dst_name}",
                "source": rec["sourcePath"],
                "width": rec["width"],
                "height": rec["height"],
                "bytes": rec["bytes"],
                "sha256": rec["sha256"],
            }
            counts[f"images_{kind}"] += 1
        image_records[(cid, sid)] = images

        animations = []
        primary_fight = None
        if bundle:
            animations, primary_fight, primary_manifest = collect_animations(bundle)
        hints = {}
        for key, name in [
            ("idle", "idle"),
            ("hit", "hit"),
            ("die", "die"),
            ("skill1", "skill1"),
            ("skill1_1", "skill1_1"),
            ("skill2", "skill2"),
            ("unique", "unique"),
            ("unique_1", "unique_1"),
        ]:
            if name in animations:
                hints[key] = name
        if hints:
            hints["mappingStatus"] = "presentation-hint-unverified"
        manifest = {
            "format": "re1999-character-runtime-package",
            "schemaVersion": "0.1",
            "characterId": cid,
            "name": character.get("name") if character else skin.get("characterName"),
            "nameEn": character.get("nameEn") if character else skin.get("characterNameEng"),
            "team": character.get("team", "ally") if character else None,
            "skinId": sid,
            "skinName": skin.get("name"),
            "skinNameEng": skin.get("nameEng"),
            "isDefaultSkin": default_skins.get(sid) is not None,
            "primaryBundle": bundle,
            "rolePackages": skin_packages,
            "missingRoleBundles": skin.get("missingRoleBundles", []),
            "images": images,
            "animations": {
                "mappingStatus": "presentation-hint-unverified",
                "source": "primary fight skeleton loaded with official spine-webgl 4.2.36 runtime",
                "availableSourceAnimations": animations,
                "hints": hints,
            },
            "source": {
                "version": {"version_name": "4.2.0", "version_code": 190},
                "spineMetadata": "runtime/spine-metadata.json",
            },
        }
        if bundle and sid in default_skins:
            frag = build_fragment_for_skin(character, skin, bundle, images)
            fragments[cid] = frag
            manifest["interfaceArtFragment"] = frag
        if not bundle:
            manifest["status"] = "missing-role-bundle"
            counts["skins_missing_role_bundle"] += 1
        C.save_json(CHARS / str(cid) / str(sid) / "manifest.json", manifest)
        counts["skin_manifests"] += 1
        if sid in default_skins:
            counts["default_skin_manifests"] += 1

    # Materialize two pilots: existing 37 default and an addon example (3003 default).
    pilots = [p for p in (write_pilot(3066), write_pilot(3003)) if p]
    C.save_json(RUNTIME / "index.json", {
        "version": {"version_name": "4.2.0", "version_code": 190},
        "description": "Runtime-ready Spine/portrait/formation packages for 4.2.0 characters.",
        "layout": {
            "roles": "runtime/roles/<role-bundle-slug>/ (spine + textures + manifest with Spine metadata)",
            "characters": "runtime/characters/<characterId>/<skinId>/manifest.json",
            "images": "runtime/images/<characterId>/<skinId>/{avatar,portrait,formation}.png",
            "pilots": "runtime/pilots/character_<id>/ (materialized interface example)",
        },
        "counts": dict(counts),
        "characters": len(chars_by_id),
        "skins": len(skins_doc["skins"]),
        "defaultInterfaceFragments": len(fragments),
        "pilots": pilots,
        "spineMetadataSummary": "runtime/spine-metadata-summary.json",
        "note": "spine room/ui skeletons are included in role packages; interface fragments use the fight skeleton plus square avatar, roster portrait (headicon_middle) and formation illustration (headicon_img). Animation names are runtime-read; skill-to-animation hints remain unverified.",
    })
    print(json.dumps({"counts": dict(counts), "pilots": pilots}, ensure_ascii=False, indent=2), flush=True)


if __name__ == "__main__":
    main()
