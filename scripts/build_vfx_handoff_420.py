"""Build machine-readable VFX / interface-extension handoff artifacts for 4.2.0."""
from __future__ import annotations

import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import art_assets_420_common as C

ART_OUT = ROOT / "outputs" / "art-assets" / "4.2.0-190"
VFX = ART_OUT / "vfx"
VFX.mkdir(parents=True, exist_ok=True)

plan = C.load_json(ART_OUT / "bundle-plan.json")
pulled = {r["ab_name"]: r for r in C.load_json(ART_OUT / "bundles-pulled.json")}
effects = C.load_json(ART_OUT / "effects.json")
skins = C.load_json(ART_OUT / "skins.json")
chars = C.load_json(ART_OUT / "characters.json")

# Candidate effect dirs for 37 (all skins), using the documented name heuristic.
char37 = next(c for c in chars["characters"] if c["numericId"] == 3066)
char37_skins = []
for skin in char37["skins"]:
    dirs = skin.get("effectCandidateDirs", [])
    entries = []
    for d in dirs:
        bundle = "effects/prefabs/" + d
        info = plan["bundles"].get(bundle, {})
        assets = info.get("assets", [])
        groups = {"skill1": [], "skill2": [], "unique": [], "innate": [], "qte": [], "other": []}
        for a in assets:
            name = a.rsplit("/", 1)[-1]
            low = name.lower()
            if "skill1" in low:
                groups["skill1"].append(a)
            elif "skill2" in low:
                groups["skill2"].append(a)
            elif "unique" in low:
                groups["unique"].append(a)
            elif "innate" in low:
                groups["innate"].append(a)
            elif "qte" in low:
                groups["qte"].append(a)
            else:
                groups["other"].append(a)
        entries.append(
            {
                "effectDir": d,
                "prefabBundle": bundle,
                "evidence": "directory name heuristic (version prefix + alias); not runtime-verified",
                "prefabCount": len(assets),
                "prefabsBySkill": groups,
            }
        )
    char37_skins.append(
        {
            "skinId": skin["skinId"],
            "name": skin["name"],
            "folderName": skin["folderName"],
            "effectDirs": dirs,
            "entries": entries,
        }
    )

C.save_json(VFX / "catalog-37.json", {
    "version": {"version_name": "4.2.0", "version_code": 190},
    "characterId": 3066,
    "characterName": "37",
    "note": "Prefab grouping is inferred from prefab filenames + published effectDir name heuristic. It is not a verified skill/timeline binding.",
    "skins": char37_skins,
})


def dependency_records(bundle_name: str):
    info = plan["bundles"].get(bundle_name, {})
    records = []
    for dep in info.get("direct_dependencies", []):
        target = dep[:-4] if dep.endswith(".dat") else dep
        dep_info = plan["bundles"].get(target, {})
        records.append(
            {
                "declared": dep,
                "resolved": target if target in plan["bundles"] else None,
                "physicalFile": dep_info.get("physical_file"),
                "resinfoSize": dep_info.get("resinfo_size"),
                "localBundle": (
                    "original/20261229-091723/bundles/" + dep_info["physical_file"]
                    if dep_info.get("physical_file")
                    else None
                ),
            }
        )
    return records


pilot_bundle = "effects/prefabs/v1a4_37"
pilot_info = plan["bundles"][pilot_bundle]
pilot_assets = pilot_info.get("assets", [])
pilot_pulled = pulled.get(pilot_bundle, {})
pilot_inventory_path = ART_OUT / "inventories" / "effects_prefabs" / (pilot_bundle.replace("/", "__") + ".json")
pilot_inventory = C.load_json(pilot_inventory_path) if pilot_inventory_path.exists() else {}
pilot_texture_dir = ROOT / "extracted" / "art-assets" / "4.2.0-190" / "effects" / "prefabs" / pilot_bundle.replace("/", "__") / "textures"
pilot = {
    "version": {"version_name": "4.2.0", "version_code": 190},
    "status": "bake-ready; not rendered",
    "characterId": 3066,
    "skinId": 306601,
    "skillId": 30660111,
    "skillName": "三角正论",
    "timeline": "37_306601_skill1",
    "effectDir": "v1a4_37",
    "prefabBundle": pilot_bundle,
    "prefabBundleLocal": (
        "original/20261229-091723/bundles/" + pilot_pulled["physical_file"]
        if pilot_pulled.get("physical_file")
        else None
    ),
    "prefabBundleSha256": pilot_pulled.get("actual_sha256"),
    "sourceEvidence": {
        "character": "outputs/art-assets/4.2.0-190/characters.json",
        "skill": "extracted/420-configs/tables/skill_config_selected.json (30660111)",
        "effect": "extracted/420-configs/tables/skill_effect_config_selected.json (30660111)",
        "effectDirMapping": "outputs/art-assets/4.2.0-190/effects.json heuristicSkinMatches (skinId=306601)",
        "bindingStatus": "candidate-only; skill-to-prefab/timeline binding is not runtime-verified",
    },
    "candidatePrefabs": [a for a in pilot_assets if "skill1" in a.lower()],
    "allPrefabAssets": pilot_assets,
    "dependencies": dependency_records(pilot_bundle),
    "objectCounts": pilot_inventory.get("object_counts", {}),
    "extractedTextures": [t.get("file") for t in pilot_inventory.get("textures", [])],
    "extractedTextureDirectory": str(pilot_texture_dir.relative_to(ROOT)).replace("\\", "/"),
    "materialCount": len(pilot_inventory.get("materials", [])),
    "proposedVfx": {
        "id": "character.37.skin.306601.skill1.vfx",
        "type": "vfx",
        "usage": "skill",
        "kind": "flipbook",
        "status": "not-baked",
        "frameCount": 0,
        "fps": 30,
        "durationMs": 0,
        "loop": False,
        "blend": "additive",
        "anchor": {"x": 0.5, "y": 0.5},
        "layers": [],
        "source": {
            "prefabs": [a for a in pilot_assets if "skill1" in a.lower()],
            "prefabBundle": pilot_bundle,
            "bakeNote": "Requires a Unity/particle renderer or equivalent baker; this dataset only supplies raw bundles, textures/materials and object inventories.",
        },
    },
    "note": "No frame sequence has been fabricated. This package is ready for a renderer/baker; the proposedVfx skeleton shows the fields the runtime interface must accept.",
}
C.save_json(VFX / "pilot-37-skill1.json", pilot)

# Proposed interface additions (machine-readable).
proposed = {
    "version": {"version_name": "4.2.0", "version_code": 190},
    "status": "historical proposal (v0.1 era); superseded by r94 implementation — see docs/R94_RUNTIME_ART.md",
    "supersededBy": "docs/R94_RUNTIME_ART.md",
    "characterInterface": {
        "historicalNote": "These v0.1 gaps were addressed by r94: formation/roster fields, animationCatalog and type=vfx kind=flipbook are implemented; docs/R94_RUNTIME_ART.md is the accepted contract.",
        "currentGap": [
            "art.resources.assets[].type accepts only spine/image",
            "presentationAnimation is a hint and effectAssets is reserved but image-only",
            "interface has no explicit formation/illustration asset field",
            "no schema field for native skeleton facing or animation catalog",
        ],
        "proposedFields": {
            "art.formationAssetId": {
                "type": "string",
                "required": False,
                "references": "an image asset in the same art.resources.assets, usage='formation'",
                "purpose": "编队/详情页大立绘（本包 headicon_img）",
            },
            "art.rosterAssetId": {
                "type": "string",
                "required": False,
                "references": "an image asset in the same art.resources.assets, usage='roster'",
                "purpose": "名册/编队槽位半身像（本包 headicon_middle）",
            },
            "art.portraitAssetId": {
                "type": "string",
                "required": False,
                "current": True,
                "references": "an image asset in the same art.resources.assets, usage='portrait'",
                "purpose": "小头像（本包 headicon_small）",
            },
            "art.nativeFacing": {
                "type": "string",
                "enum": ["left", "right", "unknown"],
                "required": False,
                "purpose": "Spine 骨架原生朝向；当前 37/河盗已知为 left，其余未验证",
            },
            "art.animationCatalog": {
                "type": "object",
                "required": False,
                "purpose": "按 battleAssetId 提供 bones/slots/动画名与时长；来自 runtime/spine-metadata.json",
            },
        },
        "skillsEffectAssetsProposal": {
            "currentSchema": "effectAssets?: [{assetId, durationMs?, scale?}] (docs/INTERFACE_CHANGES.md, image-only in UI)",
            "proposedEntryFields": {
                "assetId": "required; may reference an image asset or a new type='vfx' asset",
                "trigger": "cast | hit | afterCast | buffApply | buffExpire (default cast)",
                "delayMs": "optional non-negative integer relative to trigger",
                "durationMs": "optional integer; overrides vfx descriptor duration",
                "loop": "optional boolean",
                "scale": "optional number",
                "anchor": "caster | target | center | slot",
                "targetScope": "self | selected | allEnemies | allAllies | all",
                "layer": "front | back",
            },
            "compatibility": "existing fields assetId/durationMs/scale keep their meaning; new fields optional",
        },
    },
    "vfxAssetType": {
        "type": "vfx",
        "usage": "skill | hit | buff | common",
        "kindEnum": ["flipbook", "spine", "unity-prefab"],
        "flipbook": {
            "required": ["id", "type", "usage", "kind", "fps", "frameCount", "durationMs", "layers"],
            "layers": [
                {
                    "id": "string",
                    "frames": "non-empty array of image files declared in resources.files[]",
                    "blend": "normal | additive | multiply",
                    "delayMs": "integer >= 0",
                    "fps": "optional integer, default asset fps",
                    "loop": "boolean (layer-level optional)",
                    "offset": "[x, y] optional normalized canvas offset",
                    "scale": "number optional",
                }
            ],
            "anchor": {"x": "0..1", "y": "0..1"},
            "pixelSize": "[width, height] optional",
            "source": {"prefab": "string optional", "timeline": "string optional", "bakeFps": "integer optional"},
        },
        "spine": {
            "required": ["skeleton", "skeletonFormat", "spineVersion", "atlas", "pages", "animation"],
            "note": "Reuses existing Spine runtime; only valid if an effect was converted to Spine.",
        },
        "unityPrefab": {
            "required": ["bundle", "prefab", "dependencies"],
            "runtimeRequirement": "Unity ParticleSystem/Animation/Shader runtime or offline baker",
            "note": "Archival/reference only for WebView2; not directly renderable by current app.",
        },
    },
    "implementationTouchpoints": [
        "app/tools/interface_art.py: allow type='vfx'; validate frames/files and skill effectAssets references; validate formationAssetId/rosterAssetId as local image assets",
        "app/src/engine: pass through vfx descriptors in catalog; retain formationAssetId/rosterAssetId in CharacterDef and battle_preview/catalog",
        "app/web/js/app.js: use formationAssetId in formation/detail screens; extend playSkillEffect to play flipbook/spine vfx with trigger/delay/anchor/layers",
        "docs/INTERFACE_CHANGES.md + docs/BATTLE_ROUND_INTERFACE.md: publish the accepted contract after implementation",
    ],
    "acceptance": [
        "A pilot flipbook for character 37 skill 30660111 validates and renders from skills[].effectAssets without touching battle state.",
        "Missing or malformed vfx asset produces a diagnostic and empty effect layer, never a crash or silently borrowed asset.",
        "Character 37 interface with avatar/formation assets passes interface_art.py and shows both in formation/detail UI.",
        "All 145 default character fragments keep existing v0.1 fields compatible; old interfaces continue to load.",
    ],
}
C.save_json(VFX / "proposed-schema.json", proposed)
print("wrote", VFX.relative_to(ROOT), "pilot prefabs", len(pilot["candidatePrefabs"]), "deps", len(pilot["dependencies"]))
