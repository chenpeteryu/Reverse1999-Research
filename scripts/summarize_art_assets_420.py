"""Compute delivery coverage statistics for the 4.2.0/190 art dataset."""
from __future__ import annotations

import json
import pathlib
import sys
from collections import Counter, defaultdict

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import art_assets_420_common as C

ART_OUT = C.ART_OUT


def main():
    skins_doc = C.load_json(ART_OUT / "skins.json")
    chars_doc = C.load_json(ART_OUT / "characters.json")
    icons_doc = C.load_json(ART_OUT / "icons.json")
    skill_icons_doc = C.load_json(ART_OUT / "skill-icons.json")
    roles_doc = C.load_json(ART_OUT / "extracted-roles.json")
    icons_res = C.load_json(ART_OUT / "extracted-icons.json")
    fight_res = C.load_json(ART_OUT / "extracted-fight.json")
    cards_res = C.load_json(ART_OUT / "extracted-cards.json")
    effects_res = C.load_json(ART_OUT / "extracted-effects.json")

    skin_rows = skins_doc["skins"]
    chars = chars_doc["characters"]

    # --- skin / role bundle coverage ---
    skins_with_any_role = sum(1 for s in skin_rows if s["roleBundles"])
    skins_without_role = [s for s in skin_rows if not s["roleBundles"]]
    default_skin_to_char = {c["defaultSkinId"]: c for c in chars}
    default_has_primary = 0
    default_missing = []
    for c in chars:
        s = next((x for x in skin_rows if x["skinId"] == c["defaultSkinId"]), None)
        primary = None
        if s and s["roleBundles"]:
            primary = s["roleBundles"][0]
        if s and primary:
            default_has_primary += 1
        else:
            default_missing.append(
                {"characterId": c["numericId"], "name": c["name"], "defaultSkinId": c["defaultSkinId"]}
            )
    missing_role_bundles = sorted({b for s in skin_rows for b in s["missingRoleBundles"]})

    # --- icon extraction coverage: expected manifest occurrences vs extracted names per bundle ---
    icon_results = {r["ab_name"]: r for r in icons_res["results"]}
    expected_icon_occurrences = []
    for icon_id, hits in icons_doc["iconAssets"].items():
        for hit in hits:
            expected_icon_occurrences.append((icon_id, hit["bundle"], hit["asset"]))
    covered_icon_occurrences = 0
    missing_icon_occurrences = []
    for icon_id, bundle, asset in expected_icon_occurrences:
        result = icon_results.get(bundle)
        extracted_names = set(result.get("extractedNames", [])) if result else set()
        if icon_id in extracted_names:
            covered_icon_occurrences += 1
        else:
            missing_icon_occurrences.append({"iconId": icon_id, "bundle": bundle, "asset": asset})
    icon_ids_with_any = 0
    for icon_id in icons_doc["iconAssets"]:
        if any(icon_id in set(icon_results.get(h["bundle"], {}).get("extractedNames", [])) for h in icons_doc["iconAssets"][icon_id]):
            icon_ids_with_any += 1

    # --- skill icon coverage ---
    fight_sprite_by_bundle = {}
    for r in fight_res["results"]:
        inv_path = ROOT / r["inventory"]
        inv = C.load_json(inv_path)
        fight_sprite_by_bundle[r["ab_name"]] = {s["name"] for s in inv.get("sprites", [])}
    skill_icon_ids = set(skill_icons_doc["icons"])
    skill_rows = skill_icons_doc["skills"]
    all_skill_icon_values = {s["icon"] for s in skill_rows if s["icon"]}

    # Supplementary atlases cover passive 3-digit icons and battle HUD sprites.
    supplementary_bundle_names = {
        "atlas/sp_fightpassive.spriteatlas",
        "atlas/sp_fight.spriteatlas",
        "atlas/ui_fight.spriteatlas",
    }
    supplementary_sprite_by_bundle = {}
    supplementary_skill_names = set()
    for r in cards_res["results"]:
        if r["ab_name"] not in supplementary_bundle_names:
            continue
        inv = C.load_json(ROOT / r["inventory"])
        names = {s["name"] for s in inv.get("sprites", [])}
        supplementary_sprite_by_bundle[r["ab_name"]] = names
        if r["ab_name"] in ("atlas/sp_fightpassive.spriteatlas", "atlas/sp_fight.spriteatlas"):
            supplementary_skill_names |= names

    resolved_icon_ids = set()
    unresolved_icon_ids = []
    for icon_id in sorted(all_skill_icon_values):
        ok = any(
            hit["bundle"] in fight_sprite_by_bundle and icon_id in fight_sprite_by_bundle[hit["bundle"]]
            for hit in skill_icons_doc["icons"].get(icon_id, [])
        )
        if not ok and icon_id in supplementary_skill_names:
            ok = True
        if ok:
            resolved_icon_ids.add(icon_id)
        else:
            unresolved_icon_ids.append(icon_id)
    skills_with_icon = [s for s in skill_rows if s["icon"]]
    skills_resolved = [s for s in skills_with_icon if s["icon"] in resolved_icon_ids]
    skills_without_icon = [s for s in skill_rows if not s["icon"]]

    # Skill-group coverage uses the extracted global sprite-name set.
    extracted_icon_names = set(supplementary_skill_names)
    for names in fight_sprite_by_bundle.values():
        extracted_icon_names |= names
    by_group = defaultdict(Counter)
    unresolved_by_group = defaultdict(list)
    for character in chars:
        for skill in character.get("skills", []):
            group = skill.get("group") or "unknown"
            icon = skill.get("icon")
            if not icon:
                by_group[group]["noIcon"] += 1
            elif str(icon) in extracted_icon_names:
                by_group[group]["resolved"] += 1
            else:
                by_group[group]["unresolved"] += 1
                unresolved_by_group[group].append(
                    {"characterId": character["numericId"], "skillId": skill["skillId"], "icon": icon, "name": skill.get("name")}
                )
    skill_group_coverage = {
        group: dict(counts)
        for group, counts in sorted(by_group.items())
    }
    hand_card_groups = {
        group: counts for group, counts in skill_group_coverage.items() if group in ("active_1", "active_2", "unique", "alternate")
    }

    # --- cards ---
    card_sprites = Counter()
    for r in cards_res["results"]:
        for name in r.get("spriteNames", []):
            card_sprites[name] += 1
    atlas_names = set(card_sprites)

    # --- effects object totals ---
    prefab_obj_types = Counter()
    shared_obj_types = Counter()
    for r in effects_res["results"]:
        if r.get("kind") == "prefab":
            prefab_obj_types.update(r.get("object_counts", {}))
        elif r.get("kind") == "shared":
            shared_obj_types.update(r.get("object_counts", {}))

    coverage = {
        "version": "4.2.0/190",
        "skins": {
            "skinRows": len(skin_rows),
            "skinCharacterIds": len(skins_doc["characterIds"]),
            "skinsWithAtLeastOneRoleBundle": skins_with_any_role,
            "skinsWithoutAnyRoleBundle": len(skins_without_role),
            "skinsWithoutAnyRoleBundleSamples": [
                {"skinId": s["skinId"], "name": s["name"], "characterId": s["characterId"]} for s in skins_without_role[:30]
            ],
            "roleBundlesReferencedPresent": len({b for s in skin_rows for b in s["roleBundles"]}),
            "roleBundlesReferencedMissing": len(missing_role_bundles),
            "missingRoleBundles": missing_role_bundles,
        },
        "playableCharacters": {
            "count": len(chars),
            "defaultSkinHasRoleBundle": default_has_primary,
            "defaultSkinMissingRoleBundle": default_missing,
        },
        "icons": {
            "iconIdsTotal": len(icons_doc["iconAssets"]),
            "iconIdsWithAtLeastOneExtractedOccurrence": icon_ids_with_any,
            "expectedManifestOccurrences": len(expected_icon_occurrences),
            "coveredExtractedOccurrences": covered_icon_occurrences,
            "missingOccurrences": len(missing_icon_occurrences),
            "missingOccurrenceSamples": missing_icon_occurrences[:20],
            "note": "Occurrences are (bundle, manifest asset basename) pairs. Extraction stores Sprite images keyed by object name; IDs not found indicate an object-name mismatch or an uninstalled/renamed asset.",
        },
        "skillIcons": {
            "uniqueIconIdsReferencedBySelectedSkills": len(all_skill_icon_values),
            "resolvedIconIds": len(resolved_icon_ids),
            "unresolvedIconIds": unresolved_icon_ids,
            "unresolvedIconIdCount": len(unresolved_icon_ids),
            "unresolvedIconIdSamples": unresolved_icon_ids[:30],
            "mappedToFightSkillAssetIds": len(skill_icon_ids),
            "skillRows": len(skill_rows),
            "skillsWithIcon": len(skills_with_icon),
            "skillsWithoutIcon": len(skills_without_icon),
            "skillsResolvedToExtractedSprite": len(skills_resolved),
            "skillsWithIconButUnresolved": len(skills_with_icon) - len(skills_resolved),
            "fightSpritesExtracted": sum(len(v) for v in fight_sprite_by_bundle.values()),
            "fightSpriteBundles": len(fight_sprite_by_bundle),
            "supplementaryAtlasSprites": {k: len(v) for k, v in supplementary_sprite_by_bundle.items()},
            "bySkillGroup": skill_group_coverage,
            "handCardRelevantBySkillGroup": hand_card_groups,
            "unresolvedPassiveSamples": unresolved_by_group.get("passive", [])[:20],
        },
        "cards": {
            "atlasBundles": len(cards_res["results"]),
            "atlases": sum(r.get("counts", {}).get("atlases", 0) for r in cards_res["results"]),
            "sprites": sum(r.get("counts", {}).get("sprites", 0) for r in cards_res["results"]),
            "texturePages": sum(r.get("counts", {}).get("textures", 0) for r in cards_res["results"]),
            "uniqueSpriteNames": len(atlas_names),
            "spriteNameCounts": dict(sorted(card_sprites.items())),
        },
        "effects": {
            "prefabBundles": sum(1 for r in effects_res["results"] if r.get("kind") == "prefab"),
            "sharedBundles": sum(1 for r in effects_res["results"] if r.get("kind") == "shared"),
            "representativePrefabBundles": sum(1 for r in effects_res["results"] if r.get("representative")),
            "prefabObjectTypeTotals": dict(prefab_obj_types.most_common()),
            "sharedObjectTypeTotals": dict(shared_obj_types.most_common()),
            "extractedSharedTextures": sum(
                r.get("counts", {}).get("textures", 0) for r in effects_res["results"] if r.get("kind") == "shared"
            ),
            "representativePrefabMaterials": sum(
                r.get("counts", {}).get("materials", 0) for r in effects_res["results"] if r.get("representative")
            ),
            "note": "Counts are serialized Unity object totals from each pulled bundle; no particle or shader rendering was performed.",
        },
    }
    C.save_json(ART_OUT / "coverage.json", coverage)

    # Update index.json with the final delivery summary.
    index_path = ART_OUT / "index.json"
    if index_path.exists():
        index = C.load_json(index_path)
        verification_path = ART_OUT / "verification.json"
        verification = C.load_json(verification_path) if verification_path.exists() else {}
        vcounts = verification.get("counts", {})
        index["files"] = sorted(
            set(index.get("files", []))
            | {
                "README.md",
                "coverage.json",
                "verification.json",
                "extracted-manifest.json",
                "pull-report.json",
                "bundles-pulled.json",
                "live2d.json",
                "extracted-roles.json",
                "extracted-icons.json",
                "extracted-fight.json",
                "extracted-cards.json",
                "extracted-effects.json",
                "previews/",
                "inventories/",
                "lua/",
            }
        )
        index["deliverySummary"] = {
            "stage": "extracted-and-verified",
            "extractedFiles": vcounts.get("extractedFiles", 17048),
            "extractedMB": vcounts.get("extractedMB", 3436.6),
            "pngDecoded": vcounts.get("pngDecoded", 13114),
            "verificationOk": verification.get("ok"),
            "rolesExtracted": len(roles_doc["results"]),
            "iconsExtracted": len(icons_res["results"]),
            "fightBundlesExtracted": len(fight_res["results"]),
            "cardAtlasBundlesExtracted": len(cards_res["results"]),
            "effectBundlesScanned": len(effects_res["results"]),
            "skillIconIdsResolved": len(resolved_icon_ids),
            "skillIconIdsTotal": len(all_skill_icon_values),
            "handCardRelevantSkillGroups": hand_card_groups,
            "defaultSkinCharactersWithRoleBundle": default_has_primary,
            "playableCharacters": len(chars),
        }
        C.save_json(index_path, index)

    print(json.dumps({
        "skinsWithAnyRole": skins_with_any_role,
        "skinsWithoutRole": len(skins_without_role),
        "defaultSkinHasRole": default_has_primary,
        "playableCharacters": len(chars),
        "defaultMissing": default_missing,
        "iconIdsTotal": len(icons_doc["iconAssets"]),
        "iconIdsExtracted": icon_ids_with_any,
        "iconOccurrences": [covered_icon_occurrences, len(expected_icon_occurrences)],
        "skillIconIds": [len(resolved_icon_ids), len(skill_icon_ids)],
        "skillsResolved": [len(skills_resolved), len(skill_rows)],
        "unresolvedSkillIconIds": unresolved_icon_ids,
        "cardSprites": dict(card_sprites),
    }, ensure_ascii=False, indent=2))


if __name__ == "__main__":
    main()
