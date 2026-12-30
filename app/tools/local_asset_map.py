#!/usr/bin/env python3
"""Generate / verify the local battle asset map.

The map is metadata only: it references the interface assets already imported
under app/resources and never copies original art, audio or game tables.

Usage:
  python app/tools/local_asset_map.py            # write app/web/local-assets-map.json
  python app/tools/local_asset_map.py --check    # verify the checked-in map is current
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_OUTPUT = ROOT / "app" / "web" / "local-assets-map.json"


def load_json(path: Path) -> dict:
    with path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def build_map() -> tuple[dict, list[str]]:
    errors: list[str] = []
    characters: dict[str, dict] = {}
    stages: dict[str, dict] = {}
    character_sources: list[str] = []
    stage_sources: list[str] = []

    packages = ROOT / "app/resources/interfaces"
    actors = [p for category in ("characters","enemies") for p in (packages/category).glob("*/definition.json")]
    for path in sorted(actors):
        doc = load_json(path)
        if doc.get("format") == "local-v1":
            continue
        character_id = doc.get("id")
        if not isinstance(character_id, str) or not character_id:
            errors.append(f"{path}: missing character id")
            continue
        art = doc.get("art") if isinstance(doc.get("art"), dict) else {}
        resources = art.get("resources") if isinstance(art.get("resources"), dict) else {}
        local_assets = resources.get("assets") if isinstance(resources.get("assets"), list) else []
        asset_ids = {item.get("id") for item in local_assets if isinstance(item, dict) and item.get("id")}
        battle_asset_id = art.get("battleAssetId")
        if battle_asset_id and battle_asset_id not in asset_ids:
            errors.append(f"{path}: battleAssetId {battle_asset_id!r} is not declared in art.resources.assets")
        portrait_asset_id = art.get("portraitAssetId")
        if portrait_asset_id and portrait_asset_id not in asset_ids:
            errors.append(f"{path}: portraitAssetId {portrait_asset_id!r} is not declared in art.resources.assets")

        resource_root = resources.get("root")
        if isinstance(resource_root, str) and resource_root:
            for entry in resources.get("files", []) or []:
                relative = entry.get("path") if isinstance(entry, dict) else None
                if not isinstance(relative, str) or not relative:
                    continue
                target = ROOT / "app" / "resources" / resource_root / relative
                if not target.is_file():
                    errors.append(f"{path}: interface file missing: {resource_root}/{relative}")

        animations = art.get("animations") if isinstance(art.get("animations"), dict) else {}
        available = art.get("availableSourceAnimations") if isinstance(art.get("availableSourceAnimations"), list) else []
        animation_names = sorted(
            {
                value
                for value in list(animations.values()) + available
                if isinstance(value, str) and value
            }
        )
        skills: dict[str, dict] = {}
        for skill in doc.get("skills", []) or []:
            if not isinstance(skill, dict) or skill.get("id") is None:
                continue
            skill_id = str(skill.get("id"))
            presentation = skill.get("presentationAnimation")
            if isinstance(presentation, str) and presentation and presentation not in animation_names:
                errors.append(
                    f"{path}: skill {skill_id} presentationAnimation {presentation!r} is not in animations/source animations"
                )
            skills[skill_id] = {
                "name": skill.get("name") or "",
                "group": skill.get("group") or "",
                "rank": skill.get("rank") or 0,
                "presentationAnimation": presentation or "",
            }

        characters[character_id] = {
            "id": character_id,
            "name": doc.get("name") or "",
            "nameEn": doc.get("nameEn") or "",
            "team": doc.get("team") or "",
            "numericId": doc.get("numericId"),
            "battleAssetId": battle_asset_id or "",
            "portraitAssetId": portrait_asset_id or "",
            "assetIds": sorted(item for item in asset_ids if item),
            "animations": animations,
            "availableAnimations": animation_names,
            "skills": skills,
        }
        character_sources.append(path.relative_to(ROOT).as_posix())

    for path in sorted((packages / "stages").glob("*/definition.json")):
        doc = load_json(path)
        if doc.get("format") == "local-v1":
            continue
        stage_id = doc.get("id")
        if not isinstance(stage_id, str) or not stage_id:
            errors.append(f"{path}: missing stage id")
            continue
        battle = doc.get("battle") if isinstance(doc.get("battle"), dict) else {}
        stages[stage_id] = {
            "id": stage_id,
            "name": doc.get("name") or "",
            "nameEn": doc.get("nameEn") or "",
            "episodeId": doc.get("episodeId"),
            "playerMax": battle.get("playerMax"),
            "monsterMax": battle.get("monsterMax"),
            "roleNum": battle.get("roleNum"),
            "maxRound": battle.get("maxRound"),
            "enemySlots": doc.get("enemyTeam", []),
        }
        stage_sources.append(path.relative_to(ROOT).as_posix())

    mapping = {
        "format": "re1999-local-asset-map",
        "schemaVersion": 1,
        "generatedBy": "app/tools/local_asset_map.py",
        "source": {"characters": character_sources, "stages": stage_sources},
        "stages": stages,
        "characters": characters,
        # The r89 synthetic trace uses A/E/S and skill ids 1/2. They are
        # explicitly marked synthetic placeholders, never real game content.
        "fixtureEntities": {
            "A": {
                "label": "A（合成我方）",
                "team": "ally",
                "placeholderGlyph": "A",
                "synthetic": True,
            },
            "E": {
                "label": "E（合成敌方）",
                "team": "enemy",
                "placeholderGlyph": "E",
                "synthetic": True,
            },
            "S": {
                "label": "S（合成替补）",
                "team": "enemy",
                "placeholderGlyph": "S",
                "synthetic": True,
            },
        },
        "fixtureSkills": {
            "1": {
                "name": "合成技能 #1",
                "group": "active_1",
                "rank": 1,
                "presentationAnimation": "skill1",
                "synthetic": True,
            },
            "2": {
                "name": "合成技能 #2",
                "group": "active_2",
                "rank": 1,
                "presentationAnimation": "skill2",
                "synthetic": True,
            },
        },
    }
    return mapping, errors


def serialized(mapping: dict) -> str:
    return json.dumps(mapping, ensure_ascii=False, indent=2) + "\n"


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true", help="verify the output map is current and valid")
    parser.add_argument("--output", default=str(DEFAULT_OUTPUT))
    args = parser.parse_args()

    output = Path(args.output)
    mapping, errors = build_map()
    if errors:
        print(f"FAIL: {len(errors)} asset-map validation issue(s):", file=sys.stderr)
        for item in errors:
            print(f"  - {item}", file=sys.stderr)
        return 1
    text = serialized(mapping)
    if args.check:
        if not output.is_file():
            print(f"FAIL: missing map {output}", file=sys.stderr)
            return 1
        current = output.read_text(encoding="utf-8")
        if current != text:
            print(f"FAIL: {output} is stale; run app/tools/local_asset_map.py", file=sys.stderr)
            return 1
        print(
            f"OK: {output.relative_to(ROOT).as_posix()} current; "
            f"{len(mapping['characters'])} characters, {len(mapping['stages'])} stages"
        )
        return 0
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(text, encoding="utf-8", newline="\n")
    print(
        f"wrote {output.relative_to(ROOT).as_posix()}: "
        f"{len(mapping['characters'])} characters, {len(mapping['stages'])} stages, "
        f"{len(mapping['fixtureEntities'])} fixture entities"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
