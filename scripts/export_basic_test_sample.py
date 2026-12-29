"""Export a traceable static enemy/stage sample for client smoke tests.

Scope: decrypt and read 4.1.0 static config tables only. No fight logic,
skill-effect interpretation, or runtime behavior is evaluated here.
"""
from __future__ import annotations

import datetime
import hashlib
import json
import pathlib
import re
import zipfile
from collections import OrderedDict

from Crypto.Cipher import AES

ROOT = pathlib.Path(__file__).resolve().parents[1]
SNAPSHOT = ROOT / "original" / "20261228-214032"
OUT = ROOT / "outputs" / "basic-test" / "enemy-180201_stage-10805"
REPORT = ROOT / "reports" / "basic-test-sample.json"
SCHEMA_ZIP = ROOT / "outputs" / "37" / "client-battle-and-schema-source.zip"
OLD_CONFIG_SOURCES = ROOT / "outputs" / "37" / "config-table-sources.json"

KEY = b"@_#*&Reverse2806                "
IV = b"!_#@2022_Skyfly)"

EXPECTED_VERSION_NAME = "4.1.0"
EXPECTED_VERSION_CODE = 180
EXPECTED_TABLE_COUNT = 2008

ENEMY_ID = 180201
SKIN_ID = 640123
TEMPLATE_ID = 180201
TEMPLATE_EASY_ID = 1080201
SKILL_TEMPLATE_ID = 2220003
GROUP_ID = 180201
STAGE_ID = 10805
BATTLE_ID = 1802
CHAPTER_ID = 108
SCENE_ID = 254
SCENE_LEVEL_ID = 25401

SCHEMA_MEMBERS = {
    "json_chapter": "modules/configs/excel2json/lua_chapter.lua",
    "json_episode": "modules/configs/excel2json/lua_episode.lua",
    "json_battle": "modules/configs/excel2json/lua_battle.lua",
    "json_monster_group": "modules/configs/excel2json/lua_monster_group.lua",
    "json_monster": "modules/configs/excel2json/lua_monster.lua",
    "json_monster_template": "modules/configs/excel2json/lua_monster_template.lua",
    "json_monster_skin": "modules/configs/excel2json/lua_monster_skin.lua",
    "json_monster_skill_template": "modules/configs/excel2json/lua_monster_skill_template.lua",
    "json_skill": "modules/configs/excel2json/lua_skill.lua",
    "json_scene": "modules/configs/excel2json/lua_scene.lua",
    "json_scene_level": "modules/configs/excel2json/lua_scene_level.lua",
    "json_reward": "modules/configs/excel2json/lua_reward.lua",
}


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: pathlib.Path) -> str:
    return sha256_bytes(path.read_bytes())


def rel(path: pathlib.Path) -> str:
    return path.relative_to(ROOT).as_posix()


def save_json(path: pathlib.Path, value) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(
        json.dumps(value, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )


def decrypt_configs():
    tables = {}
    sources = {}
    for path in sorted((SNAPSHOT / "configs").glob("datacfg_*.dat")):
        raw = path.read_bytes()
        plain = AES.new(KEY, AES.MODE_CBC, IV).decrypt(raw[48:]).rstrip(
            bytes(range(17))
        )
        obj = json.loads(plain)
        source = {
            "path": rel(path),
            "size": len(raw),
            "sha256": sha256_bytes(raw),
        }
        for table, encoded in obj.items():
            tables[table] = json.loads(encoded)
            sources[table] = source
    return tables, sources


def package_info():
    text = (SNAPSHOT / "package.txt").read_text(encoding="utf-8")
    package_match = re.search(r"Package \[([^\]]+)\]", text)
    version_match = re.search(r"versionName=([^\s]+)", text)
    code_match = re.search(r"versionCode=(\d+)", text)
    if not (package_match and version_match and code_match):
        raise ValueError("Could not parse package identity from package.txt")
    info = {
        "package": package_match.group(1),
        "version_name": version_match.group(1),
        "version_code": int(code_match.group(1)),
    }
    if (
        info["version_name"] != EXPECTED_VERSION_NAME
        or info["version_code"] != EXPECTED_VERSION_CODE
    ):
        raise ValueError(f"Unexpected client version: {info}")
    return info


def load_schemas(tables):
    schemas = {}
    archive_sha = sha256_file(SCHEMA_ZIP)
    with zipfile.ZipFile(SCHEMA_ZIP) as archive:
        for table, member in SCHEMA_MEMBERS.items():
            if table not in tables:
                raise ValueError(f"Missing table in current snapshot: {table}")
            member_bytes = archive.read(member)
            text = member_bytes.decode("utf-8")
            match = re.search(r"local fields = \{(.*?)\n\}", text, re.S)
            if not match:
                raise ValueError(f"Could not find fields map in {member}")
            fields = {
                name: int(index)
                for name, index in re.findall(
                    r"^\s*(\w+)\s*=\s*(\d+),?\s*$", match.group(1), re.M
                )
            }
            if not fields or sorted(fields.values()) != list(
                range(1, max(fields.values()) + 1)
            ):
                raise ValueError(f"Non-contiguous schema fields in {member}")
            value = tables[table]
            if not (
                isinstance(value, list)
                and len(value) == 2
                and isinstance(value[0], str)
                and isinstance(value[1], list)
            ):
                raise ValueError(f"Unexpected table shape for required table: {table}")
            rows = value[1]
            widths = sorted({len(row) for row in rows})
            expected_width = max(fields.values())
            if widths != [expected_width]:
                raise ValueError(
                    f"Width mismatch for {table}: table={widths}, schema={expected_width}"
                )
            ids = [row[0] for row in rows]
            if len(ids) != len(set(ids)):
                raise ValueError(f"Duplicate primary key in {table}")
            schemas[table] = {
                "fields_one_based": OrderedDict(
                    sorted(fields.items(), key=lambda item: item[1])
                ),
                "schema_member": member,
                "schema_sha256": sha256_bytes(member_bytes),
                "schema_width": expected_width,
                "table_widths": widths,
                "row_count": len(rows),
                "table_source": None,
            }
    return schemas, archive_sha


def ids_from_hash_text(value):
    parts = [part.strip() for part in str(value).split("#") if part.strip()]
    if any(not part.isdigit() for part in parts):
        raise ValueError(f"Non-numeric token in ID list: {value!r}")
    return [int(part) for part in parts]


def parse_active_skill_groups(value):
    groups = []
    for chunk in str(value).split("|"):
        chunk = chunk.strip()
        if not chunk:
            continue
        tokens = ids_from_hash_text(chunk)
        if not tokens:
            continue
        groups.append({"group": tokens[0], "skill_ids": tokens[1:]})
    return groups


def main() -> None:
    info = package_info()
    tables, table_sources = decrypt_configs()
    if len(tables) != EXPECTED_TABLE_COUNT:
        raise ValueError(f"Unexpected table count: {len(tables)}")
    schemas, schema_archive_sha = load_schemas(tables)

    # The archived schema definitions were produced from the 4.0.0/170 config set.
    # All five current 4.1.0 datacfg files have identical SHA-256 values, so the
    # field names are tied to byte-identical table payloads.
    old_rows = json.loads(OLD_CONFIG_SOURCES.read_text(encoding="utf-8"))
    old_hashes = {item["source"]: item["source_sha256"] for item in old_rows}
    config_hash_checks = []
    for path in sorted((SNAPSHOT / "configs").glob("datacfg_*.dat")):
        current = sha256_file(path)
        matched = old_hashes.get(path.name) == current
        config_hash_checks.append(
            {"file": path.name, "sha256": current, "matches_4_0_0_archive": matched}
        )
        if not matched:
            raise ValueError(f"Config differs from schema-source baseline: {path.name}")

    sources_used = {
        table: table_sources[table] for table in sorted(SCHEMA_MEMBERS, key=lambda x: x)
    }
    for table, schema in schemas.items():
        schema["table_source"] = sources_used[table]

    positions = {}
    indexes = {}
    for table in SCHEMA_MEMBERS:
        rows = tables[table][1]
        positions[table] = {
            row[0]: (position, row) for position, row in enumerate(rows, start=1)
        }
        indexes[table] = {row[0]: row for row in rows}

    def named(table, row):
        fields = schemas[table]["fields_one_based"]
        return {name: row[index - 1] for name, index in fields.items()}

    records = []
    record_map = {}

    def collect(table, key, role):
        if key not in positions[table]:
            raise ValueError(f"Missing referenced record: {table}[{key}]")
        position, row = positions[table][key]
        values = named(table, row)
        identity = (table, key)
        if identity not in record_map:
            row_json = json.dumps(row, ensure_ascii=False, separators=(",", ":"))
            record = {
                "table": table,
                "primary_key": key,
                "row_position_one_based": position,
                "roles": [role],
                "source": sources_used[table],
                "schema_member": schemas[table]["schema_member"],
                "schema_sha256": schemas[table]["schema_sha256"],
                "raw_row_sha256": sha256_bytes(row_json.encode("utf-8")),
                "values": values,
                "raw": row,
            }
            records.append(record)
            record_map[identity] = record
        else:
            record = record_map[identity]
            if role not in record["roles"]:
                record["roles"].append(role)
        return record["values"]

    chapter = collect("json_chapter", CHAPTER_ID, "stage.chapter")
    episode = collect("json_episode", STAGE_ID, "stage.episode")
    battle = collect("json_battle", BATTLE_ID, "stage.battle")
    group = collect("json_monster_group", GROUP_ID, "stage.monster_group")
    monster = collect("json_monster", ENEMY_ID, "enemy.monster")
    template_base = collect(
        "json_monster_template", TEMPLATE_ID, "enemy.template"
    )
    template_easy = collect(
        "json_monster_template", TEMPLATE_EASY_ID, "enemy.template_easy"
    )
    skin = collect("json_monster_skin", SKIN_ID, "enemy.skin")
    skill_template = collect(
        "json_monster_skill_template", SKILL_TEMPLATE_ID, "enemy.skill_template"
    )
    scene = collect("json_scene", SCENE_ID, "stage.scene")
    scene_level = collect("json_scene_level", SCENE_LEVEL_ID, "stage.scene_level")

    assert chapter["name"] == "忧郁的热带"
    assert chapter["name_En"] == "Tristes Tropiques"
    assert episode["chapterId"] == CHAPTER_ID
    assert episode["battleId"] == BATTLE_ID
    assert episode["firstBattleId"] == 0
    assert episode["name"] == "地狱之船"
    assert episode["name_En"] == "Waterway to Hell"
    assert ids_from_hash_text(battle["monsterGroupIds"]) == [GROUP_ID]
    assert ids_from_hash_text(battle["sceneIds"]) == [SCENE_ID]
    assert battle["monsterMax"] == 3
    assert battle["bossHpType"] == ""
    assert battle["additionRule"] == ""
    assert battle["hiddenRule"] == ""
    assert group["bossId"] == ""
    assert group["spMonster"] == ""
    assert group["spSupporter"] == ""
    assert group["sp2Monster"] == ""
    assert group["sp2Supporter"] == ""
    assert group["appearMonsterId"] == 0
    assert group["appearTimeline"] == ""
    assert group["appearCameraPos"] == ""
    formation_ids = ids_from_hash_text(group["monster"])
    assert formation_ids == [ENEMY_ID] * 5
    assert monster["skinId"] == SKIN_ID
    assert monster["template"] == TEMPLATE_ID
    assert monster["templateEasy"] == TEMPLATE_EASY_ID
    assert monster["skillTemplate"] == SKILL_TEMPLATE_ID
    assert skin["name"] == "河盗"
    assert skill_template["name"] == "河岸暴徒"
    assert scene["levels"] == [SCENE_LEVEL_ID]
    assert scene_level["sceneId"] == SCENE_ID

    passive_ids = ids_from_hash_text(skill_template["passiveSkill"])
    active_groups = parse_active_skill_groups(skill_template["activeSkill"])
    unique_ids = ids_from_hash_text(skill_template["uniqueSkill"])
    active_ids = [sid for group_entry in active_groups for sid in group_entry["skill_ids"]]
    all_skill_ids = passive_ids + active_ids + unique_ids
    assert len(all_skill_ids) == len(set(all_skill_ids)) == 6

    skill_roles = {}
    for sid in passive_ids:
        skill_roles.setdefault(sid, []).append("passive")
    for group_entry in active_groups:
        for sid in group_entry["skill_ids"]:
            skill_roles.setdefault(sid, []).append(
                f"active_group_{group_entry['group']}"
            )
    for sid in unique_ids:
        skill_roles.setdefault(sid, []).append("unique")

    resolved_skills = []
    skill_records = {}
    for sid in all_skill_ids:
        record = collect("json_skill", sid, "enemy.skill")
        skill_records[sid] = record
        resolved_skills.append(
            {"id": sid, "roles": skill_roles[sid], "record": record}
        )
        assert record["skillEffect"] == sid

    reward_candidates = []
    for field in ("bonus", "reward"):
        reward_id = episode[field]
        if reward_id in positions["json_reward"]:
            reward_record = collect(
                "json_reward", reward_id, f"stage.episode.{field}"
            )
            reward_candidates.append(
                {
                    "episode_field": field,
                    "reward_id": reward_id,
                    "relation": "exact key exists in json_reward; semantics not runtime-verified",
                    "record": reward_record,
                }
            )
        else:
            raise ValueError(f"Episode {field}={reward_id} missing from json_reward")
    advanced_bonus_id = episode["advancedBonus"]
    advanced_bonus_resolved = advanced_bonus_id in positions["json_reward"]

    linked_episodes = []
    for field in ("preEpisode", "chainEpisode"):
        linked_id = episode[field]
        if not linked_id:
            continue
        exists = linked_id in positions["json_episode"]
        summary = {"field": field, "id": linked_id, "exists_in_json_episode": exists}
        if exists:
            linked = named("json_episode", indexes["json_episode"][linked_id])
            summary.update(
                {
                    "name": linked["name"],
                    "name_En": linked["name_En"],
                    "type": linked["type"],
                    "battleId": linked["battleId"],
                }
            )
        linked_episodes.append(summary)

    warnings = [
        "battle.monsterMax=3 while monster_group.monster contains five 180201 entries; wave/spawn semantics are not interpreted.",
        "monster.passiveSkillCount=9 while monster_skill_template explicitly lists six skill IDs (1 passive, 4 active, 1 unique); the remaining count mapping is not inferred.",
        f"episode.advancedBonus={advanced_bonus_id} is present in json_episode but was not found in json_reward; it was not expanded.",
        "json_skill.skillEffect IDs are retained as raw references and not expanded into json_skill_effect; effect/runtime semantics are out of scope.",
        "No enemy/stage artwork bundle is included; only static asset identifier strings from config are present.",
    ]

    source_info = {
        "project": "Reverse1999-Research",
        "package": info["package"],
        "client_version": f"{info['version_name']} / {info['version_code']}",
        "version_name": info["version_name"],
        "version_code": info["version_code"],
        "snapshot": rel(SNAPSHOT),
        "snapshot_manifest": rel(SNAPSHOT / "manifest.json"),
        "snapshot_manifest_sha256": sha256_file(SNAPSHOT / "manifest.json"),
        "package_info": rel(SNAPSHOT / "package.txt"),
        "package_info_sha256": sha256_file(SNAPSHOT / "package.txt"),
        "evidence_class": "client_config_static",
        "runtime_verification": "not_tested",
    }

    selection = {
        "enemy_id": ENEMY_ID,
        "enemy_name": skin["name"],
        "stage_episode_id": STAGE_ID,
        "stage_name": episode["name"],
        "chapter_id": CHAPTER_ID,
        "battle_id": BATTLE_ID,
        "monster_group_id": GROUP_ID,
        "scene_id": SCENE_ID,
        "scene_level_id": SCENE_LEVEL_ID,
    }

    enemy_bundle = {
        "schema_version": "re1999.static-sample.v1",
        "kind": "enemy",
        "source": source_info,
        "selection": {
            "monster_id": ENEMY_ID,
            "monster_name": skin["name"],
        },
        "identity": {
            "display_name": skin["name"],
            "display_name_en": skin["nameEng"],
            "skill_template_name": skill_template["name"],
            "skill_template_name_en": skill_template["nameEng"],
            "level": monster["level"],
            "level_easy": monster["levelEasy"],
            "monster_id": ENEMY_ID,
            "skin_id": SKIN_ID,
            "template_id": TEMPLATE_ID,
            "template_easy_id": TEMPLATE_EASY_ID,
            "skill_template_id": SKILL_TEMPLATE_ID,
            "spine": skin["spine"],
            "head_icon": skin["headIcon"],
            "rectangle_icon": skin["retangleIcon"],
        },
        "skill_reference_groups": {
            "passive_skill_ids": passive_ids,
            "active_skill_groups": active_groups,
            "unique_skill_ids": unique_ids,
        },
        "records": {
            "json_monster": monster,
            "json_monster_skin": skin,
            "json_monster_template": template_base,
            "json_monster_template_easy": template_easy,
            "json_monster_skill_template": skill_template,
            "json_skill": resolved_skills,
        },
        "notes": warnings,
    }

    stage_bundle = {
        "schema_version": "re1999.static-sample.v1",
        "kind": "stage",
        "source": source_info,
        "selection": selection,
        "identity": {
            "chapter_id": CHAPTER_ID,
            "chapter_name": chapter["name"],
            "chapter_name_en": chapter["name_En"],
            "chapter_index": chapter["chapterIndex"],
            "episode_id": STAGE_ID,
            "episode_name": episode["name"],
            "episode_name_en": episode["name_En"],
            "episode_description": episode["desc"],
            "battle_id": BATTLE_ID,
            "monster_group_id": GROUP_ID,
            "scene_id": SCENE_ID,
            "scene_name": scene["name"],
            "scene_name_en": scene["nameen"],
            "scene_level_ids": scene["levels"],
            "formation_monster_ids": formation_ids,
            "enemy_name": skin["name"],
        },
        "formation": {
            "slot_count": len(formation_ids),
            "slots": [
                {"slot": index, "monster_id": monster_id}
                for index, monster_id in enumerate(formation_ids, start=1)
            ],
            "battle_monster_max": battle["monsterMax"],
            "enemy_bundle": "enemy.json",
        },
        "records": {
            "json_chapter": chapter,
            "json_episode": episode,
            "json_battle": battle,
            "json_monster_group": group,
            "json_scene": scene,
            "json_scene_level": scene_level,
            "json_reward_candidates": reward_candidates,
        },
        "linked_episode_summaries": linked_episodes,
        "notes": warnings,
    }

    sample_bundle = {
        "schema_version": "re1999.static-sample.v1",
        "source": source_info,
        "selection": selection,
        "files": {
            "enemy": "enemy.json",
            "stage": "stage.json",
            "records": "records.json",
            "schemas": "schemas.json",
            "manifest": "manifest.json",
        },
        "enemy": enemy_bundle,
        "stage": stage_bundle,
        "notes": warnings,
    }

    records_document = {
        "schema_version": "re1999.static-sample.records.v1",
        "source": source_info,
        "record_count": len(records),
        "records": sorted(records, key=lambda item: (item["table"], item["primary_key"])),
    }

    schemas_document = {
        "schema_version": "re1999.static-sample.schemas.v1",
        "source": source_info,
        "schema_archive": {
            "path": rel(SCHEMA_ZIP),
            "sha256": schema_archive_sha,
            "baseline_version": "4.0.0 / 170 (decompiled client schema archive)",
            "compatibility_check": "all five 4.1.0 datacfg files match the archived 4.0.0 config SHA-256 values",
        },
        "tables": {
            table: {
                "fields_one_based": schema["fields_one_based"],
                "schema_member": schema["schema_member"],
                "schema_sha256": schema["schema_sha256"],
                "schema_width": schema["schema_width"],
                "validated_table_widths": schema["table_widths"],
                "row_count": schema["row_count"],
                "table_source": schema["table_source"],
            }
            for table, schema in schemas.items()
        },
    }

    validation_checks = {
        "decrypted_table_count": len(tables),
        "required_table_count": len(SCHEMA_MEMBERS),
        "schema_widths_match_4_1_0_rows": True,
        "required_table_primary_keys_unique": True,
        "all_five_config_hashes_match_4_0_0_schema_baseline": True,
        "episode_to_battle": episode["battleId"] == BATTLE_ID,
        "battle_to_monster_group": ids_from_hash_text(battle["monsterGroupIds"])
        == [GROUP_ID],
        "battle_to_scene": ids_from_hash_text(battle["sceneIds"]) == [SCENE_ID],
        "group_has_no_boss_or_support_refs": group["bossId"] == ""
        and group["spMonster"] == ""
        and group["spSupporter"] == ""
        and group["sp2Monster"] == ""
        and group["sp2Supporter"] == "",
        "formation_slots": len(formation_ids),
        "formation_all_same_monster": formation_ids == [ENEMY_ID] * 5,
        "enemy_skin_name": skin["name"],
        "enemy_template_refs_resolved": True,
        "enemy_skill_template_ref_resolved": True,
        "explicit_skill_ids_resolved": len(resolved_skills),
        "scene_level_ref_resolved": scene_level["sceneId"] == SCENE_ID,
        "chapter_ref_resolved": episode["chapterId"] == CHAPTER_ID,
        "reward_rows_resolved_for_bonus_and_reward": len(reward_candidates),
        "advanced_bonus_resolved_in_json_reward": advanced_bonus_resolved,
    }

    validation = {
        "all_ok": True,
        "checks": validation_checks,
        "warnings": warnings,
        "config_hash_checks": config_hash_checks,
    }

    # Write the stable data files first.
    save_json(OUT / "enemy.json", enemy_bundle)
    save_json(OUT / "stage.json", stage_bundle)
    save_json(OUT / "sample.json", sample_bundle)
    save_json(OUT / "records.json", records_document)
    save_json(OUT / "schemas.json", schemas_document)

    readme = f"""# 基础测试静态样本：河盗（{ENEMY_ID}）与关卡 {STAGE_ID}「{episode['name']}」

本目录是原版客户端静态配置样本，供后续客户端基础加载测试使用。它只包含配置表解密结果与字段还原，不包含战斗逻辑、技能效果解释或运行时规则结论。

## 来源与范围

- 客户端：`{info['package']}`，Android `{info['version_name']} / {info['version_code']}`。
- 原始快照：`{rel(SNAPSHOT)}`。
- 数据来源：该快照的 5 份 `configs/datacfg_*.dat`，共解密出 {len(tables)} 张表；本样本使用其中 {len(SCHEMA_MEMBERS)} 张表的指定记录。
- 字段定义：从 `{rel(SCHEMA_ZIP)}` 的 4.0.0 反编译字段定义还原；当前 5 份 datacfg 与 4.0.0 归档逐文件 SHA-256 相同，且本样本涉及表的当前行宽与字段定义完全一致。
- 验证状态：**客户端静态配置已核对；未做游戏内实战验证；未分析战斗执行逻辑。**

## 选取结果

- **普通敌人**：`json_monster[{ENEMY_ID}]`，皮肤名称“{skin['name']}”，技能模板“{skill_template['name']}”。
  - 皮肤：`json_monster_skin[{SKIN_ID}]`，Spine 标识 `{skin['spine']}`。
  - 普通模板：`json_monster_template[{TEMPLATE_ID}]`；Easy 模板：`json_monster_template[{TEMPLATE_EASY_ID}]`。
  - 技能模板：`json_monster_skill_template[{SKILL_TEMPLATE_ID}]`，静态解析出 {len(all_skill_ids)} 个技能 ID；对应 `json_skill` 行全部存在。
- **关卡**：`json_episode[{STAGE_ID}]`「{episode['name']}」/“{episode['name_En']}”，章节 `json_chapter[{CHAPTER_ID}]`「{chapter['name']}」。
  - 战斗配置：`json_battle[{BATTLE_ID}]`。
  - 怪物组：`json_monster_group[{GROUP_ID}]`，`monster` 为 5 个相同的 `{ENEMY_ID}`，`bossId` 为空，且无支援/替补/额外出现引用。
  - 场景：`json_scene[{SCENE_ID}]`「{scene['name']}」→ `json_scene_level[{SCENE_LEVEL_ID}]`。

## 静态引用链

```text
json_chapter[{CHAPTER_ID}]  ({chapter['name']})
└─ json_episode[{STAGE_ID}]  ({episode['name']})
   ├─ battleId ─────────────→ json_battle[{BATTLE_ID}]
   │                           ├─ monsterGroupIds → json_monster_group[{GROUP_ID}]
   │                           │                      └─ monster → 180201 × 5
   │                           │                         └─ json_monster[180201]
   │                           │                            ├─ template → json_monster_template[180201]
   │                           │                            ├─ templateEasy → json_monster_template[1080201]
   │                           │                            ├─ skinId → json_monster_skin[640123]
   │                           │                            └─ skillTemplate → json_monster_skill_template[2220003]
   │                           │                                                        └─ 6 × json_skill
   │                           └─ sceneIds → json_scene[254] → levels → json_scene_level[25401]
   ├─ bonus / reward ───────→ json_reward[1080201] / json_reward[1080202]
   └─ preEpisode / chainEpisode → 10804 / 805（仅记录存在与摘要，不展开）
```

## 文件

- `enemy.json`：敌人静态包，包含怪物、皮肤、普通/Easy 模板、技能模板与 6 条技能静态记录。
- `stage.json`：关卡静态包，包含章节、关卡、战斗、怪物组、场景、场景层及可选奖励候选记录。
- `sample.json`：上述敌人与关卡的合并包，便于客户端一次加载。
- `records.json`：本样本收集的全部表记录，保留命名字段、原始数组、行位置、来源与哈希。
- `schemas.json`：本样本涉及的字段定义（字段名 → 1-based 列号）及来源。
- `manifest.json`：版本、来源文件哈希、校验结果、未决项与输出文件哈希清单。

## 校验与未决项

- 全部 {len(SCHEMA_MEMBERS)} 张引用表在 4.1.0 快照行宽与字段定义一致，主键无重复。
- 关卡 → 战斗 → 怪物组 → 敌人/皮肤/模板/技能 → 场景/场景层的主要静态引用全部命中。
- `battle.monsterMax={battle['monsterMax']}`，而怪物组列表有 5 个 `180201`：波次、出场数量与同时在场规则不在本样本解释范围内。
- `json_monster.passiveSkillCount={monster['passiveSkillCount']}`，但技能模板明确列出的技能 ID 共 6 个：不根据计数推导额外技能。
- `episode.advancedBonus={advanced_bonus_id}` 在 `json_reward` 中没有同主键记录，保留原值，不展开。
- `json_skill.skillEffect` 仅保留 ID；未展开 `json_skill_effect`，因为技能效果与结算逻辑不属于静态数据范围。
- 未拉取或渲染敌人/关卡美术资源；Skin、Spine、场景和音频字段仅为配置中的静态标识字符串。

## 复现

项目根目录执行：

```powershell
.venv\\Scripts\\python.exe scripts\\export_basic_test_sample.py
```

脚本输出本目录和 `reports/basic-test-sample.json`；不会修改 `original/`。
"""
    (OUT / "README.md").write_text(readme, encoding="utf-8")

    files = []
    for path in sorted(OUT.rglob("*")):
        if path.is_file() and path.name != "manifest.json":
            files.append(
                {
                    "path": path.relative_to(OUT).as_posix(),
                    "size": path.stat().st_size,
                    "sha256": sha256_file(path),
                }
            )

    manifest = {
        "schema_version": "re1999.static-sample.manifest.v1",
        "generated_at_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
        "generator_script": {
            "path": rel(pathlib.Path(__file__)),
            "sha256": sha256_file(pathlib.Path(__file__)),
        },
        "source": source_info,
        "selection": selection,
        "source_configs": [
            {
                "path": rel(path),
                "size": path.stat().st_size,
                "sha256": sha256_file(path),
            }
            for path in sorted((SNAPSHOT / "configs").glob("datacfg_*.dat"))
        ],
        "schema_archive": {
            "path": rel(SCHEMA_ZIP),
            "sha256": schema_archive_sha,
        },
        "record_count": len(records),
        "validation": validation,
        "files": files,
    }
    save_json(OUT / "manifest.json", manifest)

    report = {
        "stage": "basic-test-static-sample",
        "output_dir": rel(OUT),
        "manifest": rel(OUT / "manifest.json"),
        "manifest_sha256": sha256_file(OUT / "manifest.json"),
        "source": source_info,
        "selection": selection,
        "record_count": len(records),
        "records_by_table": {
            table: sum(1 for record in records if record["table"] == table)
            for table in sorted({record["table"] for record in records})
        },
        "validation": validation,
        "created_files": [entry["path"] for entry in files],
    }
    save_json(REPORT, report)
    print(
        json.dumps(
            {
                "ok": True,
                "output": rel(OUT),
                "report": rel(REPORT),
                "records": len(records),
                "enemy": enemy_bundle["identity"],
                "stage": stage_bundle["identity"],
                "warnings": warnings,
            },
            ensure_ascii=False,
            indent=2,
        )
    )


if __name__ == "__main__":
    main()
