"""Index 4.2.0/190 character mechanics code and map all character skills to
behavior/condition/effect tables.

Reads:
  extracted/420-lua-src/                  4.2.0 fight modules + 19 schemas
  extracted/420-character-lua-src/        4.2.0 character modules + all schemas + SkillHelper
  extracted/420-configs/tables/           4.2.0 selected skill/effect tables
  extracted/420-configs-lua/              4.2.0 behavior/condition config data
  database/characters/4.2.0-190/          145 character interface JSONs

Writes under outputs/character-mechanics-420/.
No Lua bytecode is executed; all data tables are parsed as literals.
"""
from __future__ import annotations

import datetime
import hashlib
import json
import pathlib
import re
import sys
from collections import Counter, defaultdict

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import art_assets_420_common as C
from lua_literal import parse_return_table_text

OUT = ROOT / "outputs" / "character-mechanics-420"
OUT.mkdir(parents=True, exist_ok=True)

FIGHT_SRC = ROOT / "extracted" / "420-lua-src"
CHAR_SRC = ROOT / "extracted" / "420-character-lua-src"
CONFIG_TABLES = ROOT / "extracted" / "420-configs" / "tables"
CONFIG_LUA = ROOT / "extracted" / "420-configs-lua"
CHARACTERS = ROOT / "database" / "characters" / "4.2.0-190"


def save(name: str, value) -> None:
    (OUT / name).write_text(
        json.dumps(value, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )


def sha256(path: pathlib.Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def schema_fields(module: str) -> dict:
    fname = module.replace("/", "__")
    if not fname.endswith(".lua"):
        fname += ".lua"
    path = FIGHT_SRC / fname
    if not path.exists():
        path = CHAR_SRC / fname
    text = path.read_text(encoding="utf-8")
    match = re.search(r"local fields = \{(.*?)\n\}", text, re.S)
    if not match:
        return {}
    return {k: int(v) for k, v in re.findall(r"(\w+)\s*=\s*(\d+)", match.group(1))}


def load_rows(table_json: str) -> list[dict]:
    doc = json.loads((CONFIG_TABLES / table_json).read_text(encoding="utf-8"))
    rows = []
    for row in doc.get("rows", []):
        if isinstance(row, dict) and "values" in row:
            rows.append(row["values"])
        elif isinstance(row, dict):
            rows.append(row)
        elif isinstance(row, list):
            fields = doc.get("schema_fields_one_based", {})
            rows.append({k: (row[v - 1] if v - 1 < len(row) else None) for k, v in fields.items()})
    return rows


def load_lua_table(file_name: str) -> list:
    text = (CONFIG_LUA / file_name).read_text(encoding="utf-8")
    return parse_return_table_text(text)


def norm_int(value):
    if value is None or value == "":
        return None
    if isinstance(value, bool):
        return int(value)
    if isinstance(value, int):
        return value
    try:
        return int(str(value).split("#", 1)[0])
    except Exception:
        return None


# --- behavior / condition legends ---
behavior_fields = schema_fields("modules/configs/excel2json/lua_skill_behavior.lua")
condition_fields = schema_fields("modules/configs/excel2json/lua_skill_behavior_condition.lua")
behavior_rows = load_lua_table("configs__skill_behavior_config.lua")
condition_rows = load_lua_table("configs__skill_behavior_condition_config.lua")

behavior_legend = {}
for row in behavior_rows:
    if not isinstance(row, list):
        continue
    item = {k: (row[i - 1] if i - 1 < len(row) else None) for k, i in behavior_fields.items()}
    if item.get("id") is None:
        continue
    behavior_legend[str(item["id"])] = item

condition_legend = {}
for row in condition_rows:
    if not isinstance(row, list):
        continue
    item = {k: (row[i - 1] if i - 1 < len(row) else None) for k, i in condition_fields.items()}
    if item.get("id") is None:
        continue
    condition_legend[str(item["id"])] = item

save(
    "behavior-legend.json",
    {
        "version": {"version_name": "4.2.0", "version_code": 190},
        "source": "extracted/420-configs-lua/configs__skill_behavior_config.lua + 420-lua-src schema",
        "rowCount": len(behavior_legend),
        "rows": behavior_legend,
    },
)
save(
    "condition-legend.json",
    {
        "version": {"version_name": "4.2.0", "version_code": 190},
        "source": "extracted/420-configs-lua/configs__skill_behavior_condition_config.lua + 420-lua-src schema",
        "rowCount": len(condition_legend),
        "rows": condition_legend,
    },
)

# --- skill/effect tables ---
skill_rows = load_rows("skill_config_selected.json")
effect_rows = load_rows("skill_effect_config_selected.json")
skill_by_id = {}
for row in skill_rows:
    sid = norm_int(row.get("id"))
    if sid is not None:
        skill_by_id[sid] = row
effect_by_id = {}
for row in effect_rows:
    eid = norm_int(row.get("id"))
    if eid is not None:
        effect_by_id[eid] = row

PARAM_SLOTS = range(1, 21)
EFFECT_FIELDS = [
    "id", "desc", "type", "isQteBlock", "isBigSkill", "needExPoint",
    "skillEffectType", "isExtra", "clientIgnoreCondition", "powerCost",
    "qtePowerCost", "bigSkillPoint", "targetLimit", "showTag", "effectTag",
    "resistancesTag", "damageRate", "logicTarget",
]


def parse_behavior_slots(effect: dict) -> tuple[list[dict], list[dict]]:
    behaviors = []
    conditions = []
    for slot in PARAM_SLOTS:
        raw = effect.get(f"behavior{slot}")
        if raw not in (None, "", 0, "0"):
            parts = str(raw).split("#")
            code = norm_int(parts[0]) if parts else None
            legend = behavior_legend.get(str(code)) if code is not None else None
            behaviors.append(
                {
                    "slot": slot,
                    "code": code,
                    "type": legend.get("type") if legend else None,
                    "resolved": legend is not None,
                    "raw": str(raw),
                    "params": parts[1:],
                    "target": effect.get(f"behaviorTarget{slot}"),
                    "limit": effect.get(f"limit{slot}"),
                    "roundLimit": effect.get(f"roundLimit{slot}"),
                }
            )
        raw_cond = effect.get(f"condition{slot}")
        if raw_cond not in (None, "", 0, "0"):
            parts = str(raw_cond).split("#")
            head = parts[0]
            if any(op in head for op in "&|!"):
                # Some 4.2 rows use compound condition expressions such as
                # "3201&21201" or "25208&19208#31100142". Preserve the raw
                # expression and resolve every numeric condition id.
                codes = [int(x) for x in re.findall(r"\d+", head)]
                components = []
                for code in codes:
                    legend = condition_legend.get(str(code))
                    components.append(
                        {
                            "code": code,
                            "type": legend.get("type") if legend else None,
                            "resolved": legend is not None,
                        }
                    )
                all_resolved = bool(components) and all(c["resolved"] for c in components)
                conditions.append(
                    {
                        "slot": slot,
                        "code": None,
                        "composite": True,
                        "components": components,
                        "type": "Composite" if all_resolved else None,
                        "resolved": all_resolved,
                        "raw": str(raw_cond),
                        "params": parts[1:],
                        "target": effect.get(f"conditionTarget{slot}"),
                    }
                )
            else:
                code = norm_int(head)
                legend = condition_legend.get(str(code)) if code is not None else None
                conditions.append(
                    {
                        "slot": slot,
                        "code": code,
                        "composite": False,
                        "type": legend.get("type") if legend else None,
                        "resolved": legend is not None,
                        "raw": str(raw_cond),
                        "params": parts[1:],
                        "target": effect.get(f"conditionTarget{slot}"),
                    }
                )
    return behaviors, conditions


# --- character interface JSONs ---
characters = []
for path in sorted(CHARACTERS.glob("character_*.json")):
    try:
        doc = json.loads(path.read_text(encoding="utf-8"))
    except Exception:
        continue
    if not isinstance(doc, dict) or doc.get("numericId") is None:
        continue
    characters.append(doc)
characters.sort(key=lambda d: int(d["numericId"]))

char_map = []
summary = Counter()
behavior_type_counts = Counter()
condition_type_counts = Counter()
unresolved_behavior_ids = set()
unresolved_condition_ids = set()
character_skill_roles = {}

for char in characters:
    cid = int(char["numericId"])
    char_entry = {
        "characterId": cid,
        "name": char.get("name"),
        "nameEn": char.get("nameEn"),
        "skills": [],
    }
    for skill_ref in char.get("skills", []):
        sid = norm_int(skill_ref.get("id"))
        if sid is None:
            continue
        skill_row = skill_by_id.get(sid)
        if skill_row is None:
            char_entry["skills"].append(
                {
                    "skillId": sid,
                    "group": skill_ref.get("group"),
                    "name": skill_ref.get("name"),
                    "error": "skill id not found in skill_config_selected",
                }
            )
            summary["skillsMissingConfig"] += 1
            continue
        eid = norm_int(skill_row.get("skillEffect"))
        effect_row = effect_by_id.get(eid) if eid is not None else None
        item = {
            "skillId": sid,
            "group": skill_ref.get("group"),
            "name": skill_ref.get("name") or skill_row.get("name"),
            "skillRank": skill_row.get("skillRank"),
            "timeline": skill_row.get("timeline"),
            "icon": skill_row.get("icon"),
            "skillEffect": eid,
        }
        if effect_row is None:
            item["error"] = "skillEffect not found in skill_effect_config_selected"
            summary["effectsMissing"] += 1
        else:
            behaviors, conditions = parse_behavior_slots(effect_row)
            item["effect"] = {
                "id": eid,
                "fields": {k: effect_row.get(k) for k in EFFECT_FIELDS if k in effect_row},
                "behaviors": behaviors,
                "conditions": conditions,
            }
            summary["effectsResolved"] += 1
            summary["behaviorOccurrences"] += len(behaviors)
            summary["conditionOccurrences"] += len(conditions)
            for b in behaviors:
                if b["resolved"]:
                    summary["behaviorResolved"] += 1
                    if b["type"]:
                        behavior_type_counts[b["type"]] += 1
                else:
                    summary["behaviorUnresolved"] += 1
                    unresolved_behavior_ids.add(b["code"])
            for c in conditions:
                if c["resolved"]:
                    summary["conditionResolved"] += 1
                    if c["type"]:
                        condition_type_counts[c["type"]] += 1
                else:
                    summary["conditionUnresolved"] += 1
                    if c.get("composite"):
                        for comp in c.get("components", []):
                            if not comp.get("resolved"):
                                unresolved_condition_ids.add(comp.get("code"))
                    else:
                        unresolved_condition_ids.add(c.get("code"))
        char_entry["skills"].append(item)
        summary["skillOccurrences"] += 1
    char_map.append(char_entry)
    summary["characters"] += 1

# --- effect type dispatch table from FightEnum + FightStepBuilder ---
fight_enum_text = (FIGHT_SRC / "modules__logic__fight__config__FightEnum.lua").read_text(encoding="utf-8")
step_builder_text = (FIGHT_SRC / "modules__logic__fight__system__flow__FightStepBuilder.lua").read_text(encoding="utf-8")


def extract_block(text: str, header: str) -> str:
    idx = text.find(header)
    if idx < 0:
        return ""
    start = text.find("{", idx)
    depth = 0
    in_string = None
    i = start
    while i < len(text):
        c = text[i]
        if in_string:
            if c == "\\":
                i += 2
                continue
            if c == in_string:
                in_string = None
        else:
            if c in "\"'":
                in_string = c
            elif c == "{":
                depth += 1
            elif c == "}":
                depth -= 1
                if depth == 0:
                    return text[start + 1 : i]
        i += 1
    return ""


effect_type_block = extract_block(fight_enum_text, "FightEnum.EffectType = {")
effect_types = {}
for name, value in re.findall(r"^\s*([A-Za-z_]\w*)\s*=\s*(\d+)\s*,", effect_type_block, re.M):
    effect_types[name] = int(value)

work_block = extract_block(step_builder_text, "FightStepBuilder.ActEffectWorkCls = {")
work_by_name = {}
for name, cls in re.findall(
    r"\[FightEnum\.EffectType\.([A-Za-z_]\w*)\]\s*=\s*([A-Za-z_]\w*)\s*,", work_block
):
    work_by_name[name] = cls

flow_block = extract_block(step_builder_text, "FightStepBuilder.EffectType2FlowOrWork = {")
flow_by_name = {}
for name, cls in re.findall(
    r"\[FightEnum\.EffectType\.([A-Za-z_]\w*)\]\s*=\s*([A-Za-z_]\w*)\s*,", flow_block
):
    flow_by_name[name] = cls

effect_type_records = []
for name, value in sorted(effect_types.items(), key=lambda kv: (kv[1], kv[0])):
    effect_type_records.append(
        {
            "name": name,
            "value": value,
            "workClass": work_by_name.get(name),
            "flowOrWorkClass": flow_by_name.get(name),
        }
    )
behavior_constants = re.findall(r"FightEnum\.Behavior_(\w+)\s*=\s*\"([^\"]+)\"", fight_enum_text)

save(
    "effect-type-dispatch.json",
    {
        "version": {"version_name": "4.2.0", "version_code": 190},
        "source": [
            "extracted/420-lua-src/modules__logic__fight__config__FightEnum.lua",
            "extracted/420-lua-src/modules__logic__fight__system__flow__FightStepBuilder.lua",
        ],
        "effectTypeCount": len(effect_types),
        "mappedWorkCount": len(work_by_name),
        "effectTypes": effect_type_records,
        "behaviorConstants": {name: value for name, value in behavior_constants},
        "note": "EffectType values and work-class mappings are read from client code. They describe client-side effect dispatch, not server damage/AP formulas.",
    },
)

# --- entry points (curated, with verified line anchors where marker exists) ---
ENTRYPOINTS = [
    ("modules/logic/fight/config/FightConfig.lua", "fight", "配置加载、skill_effect 回退重建、皮肤 timeline 与被动技能读取", "function FightConfig:getPassiveSkills"),
    ("modules/logic/fight/config/FightEnum.lua", "fight", "EffectType / BuffType / BuffFeature / Behavior 常量枚举", "FightEnum.EffectType = {"),
    ("modules/logic/fight/system/flow/FightStepBuilder.lua", "fight", "EffectType → FightWork / 容器 work 分派表", "FightStepBuilder.ActEffectWorkCls = {"),
    ("modules/logic/fight/system/flow/FightStepBuilder.lua", "fight", "构建战斗 step work 列表", "function FightStepBuilder.buildStepWorkList"),
    ("modules/logic/fight/entity/mgr/FightSkillMgr.lua", "fight", "实体技能 timeline 生命周期入口", "function FightSkillMgr:beforeTimeline"),
    ("modules/logic/fight/entity/mgr/FightSkillBehaviorMgr.lua", "fight", "技能 behavior 特效表现与特殊 work", "function FightSkillBehaviorMgr:_doSkillBehaviorEffect"),
    ("modules/logic/fight/entity/mgr/FightSkillBuffMgr.lua", "fight", "技能 buff 播放与叠层处理", "function FightSkillBuffMgr:playSkillBuff"),
    ("modules/logic/fight/entity/comp/FightSkillComp.lua", "fight", "实体技能播放 timeline 注册", "function FightSkillComp:playSkill"),
    ("modules/logic/fight/system/work/FightEffectBase.lua", "fight", "效果 work 基类与实时统计钩子", "function FightEffectBase:_dispatchRealTimeDamageStat"),
    ("modules/logic/fight/system/work/FightWorkOriginDamage.lua", "fight", "本源伤害 work", "function FightWorkOriginDamage:onStart"),
    ("modules/logic/fight/model/data/FightCalculateDataMgr.lua", "fight", "hurtInfo 消费、HP/护盾、playEffect 分支", "function FightCalculateDataMgr:processHurtInfo"),
    ("modules/logic/fight/model/data/FightActEffectData.lua", "fight", "协议 effect 数据，含 4.2 healInfo", "function FightActEffectData:onConstructor"),
    ("modules/logic/fight/model/data/FightHealInfoData.lua", "fight", "4.2 新增 healInfo 字段", "function FightHealInfoData:onConstructor"),
    ("modules/logic/fight/model/data/FightHurtInfoData.lua", "fight", "hurtInfo 归因字段读取", "function FightHurtInfoData:onConstructor"),
    ("modules/logic/fight/model/datahelper/FightCardDataHelper.lua", "fight", "出牌费用、合牌、预览计算", "function FightCardDataHelper.playActCost"),
    ("modules/logic/fight/model/datahelper/FightCardDataHelper.lua", "fight", "合牌规则与 NotCompose 限制", "function FightCardDataHelper.canCombineCard"),
    ("modules/logic/character/config/SkillConfig.lua", "character", "角色/技能配置聚合、被动与塑造替换", "function SkillConfig:getPassiveSKillsCoByExSkillLevel"),
    ("modules/logic/character/config/HeroConfig.lua", "character", "角色基础/属性/战斗 Tag 配置", "function HeroConfig:getHeroCO"),
    ("modules/logic/character/config/CharacterDataConfig.lua", "character", "角色资料/语音/怪物 HP 配置", "function CharacterDataConfig:getCharacterDataCO"),
    ("modules/logic/character/config/CharacterDestinyConfig.lua", "character", "狂想 facets/slots 配置", "function CharacterDestinyConfig:getDestinyFacetCo"),
    ("modules/logic/character/config/SkinConfig.lua", "character", "皮肤/Spine/Live2D 资源名", "function SkinConfig:getSkinCo"),
    ("modules/logic/character/model/HeroSkillModel.lua", "character", "技能描述标签解析与富文本", "function HeroSkillModel:getEffectTagIDsFromDescRecursion"),
    ("modules/logic/character/model/HeroModel.lua", "character", "角色列表/语音/换装模型", "function HeroModel:onGetHeroList"),
    ("modules/logic/character/model/CharacterModel.lua", "character", "角色列表与排序模型", "function CharacterModel:setHeroList"),
    ("modules/logic/character/model/HeroMo.lua", "character", "角色实例/属性/技能状态", "function HeroMo:ctor"),
    ("modules/logic/character/controller/CharacterController.lua", "character", "角色界面与升级操作控制", "function CharacterController:"),
    ("modules/logic/character/model/qte/HeroQTEMO.lua", "character", "QTE 角色数据", "function HeroQTEMO:"),
    ("modules/common/others/SkillHelper.lua", "helper", "技能描述/标签通用解析", "function SkillHelper."),
]


def find_marker_line(path: pathlib.Path, marker: str):
    if not path.exists() or not marker:
        return None
    for i, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if marker in line:
            return i
    return None


entrypoint_records = []
for module, category, role, marker in ENTRYPOINTS:
    rel = module.replace("/", "__")
    if not rel.endswith(".lua"):
        rel += ".lua"
    if category == "character" or category == "helper":
        path = CHAR_SRC / rel
    else:
        path = FIGHT_SRC / rel
    if path.exists():
        line = find_marker_line(path, marker)
    else:
        line = None
    entrypoint_records.append(
        {
            "module": module,
            "category": category,
            "role": role,
            "marker": marker,
            "sourcePath": str(path.relative_to(ROOT)).replace("\\", "/") if path.exists() else None,
            "line": line,
            "available": path.exists(),
        }
    )
save(
    "entrypoints.json",
    {
        "version": {"version_name": "4.2.0", "version_code": 190},
        "note": "Curated entry points with marker line numbers. Line numbers are decompiled-text lines, not original source lines.",
        "entrypoints": entrypoint_records,
    },
)

# --- manifest stats ---
fight_manifest = json.loads((FIGHT_SRC / "manifest.json").read_text(encoding="utf-8"))
char_manifest = json.loads((CHAR_SRC / "manifest.json").read_text(encoding="utf-8"))

character_categories = Counter()
for item in char_manifest.get("modules", []):
    if item.get("category") == "character_logic":
        parts = item["name"].split("/")
        character_categories[parts[2] if len(parts) > 2 else "root"] += 1

code_inventory = {
    "version": {"version_name": "4.2.0", "version_code": 190},
    "snapshot": "original/20261229-091723",
    "fightModules": len(fight_manifest.get("modules", [])),
    "fightModuleErrors": sum(1 for x in fight_manifest.get("modules", []) if x.get("error")),
    "characterLogicModules": len(char_manifest.get("modules", [])),
    "characterLogicBySubdir": dict(character_categories),
    "characterSrcModuleCount": char_manifest.get("module_count"),
    "characterSrcCategories": char_manifest.get("categories"),
    "characterSrcErrors": char_manifest.get("error_count"),
    "note": "4.2.0 character logic (204 modules) and all config schemas were decompiled in this pass; 4.2.0 fight modules were previously decompiled in extracted/420-lua-src.",
}

summary_doc = {
    "version": {"version_name": "4.2.0", "version_code": 190},
    "generatedAt": datetime.datetime.now().isoformat(timespec="seconds"),
    "snapshot": "original/20261229-091723",
    "codeInventory": code_inventory,
    "skillMapping": {
        "characters": summary["characters"],
        "skillOccurrences": summary["skillOccurrences"],
        "uniqueSkillIds": len({s["skillId"] for c in char_map for s in c["skills"]}),
        "uniqueEffectIds": len({s.get("skillEffect") for c in char_map for s in c["skills"] if s.get("skillEffect")}),
        "effectsResolved": summary["effectsResolved"],
        "effectsMissing": summary["effectsMissing"],
        "behaviorLegendRows": len(behavior_legend),
        "conditionLegendRows": len(condition_legend),
        "behaviorOccurrences": summary["behaviorOccurrences"],
        "behaviorResolved": summary["behaviorResolved"],
        "behaviorUnresolved": summary["behaviorUnresolved"],
        "conditionOccurrences": summary["conditionOccurrences"],
        "conditionResolved": summary["conditionResolved"],
        "conditionUnresolved": summary["conditionUnresolved"],
        "unresolvedBehaviorIds": sorted(x for x in unresolved_behavior_ids if x is not None),
        "unresolvedConditionIds": sorted(x for x in unresolved_condition_ids if x is not None)[:100],
        "topBehaviorTypes": behavior_type_counts.most_common(40),
        "topConditionTypes": condition_type_counts.most_common(30),
        "effectTypeCount": len(effect_types),
        "effectWorkMappings": len(work_by_name),
        "entrypoints": len(entrypoint_records),
        "entrypointsAvailable": sum(1 for e in entrypoint_records if e["available"]),
    },
    "sources": {
        "fightCode": "extracted/420-lua-src/",
        "characterCode": "extracted/420-character-lua-src/",
        "skillConfig": "extracted/420-configs/tables/skill_config_selected.json",
        "skillEffectConfig": "extracted/420-configs/tables/skill_effect_config_selected.json",
        "behaviorConfig": "extracted/420-configs-lua/configs__skill_behavior_config.lua",
        "conditionConfig": "extracted/420-configs-lua/configs__skill_behavior_condition_config.lua",
        "characterInterfaces": "database/characters/4.2.0-190/",
    },
    "outputs": {
        "characterSkillCodeMap": "character-skill-code-map.json",
        "behaviorLegend": "behavior-legend.json",
        "conditionLegend": "condition-legend.json",
        "effectTypeDispatch": "effect-type-dispatch.json",
        "entrypoints": "entrypoints.json",
        "codeInventory": "code-inventory.json",
        "README": "README.md",
    },
    "sourceHashes": {
        "fightManifest": sha256(FIGHT_SRC / "manifest.json"),
        "characterManifest": sha256(CHAR_SRC / "manifest.json"),
        "skillConfigSelected": sha256(CONFIG_TABLES / "skill_config_selected.json"),
        "skillEffectConfigSelected": sha256(CONFIG_TABLES / "skill_effect_config_selected.json"),
    },
}

save("character-skill-code-map.json", {
    "version": summary_doc["version"],
    "snapshot": summary_doc["snapshot"],
    "note": "All 145 playable character interface skill occurrences mapped to skill_effect rows, behavior codes/types and condition codes/types. Behavior type names come from 4.2.0 behavior config; client runtime still dispatches on EffectType and server-provided actEffect fields.",
    "characters": char_map,
})
save("code-inventory.json", code_inventory)
save("index.json", summary_doc)
print(json.dumps(summary_doc["skillMapping"], ensure_ascii=False, indent=2))
