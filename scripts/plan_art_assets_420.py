"""Build the 4.2.0/190 art asset plan and cross-reference tables.

Outputs are pure planning/inventory artifacts under outputs/art-assets/4.2.0-190/.
No device access and no Lua execution happen here.
"""
from __future__ import annotations

import datetime
import hashlib
import json
import pathlib
import re
import sys
from collections import defaultdict

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import art_assets_420_common as C
from lua_literal import parse_return_table_text

ART_OUT = C.ART_OUT
ART_OUT.mkdir(parents=True, exist_ok=True)

manifest, common, by_name = C.load_manifest()
remote_files = C.load_remote_files()
version = C.parse_version()
skin_rows = C.load_table_rows("skin_config.json")
char_rows = C.load_table_rows("character_config.json")
skill_rows = C.load_table_rows("skill_config_selected.json")
char_by_id = {row["id"]: row for row in char_rows}
skill_by_id = {row["id"]: row for row in skill_rows}

# Load all per-character interface JSONs for skill groups and source skin info.
char_art = {}
for path in sorted(C.CHARACTERS.glob("character_*.json")):
    try:
        doc = C.load_json(path)
    except Exception:
        continue
    if isinstance(doc, dict) and doc.get("numericId") is not None:
        char_art[int(doc["numericId"])] = doc

# --- effect prefab directory list and name-heuristic matching ---
prefab_dirs = sorted(
    {
        entry["abName"].split("/")[2]
        for entry in manifest
        if entry["abName"].startswith("effects/prefabs/") and len(entry["abName"].split("/")) >= 3
    }
)
prefab_dir_to_bundle = {"effects/prefabs/" + d: d for d in prefab_dirs}


def derive_source(skin: dict) -> tuple[str, str, str]:
    folder = str(skin.get("folderName") or "")
    spine = str(skin.get("spine") or "")
    source = folder or spine.split("/", 1)[0]
    parts = source.split("_")
    ver = parts[0] if parts and re.match(r"^v\d+a\d+", parts[0]) else ""
    alias = parts[-1] if parts else ""
    if alias == "p" and len(parts) > 1:
        alias = parts[-2]
    return ver, alias, source


def match_effect_dirs(skin: dict) -> list[str]:
    ver, alias, _ = derive_source(skin)
    alias_l = alias.lower()
    if not alias_l:
        return []
    out = []
    if ver:
        prefix = ver.lower() + "_"
        pat = re.compile(r"(^|_)" + re.escape(alias_l) + r"($|_)")
        out = [d for d in prefab_dirs if d.lower().startswith(prefix) and pat.search(d.lower())]
    else:
        out = [d for d in prefab_dirs if d.lower() == alias_l or d.lower().startswith(alias_l + "_")]
    return sorted(set(out))


# --- icon inventory across all manifest bundles ---
icon_fields = [
    "drawing",
    "largeIcon",
    "itemIcon",
    "headIcon",
    "retangleIcon",
    "skinGetIcon",
    "skinGetBackIcon",
    "skinReplaceIcon",
]
icon_ids = set()
for row in skin_rows:
    for field in icon_fields:
        value = row.get(field)
        if value not in (None, "", 0, "0"):
            icon_ids.add(str(value))

icon_id_to_assets = defaultdict(list)
icon_bundles = set()
for entry in manifest:
    for asset in entry.get("assets", []):
        base = asset.rsplit("/", 1)[-1]
        stem = base.rsplit(".", 1)[0]
        if stem in icon_ids:
            icon_id_to_assets[stem].append({"bundle": entry["abName"], "asset": asset})
            icon_bundles.add(entry["abName"])
icon_bundles = sorted(icon_bundles)

# --- fight / skill icon inventory ---
fight_bundles = sorted(
    entry["abName"] for entry in manifest if entry["abName"].startswith("singlebg/fight")
)
skill_icon_assets = defaultdict(list)
for entry in manifest:
    for asset in entry.get("assets", []):
        m = re.search(r"/fight/skill/([^/]+)\.png$", asset)
        if m:
            skill_icon_assets[m.group(1)].append({"bundle": entry["abName"], "asset": asset})
skill_icon_bundles = sorted(
    {hit["bundle"] for hits in skill_icon_assets.values() for hit in hits}
)

hand_card_atlas_bundles = sorted(name for name in by_name if "skillcard" in name.lower())
supplementary_fight_atlas_bundles = [
    name
    for name in (
        "atlas/sp_fightpassive.spriteatlas",
        "atlas/sp_fight.spriteatlas",
        "atlas/ui_fight.spriteatlas",
    )
    if name in by_name
]
card_atlas_bundles = sorted(set(hand_card_atlas_bundles + supplementary_fight_atlas_bundles))

# --- skin records ---
def icon_assets_for_row(row: dict) -> dict:
    out = {}
    for field in icon_fields:
        value = row.get(field)
        if value in (None, "", 0, "0"):
            continue
        hits = icon_id_to_assets.get(str(value), [])
        out[field] = {"id": str(value), "assets": hits}
    return out


skins = []
for row_index, row in enumerate(skin_rows, start=1):
    roots = []
    if row.get("folderName"):
        roots.append("roles/" + str(row["folderName"]).split("/", 1)[0])
    if row.get("spine"):
        roots.append("roles/" + str(row["spine"]).split("/", 1)[0])
    if row.get("alternateSpine"):
        roots.append("roles/" + str(row["alternateSpine"]).split("/", 1)[0])
    roots = list(dict.fromkeys(roots))
    present = [b for b in roots if b in by_name]
    missing = [b for b in roots if b not in by_name]
    ver, alias, source = derive_source(row)
    character = char_by_id.get(row["characterId"], {})
    skins.append(
        {
            "skinId": row["id"],
            "name": row.get("name"),
            "nameEng": row.get("nameEng"),
            "characterId": row.get("characterId"),
            "characterName": character.get("name"),
            "characterNameEng": character.get("nameEng"),
            "rare": row.get("rare"),
            "folderName": row.get("folderName"),
            "spine": row.get("spine"),
            "alternateSpine": row.get("alternateSpine"),
            "live2d": row.get("live2d"),
            "skillsField": row.get("skills"),
            "skin2dParams": row.get("skin2dParams"),
            "derivedVersion": ver,
            "derivedAlias": alias,
            "derivedSource": source,
            "roleBundles": present,
            "missingRoleBundles": missing,
            "effectCandidateDirs": match_effect_dirs(row),
            "iconAssets": icon_assets_for_row(row),
            "source": "extracted/420-configs/tables/skin_config.json",
            "sourceRow": row_index,
        }
    )
skins_by_id = {s["skinId"]: s for s in skins}

# --- skill / skill icon records ---
skill_records = []
for row in skill_rows:
    icon = row.get("icon")
    icon_key = str(icon) if icon not in (None, "", 0, "0") else None
    skill_records.append(
        {
            "skillId": row["id"],
            "name": row.get("name"),
            "heroId": row.get("heroId"),
            "icon": icon_key,
            "timeline": row.get("timeline"),
            "skillRank": row.get("skillRank"),
            "skillEffect": row.get("skillEffect"),
            "iconAssets": skill_icon_assets.get(icon_key, []) if icon_key else [],
        }
    )
skill_record_by_id = {r["skillId"]: r for r in skill_records}
skill_icon_summary = {
    "uniqueIconIds": len(skill_icon_assets),
    "assetOccurrences": sum(len(v) for v in skill_icon_assets.values()),
    "bundles": skill_icon_bundles,
    "skillsWithIcon": sum(1 for r in skill_records if r["icon"]),
    "skillsWithoutIcon": sum(1 for r in skill_records if not r["icon"]),
    "skillsResolvedToAsset": sum(1 for r in skill_records if r["iconAssets"]),
    "skillsUnresolvedIcon": sum(
        1 for r in skill_records if r["icon"] and not r["iconAssets"]
    ),
}
(C.ART_OUT / "skill-icons.json").write_text(
    json.dumps(
        {
            "source": "extracted/420-configs/tables/skill_config_selected.json + allmanifest.dat",
            "iconCount": len(skill_icon_assets),
            "icons": dict(sorted(skill_icon_assets.items())),
            "skills": skill_records,
            "summary": skill_icon_summary,
        },
        ensure_ascii=False,
        indent=2,
    )
    + "\n",
    encoding="utf-8",
)

# --- character art index (145 playable characters) ---
characters = []
for character in char_rows:
    cid = character["id"]
    doc = char_art.get(cid, {})
    cskins = [s for s in skins if s["characterId"] == cid]
    default_skin_id = character.get("skinId")
    skills = []
    for skill in doc.get("skills", []):
        sid = skill.get("id")
        src = skill_record_by_id.get(sid, {})
        skills.append(
            {
                "skillId": sid,
                "group": skill.get("group"),
                "name": skill.get("name"),
                "rank": skill.get("rank"),
                "icon": src.get("icon"),
                "timeline": src.get("timeline"),
                "iconAssets": src.get("iconAssets", []),
            }
        )
    characters.append(
        {
            "numericId": cid,
            "id": doc.get("id", f"character.{cid}"),
            "name": character.get("name"),
            "nameEn": character.get("nameEn"),
            "team": doc.get("team", "ally"),
            "defaultSkinId": default_skin_id,
            "skins": cskins,
            "skills": skills,
            "skillIconIds": sorted(
                {s["icon"] for s in skills if s.get("icon")},
                key=lambda x: int(x) if x.isdigit() else x,
            ),
            "art": doc.get("art", {}),
        }
    )

# --- effect config rows (decompiled table literal, no Lua execution) ---
lua_path = C.ART_OUT / "lua" / "configs__character_motion_effect_config.lua"
effect_config_fields = ["heroResName", "effectCompName", "motion", "node", "everNode"]
effect_config_rows = []
if lua_path.exists():
    parsed = parse_return_table_text(lua_path.read_text(encoding="utf-8"))
    for index, row in enumerate(parsed, start=1):
        if not isinstance(row, list):
            continue
        rec = {"sourceRow": index}
        rec.update({k: row[i] if i < len(row) else None for i, k in enumerate(effect_config_fields)})
        m = re.match(r"^([0-9]{6})", str(rec.get("heroResName") or ""))
        if m and int(m.group(1)) in skins_by_id:
            rec["possibleSkinId"] = int(m.group(1))
        effect_config_rows.append(rec)

# per-skin effect matches (heuristic, explicitly labelled)
effect_matches = []
for s in skins:
    for d in s["effectCandidateDirs"]:
        effect_matches.append(
            {
                "effectDir": d,
                "bundle": "effects/prefabs/" + d,
                "skinId": s["skinId"],
                "characterId": s["characterId"],
                "folderName": s["folderName"],
                "derivedVersion": s["derivedVersion"],
                "derivedAlias": s["derivedAlias"],
                "evidence": "bundle directory name matches derived version prefix and alias token (heuristic; not runtime-verified)",
            }
        )

# --- bundle plan & closure ---
groups = {
    "roles": sorted({b for s in skins for b in s["roleBundles"]}),
    "icons": icon_bundles,
    "fight_images": fight_bundles,
    "card_atlases": card_atlas_bundles,
    "effect_prefabs": sorted(prefab_dir_to_bundle),
    "effect_shared": sorted(
        e["abName"]
        for e in manifest
        if e["abName"].startswith("effects/") and not e["abName"].startswith("effects/prefabs/")
    ),
}
root_names = sorted({b for names in groups.values() for b in names})
closure = C.close_bundle_closure(root_names, by_name)
dependencies = sorted(set(closure) - set(root_names))
groups["dependencies"] = dependencies
all_bundles = sorted(set(closure))

bundle_records = {}
missing_manifest = []
for name in all_bundles:
    if name not in by_name:
        missing_manifest.append(name)
        continue
    bundle_records[name] = C.bundle_metadata(name, by_name, common, remote_files)
    bundle_records[name]["assets"] = by_name[name].get("assets", [])
    bundle_records[name]["direct_dependencies"] = by_name[name].get("directDependencies", [])

# Determine which group(s) each bundle belongs to.
membership = defaultdict(list)
for group, names in groups.items():
    for name in names:
        membership[name].append(group)
for name, rec in bundle_records.items():
    rec["groups"] = sorted(set(membership.get(name, [])))

total_size = sum((r.get("resinfo_size") or 0) for r in bundle_records.values())
missing_remote = [
    name for name, r in bundle_records.items() if not r.get("remote_present")
]

plan = {
    "stage": "plan",
    "generatedAt": datetime.datetime.now().isoformat(timespec="seconds"),
    "version": version,
    "snapshot": str(C.SNAPSHOT.relative_to(C.ROOT)).replace("\\", "/"),
    "groups": groups,
    "bundles": bundle_records,
    "summary": {
        "rootBundleCount": len(root_names),
        "closureBundleCount": len(all_bundles),
        "dependencyBundleCount": len(dependencies),
        "manifestMissing": missing_manifest,
        "remoteMissing": missing_remote,
        "resinfoTotalBytes": total_size,
        "resinfoTotalMB": round(total_size / 1e6, 1),
        "roleBundleCount": len(groups["roles"]),
        "iconBundleCount": len(groups["icons"]),
        "fightBundleCount": len(groups["fight_images"]),
        "cardAtlasBundleCount": len(groups["card_atlases"]),
        "effectPrefabBundleCount": len(groups["effect_prefabs"]),
        "effectSharedBundleCount": len(groups["effect_shared"]),
    },
}
C.save_json(C.ART_OUT / "bundle-plan.json", plan)

# --- skins / characters / icons / cards / effects / effect config outputs ---
C.save_json(C.ART_OUT / "skins.json", {
    "source": "extracted/420-configs/tables/skin_config.json (4.2.0/190)",
    "rowCount": len(skins),
    "characterIds": sorted({s["characterId"] for s in skins}),
    "skins": skins,
})
C.save_json(C.ART_OUT / "characters.json", {
    "source": "database/characters/4.2.0-190 + extracted/420-configs/tables/skin_config.json + skill_config_selected.json",
    "count": len(characters),
    "characters": characters,
    "extraSkinCharacterIds": sorted(
        {s["characterId"] for s in skins} - {c["id"] for c in char_rows}
    ),
})
C.save_json(C.ART_OUT / "icons.json", {
    "source": "allmanifest.dat asset basenames matching skin icon fields",
    "iconFields": icon_fields,
    "iconIdCount": len(icon_ids),
    "bundles": icon_bundles,
    "iconAssets": dict(sorted(icon_id_to_assets.items())),
    "note": "This is a basename-based inventory, not proof of which UI slot loads each occurrence; every occurrence is retained for downstream selection.",
})
C.save_json(C.ART_OUT / "cards.json", {
    "source": "allmanifest.dat + extracted/420-configs/tables/skill_config_selected.json",
    "handCardAtlasBundles": hand_card_atlas_bundles,
    "supplementaryFightAtlasBundles": supplementary_fight_atlas_bundles,
    "cardAtlasBundles": [
        {
            "abName": name,
            "resinfoSize": common.get("bundles/" + C.bundle_physical(name), {}).get("size"),
            "assets": by_name[name].get("assets", []),
        }
        for name in card_atlas_bundles
    ],
    "fightBundles": fight_bundles,
    "skillIconSummary": skill_icon_summary,
    "note": "Hand-card frames are the sprites inside the four sp_fight_skillcard SpriteAtlas bundles. Three supplementary atlases (sp_fightpassive, sp_fight, ui_fight) cover passive skill icons and battle HUD sprites. Skill art is the per-skill icon in singlebg/fight*/skill/. Extraction results record the actual sprite/image files.",
})
C.save_json(C.ART_OUT / "effects.json", {
    "source": "allmanifest.dat + decompiled configs/character_motion_effect_config.lua",
    "prefabDirCount": len(prefab_dirs),
    "prefabDirs": prefab_dirs,
    "bundleToDir": {b: d for b, d in prefab_dir_to_bundle.items()},
    "heuristicSkinMatches": effect_matches,
    "configRowCount": len(effect_config_rows),
    "configFields": effect_config_fields,
    "configRows": effect_config_rows,
    "note": "heuristicSkinMatches is a directory-name heuristic. Config rows map heroResName to effect component nodes; they do not name the prefab bundle directly. Runtime binding is not verified.",
})
C.save_json(C.ART_OUT / "index.json", {
    "version": version,
    "snapshot": plan["snapshot"],
    "generatedAt": plan["generatedAt"],
    "files": [
        "bundle-plan.json",
        "skins.json",
        "characters.json",
        "icons.json",
        "cards.json",
        "effects.json",
        "skill-icons.json",
        "lua/manifest.json",
    ],
    "summary": {
        "skins": len(skins),
        "skinCharacterIds": len({s["characterId"] for s in skins}),
        "playableCharacters": len(characters),
        "charactersWithArtRecord": len(char_art),
        "skillRows": len(skill_rows),
        "skillIconIds": len(skill_icon_assets),
        "iconIds": len(icon_ids),
        "iconBundles": len(icon_bundles),
        "effectPrefabDirs": len(prefab_dirs),
        "effectConfigRows": len(effect_config_rows),
        "heuristicEffectMatches": len(effect_matches),
        **plan["summary"],
    },
    "sourceHashes": {
        "allmanifest.dat": C.sha256_file(C.CONFIGS / "allmanifest.dat"),
        "resinfo.dat": C.sha256_file(C.CONFIGS / "resinfo.dat"),
        "assetsalias.dat": C.sha256_file(C.CONFIGS / "assetsalias.dat"),
        "skin_config.json": C.sha256_file(C.TABLES / "skin_config.json"),
        "character_config.json": C.sha256_file(C.TABLES / "character_config.json"),
        "skill_config_selected.json": C.sha256_file(C.TABLES / "skill_config_selected.json"),
    },
})
print(json.dumps(plan["summary"], ensure_ascii=False, indent=2))
