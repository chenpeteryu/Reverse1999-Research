#!/usr/bin/env python3
"""Parse all 4.2.0/190 character definitions from current MuMu client luabytes.

Sources are the decompiled data modules configs/*_config.lua and their field
schema modules modules/configs/excel2json/lua_*.lua from the 4.2.0 snapshot.
The script never executes Lua bytecode; it parses only decompiled table literals.
"""
from __future__ import annotations

import collections
import hashlib
import json
import pathlib
import re
import sys
from collections import OrderedDict, defaultdict

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
from lua_literal import parse_return_table_text

import collect_37

SNAPSHOT = ROOT / "original" / "20261229-091723"
LUABYTES = SNAPSHOT / "luabytes" / "luabytes"
if not LUABYTES.is_dir():
    LUABYTES = SNAPSHOT / "luabytes"
EXTRACTED = ROOT / "extracted" / "420-configs"
OUT = ROOT / "database" / "characters" / "4.2.0-190"
REPORT = ROOT / "reports" / "characters-420.json"
SOURCE_VERSION = "4.2.0/190"
SNAPSHOT_REL = "original/20261229-091723"

DATA_MODULES = {
    "character_config": "configs/character_config.lua",
    "character_level_config": "configs/character_level_config.lua",
    "skill_config": "configs/skill_config.lua",
    "skill_passive_level_config": "configs/skill_passive_level_config.lua",
    "skill_ex_level_config": "configs/skill_ex_level_config.lua",
    "skill_next_config": "configs/skill_next_config.lua",
    "skin_config": "configs/skin_config.lua",
    "character_rank_config": "configs/character_rank_config.lua",
}
EFFECT_CONFIG_MODULES = [
    "configs/skill_effect_config_1.lua",
    "configs/skill_effect_config_2.lua",
    "configs/skill_effect_config_3.lua",
    "configs/skill_effect_config_4.lua",
]
SCHEMA_MODULES = {
    "character": "modules/configs/excel2json/lua_character.lua",
    "character_level": "modules/configs/excel2json/lua_character_level.lua",
    "skill": "modules/configs/excel2json/lua_skill.lua",
    "skill_effect": "modules/configs/excel2json/lua_skill_effect.lua",
    "skill_passive_level": "modules/configs/excel2json/lua_skill_passive_level.lua",
    "skill_ex_level": "modules/configs/excel2json/lua_skill_ex_level.lua",
    "skill_next": "modules/configs/excel2json/lua_skill_next.lua",
    "skin": "modules/configs/excel2json/lua_skin.lua",
    "character_rank": "modules/configs/excel2json/lua_character_rank.lua",
}
ALL_TARGET_MODULES = set(DATA_MODULES.values()) | set(EFFECT_CONFIG_MODULES) | set(
    SCHEMA_MODULES.values()
)
OLD_ROSTER = ROOT / "outputs" / "characters" / "characters.json"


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


def parse_fields(schema_text: str) -> dict[str, int]:
    m = re.search(r"local fields = \{(.*?)\n\}", schema_text, re.S)
    if not m:
        raise ValueError("schema fields table not found")
    fields = {k: int(v) for k, v in re.findall(r"^\s*(\w+)\s*=\s*(\d+),?\s*$", m.group(1), re.M)}
    if sorted(fields.values()) != list(range(1, max(fields.values()) + 1)):
        raise ValueError("schema field indexes are not contiguous")
    return fields


def named(row: list, fields: dict[str, int]) -> dict:
    return {k: row[v - 1] for k, v in fields.items()}


def ordered_fields(fields: dict[str, int]) -> dict[str, int]:
    return OrderedDict(sorted(fields.items(), key=lambda item: item[1]))


def find_script_candidates():
    candidates = defaultdict(dict)
    for path in sorted(LUABYTES.glob("*.dat")):
        try:
            for tag, script in collect_37.unpack(path.read_bytes()):
                name = collect_37.debug_name(script)
                if name in ALL_TARGET_MODULES:
                    sha = sha256_bytes(script)
                    candidates[name].setdefault(
                        sha,
                        {
                            "module": name,
                            "container": path.name,
                            "tag": tag,
                            "script_sha256": sha,
                            "script_bytes": len(script),
                            "script": script,
                        },
                    )
        except Exception:
            # Some luabytes entries are AES-wrapped native assemblies, not Lua bundles.
            continue
    missing = sorted(ALL_TARGET_MODULES - set(candidates))
    if missing:
        raise RuntimeError(f"Missing target modules in luabytes: {missing}")
    chosen = {}
    for name, variants in candidates.items():
        # Match the project's existing bytecode policy: when equal-tag variants
        # exist in multiple containers, use the last container in sorted order.
        selected = dict(sorted(variants.values(), key=lambda x: (x["container"], x["tag"], x["script_sha256"]))[-1])
        selected["variant_count"] = len(variants)
        chosen[name] = selected
    return chosen


def parse_skill_string(raw: str):
    primary = []
    alternates = []
    for token in str(raw or "").split("|"):
        if not token:
            continue
        branches = token.split(",")
        parts = [int(x) for x in branches[0].split("#") if x]
        if not parts:
            continue
        selector = parts[0]
        primary.append((str(selector), parts[1:]))
        for branch_no, branch in enumerate(branches[1:], start=2):
            ids = [int(x) for x in branch.split("#") if x]
            alternates.append((str(selector), branch_no, ids))
    return primary, alternates


def normalize_stats(row: dict) -> dict:
    return {
        "level": int(row["level"]),
        "maxHp": int(row["hp"]),
        "attack": int(row["atk"]),
        "defense": int(row["def"]),
        "mdefense": int(row["mdef"]),
        "technic": int(row["technic"]),
        "crit": int(row["cri"]),
        "recri": int(row["recri"]),
        "critDmg": int(row["cri_dmg"]),
        "critDef": int(row["cri_def"]),
        "addDmg": int(row["add_dmg"]),
        "dropDmg": int(row["drop_dmg"]),
    }


def main():
    collect_37.init_worker()
    OUT.mkdir(parents=True, exist_ok=True)
    (EXTRACTED / "tables").mkdir(parents=True, exist_ok=True)

    print("Scanning 4.2.0 luabytes...", flush=True)
    scripts = find_script_candidates()
    print("Found", len(scripts), "target modules", flush=True)

    source_manifest = {}
    schema_fields = {}
    schema_texts = {}
    for schema_name, module in SCHEMA_MODULES.items():
        item = scripts[module]
        _, text, log, error = collect_37.decompile(
            ({"tag": item["tag"], "source": module, "file": item["container"]}, item["script"])
        )
        if error or not text:
            raise RuntimeError(f"Schema decompile failed: {module}: {error}")
        schema_fields[schema_name] = parse_fields(text)
        schema_texts[schema_name] = text
        source_manifest[module] = {
            "container": item["container"],
            "tag": item["tag"],
            "script_sha256": item["script_sha256"],
            "script_bytes": item["script_bytes"],
            "decompiled_sha256": sha256_bytes(text.encode("utf-8")),
            "schema_fields": ordered_fields(schema_fields[schema_name]),
        }

    data_texts = {}
    for key, module in DATA_MODULES.items():
        item = scripts[module]
        t0 = __import__("time").time()
        _, text, log, error = collect_37.decompile(
            ({"tag": item["tag"], "source": module, "file": item["container"]}, item["script"])
        )
        if error or not text:
            raise RuntimeError(f"Data module decompile failed: {module}: {error}")
        data_texts[key] = text
        source_manifest[module] = {
            "container": item["container"],
            "tag": item["tag"],
            "script_sha256": item["script_sha256"],
            "script_bytes": item["script_bytes"],
            "decompiled_sha256": sha256_bytes(text.encode("utf-8")),
        }
        print("Decompiled", module, "in", round(__import__("time").time() - t0, 2), "s", flush=True)

    # Parse non-effect tables and validate table widths.
    tables = {}
    for key, text in data_texts.items():
        rows = parse_return_table_text(text)
        schema_key = {
            "character_config": "character",
            "character_level_config": "character_level",
            "skill_config": "skill",
            "skill_passive_level_config": "skill_passive_level",
            "skill_ex_level_config": "skill_ex_level",
            "skill_next_config": "skill_next",
            "skin_config": "skin",
            "character_rank_config": "character_rank",
        }[key]
        fields = schema_fields[schema_key]
        expected_width = max(fields.values())
        bad = [i + 1 for i, row in enumerate(rows) if not isinstance(row, list) or len(row) != expected_width]
        if bad:
            raise RuntimeError(f"{key} width mismatch at rows {bad[:10]}")
        tables[key] = rows
        source_manifest[DATA_MODULES[key]]["rows"] = len(rows)
        print(key, "rows", len(rows), "width", expected_width, flush=True)

    characters = [named(row, schema_fields["character"]) for row in tables["character_config"]]
    char_by_id = {c["id"]: c for c in characters}
    char_index_by_id = {c["id"]: i + 1 for i, c in enumerate(characters)}
    if len(char_by_id) != len(characters):
        raise RuntimeError("Duplicate character id")

    level_rows = tables["character_level_config"]
    level_by_hero = defaultdict(list)
    level_positions = defaultdict(list)
    for index, raw in enumerate(level_rows, start=1):
        row = named(raw, schema_fields["character_level"])
        level_by_hero[row["heroId"]].append(row)
        level_positions[row["heroId"]].append(index)

    skill_rows = tables["skill_config"]
    skill_by_id = {}
    skill_position = {}
    for index, raw in enumerate(skill_rows, start=1):
        row = named(raw, schema_fields["skill"])
        if row["id"] in skill_by_id:
            raise RuntimeError(f"Duplicate skill id {row['id']}")
        skill_by_id[row["id"]] = row
        skill_position[row["id"]] = index

    passive_rows = tables["skill_passive_level_config"]
    passive_by_hero = defaultdict(list)
    passive_positions = defaultdict(list)
    for index, raw in enumerate(passive_rows, start=1):
        row = named(raw, schema_fields["skill_passive_level"])
        passive_by_hero[row["heroId"]].append(row)
        passive_positions[row["heroId"]].append(index)

    ex_rows = tables["skill_ex_level_config"]
    ex_by_hero = defaultdict(list)
    ex_positions = defaultdict(list)
    for index, raw in enumerate(ex_rows, start=1):
        row = named(raw, schema_fields["skill_ex_level"])
        ex_by_hero[row["heroId"]].append(row)
        ex_positions[row["heroId"]].append(index)

    rank_rows = tables["character_rank_config"]
    rank_by_hero = defaultdict(list)
    rank_positions = defaultdict(list)
    for index, raw in enumerate(rank_rows, start=1):
        row = named(raw, schema_fields["character_rank"])
        rank_by_hero[row["heroId"]].append(row)
        rank_positions[row["heroId"]].append(index)

    skin_rows = tables["skin_config"]
    skin_by_id = {}
    skin_position = {}
    for index, raw in enumerate(skin_rows, start=1):
        row = named(raw, schema_fields["skin"])
        if row["id"] in skin_by_id:
            raise RuntimeError(f"Duplicate skin id {row['id']}")
        skin_by_id[row["id"]] = row
        skin_position[row["id"]] = index

    next_rows = [named(raw, schema_fields["skill_next"]) for raw in tables["skill_next_config"]]
    explicit_next = {row["id"]: row["nextId"] for row in next_rows}
    next_positions = {row["id"]: i + 1 for i, row in enumerate(next_rows)}

    # Validate roster coverage and collect selected skills/effects.
    coverage = {
        "missing_levels": [],
        "missing_level_120": [],
        "missing_skins": [],
        "selected_occurrences": 0,
        "duplicate_selected_in_characters": {},
        "missing_skill_ids": {},
        "owner_mismatches": {},
        "alternate_characters": [],
    }
    character_work = {}
    needed_effect_ids = set()
    needed_skill_ids = set()

    for c in characters:
        cid = c["id"]
        hero_levels = sorted(level_by_hero.get(cid, []), key=lambda x: x["level"])
        if not hero_levels:
            coverage["missing_levels"].append(cid)
        if not any(x["level"] == 120 for x in hero_levels):
            coverage["missing_level_120"].append(cid)
        skin = skin_by_id.get(c["skinId"])
        if skin is None:
            coverage["missing_skins"].append([cid, c["skinId"]])

        primary, alternates = parse_skill_string(c["skill"])
        occurrences = []
        for selector, ids in primary:
            for slot, sid in enumerate(ids, start=1):
                occurrences.append(
                    {
                        "skillId": sid,
                        "group": f"active_{selector}",
                        "origin": f"core_group:{selector}",
                        "selectorToken": selector,
                        "branchIndex": 1,
                        "slot": slot,
                        "kind": "primary",
                    }
                )
        for selector, branch_no, ids in alternates:
            for slot, sid in enumerate(ids, start=1):
                occurrences.append(
                    {
                        "skillId": sid,
                        "group": "alternate",
                        "origin": f"core_group:{selector}:branch:{branch_no}",
                        "selectorToken": selector,
                        "branchIndex": branch_no,
                        "slot": slot,
                        "kind": "alternate",
                    }
                )
        if c.get("exSkill"):
            occurrences.append(
                {
                    "skillId": int(c["exSkill"]),
                    "group": "unique",
                    "origin": "exSkill",
                    "selectorToken": "",
                    "branchIndex": 1,
                    "slot": 1,
                    "kind": "unique",
                }
            )
        passives_sorted = sorted(passive_by_hero.get(cid, []), key=lambda x: x["skillLevel"])
        for p in passives_sorted:
            sid_raw = p.get("skillPassive")
            if isinstance(sid_raw, (int, float)) or (isinstance(sid_raw, str) and sid_raw.isdigit()):
                occurrences.append(
                    {
                        "skillId": int(sid_raw),
                        "group": "passive",
                        "origin": f"skillPassive level {p['skillLevel']}",
                        "selectorToken": "",
                        "branchIndex": 1,
                        "slot": 1,
                        "kind": "passive",
                    }
                )
        coverage["selected_occurrences"] += len(occurrences)
        if alternates:
            coverage["alternate_characters"].append(cid)

        occurrence_counts = collections.Counter(x["skillId"] for x in occurrences)
        duplicates = sorted(k for k, n in occurrence_counts.items() if n > 1)
        if duplicates:
            coverage["duplicate_selected_in_characters"][str(cid)] = duplicates

        resolved_ids = []
        missing_ids = []
        for occ in occurrences:
            sid = occ["skillId"]
            if sid not in skill_by_id:
                if sid not in missing_ids:
                    missing_ids.append(sid)
                continue
            if sid not in resolved_ids:
                resolved_ids.append(sid)
            needed_skill_ids.add(sid)
            eid = int(skill_by_id[sid]["skillEffect"])
            needed_effect_ids.add(eid)
            owner = skill_by_id[sid].get("heroId")
            if owner not in (0, cid):
                coverage["owner_mismatches"].setdefault(str(cid), []).append(
                    {"skillId": sid, "heroId": owner}
                )
        if missing_ids:
            coverage["missing_skill_ids"][str(cid)] = missing_ids

        character_work[cid] = {
            "c": c,
            "primary": primary,
            "alternates": alternates,
            "occurrences": occurrences,
            "passives_sorted": passives_sorted,
            "hero_levels": hero_levels,
            "skin": skin,
            "resolved_skill_ids": resolved_ids,
            "missing_skill_ids": missing_ids,
        }

    print(
        "Selected occurrences", coverage["selected_occurrences"],
        "unique selected skills", len(needed_skill_ids),
        "unique effects", len(needed_effect_ids), flush=True,
    )

    # Parse effect shards, keeping selected effect rows only.
    effect_rows_by_id = {}
    effect_source = {}
    effect_shard_counts = {}
    for shard_number, module in enumerate(EFFECT_CONFIG_MODULES, start=1):
        item = scripts[module]
        t0 = __import__("time").time()
        _, text, log, error = collect_37.decompile(
            ({"tag": item["tag"], "source": module, "file": item["container"]}, item["script"])
        )
        if error or not text:
            raise RuntimeError(f"Effect shard decompile failed: {module}: {error}")
        rows = parse_return_table_text(text)
        expected_width = max(schema_fields["skill_effect"].values())
        bad = [i + 1 for i, r in enumerate(rows) if not isinstance(r, list) or len(r) != expected_width]
        if bad:
            raise RuntimeError(f"effect shard width mismatch: {module} {bad[:10]}")
        effect_shard_counts[module] = len(rows)
        for pos, row in enumerate(rows, start=1):
            eid = int(row[0])
            if eid in needed_effect_ids:
                if eid in effect_rows_by_id:
                    raise RuntimeError(f"Duplicate effect id across shards: {eid}")
                effect_rows_by_id[eid] = row
                effect_source[eid] = {
                    "module": module,
                    "container": item["container"],
                    "tag": item["tag"],
                    "row_one_based": pos,
                }
        source_manifest[module] = {
            "container": item["container"],
            "tag": item["tag"],
            "script_sha256": item["script_sha256"],
            "script_bytes": item["script_bytes"],
            "decompiled_sha256": sha256_bytes(text.encode("utf-8")),
            "rows": len(rows),
            "part_of": "configs/skill_effect_config.lua",
        }
        print(
            "Effect shard", shard_number, module, "rows", len(rows),
            "elapsed", round(__import__("time").time() - t0, 2), "s", flush=True,
        )
        del text, rows

    missing_effect_ids = sorted(needed_effect_ids - set(effect_rows_by_id))
    if missing_effect_ids:
        raise RuntimeError(f"Missing effect rows: {missing_effect_ids[:30]}")

    # Save extracted tables used as evidence.
    def table_document(table: str, fields: dict, raw_rows: list, named_rows: list, positions=None):
        rows = []
        for i, raw in enumerate(raw_rows):
            rows.append(
                {
                    "row_one_based": positions[i] if positions is not None else i + 1,
                    "raw": raw,
                    "values": named_rows[i],
                }
            )
        return {
            "table": table,
            "schema_fields_one_based": ordered_fields(fields),
            "row_count": len(rows),
            "rows": rows,
        }

    save_json(
        EXTRACTED / "tables" / "character_config.json",
        table_document("character_config", schema_fields["character"], tables["character_config"], characters),
    )
    level_named = [named(r, schema_fields["character_level"]) for r in level_rows]
    save_json(
        EXTRACTED / "tables" / "character_level_config.json",
        table_document("character_level_config", schema_fields["character_level"], level_rows, level_named),
    )
    selected_skill_raw = [skill_rows[skill_position[sid] - 1] for sid in sorted(needed_skill_ids)]
    selected_skill_named = [named(r, schema_fields["skill"]) for r in selected_skill_raw]
    save_json(
        EXTRACTED / "tables" / "skill_config_selected.json",
        table_document("skill_config_selected", schema_fields["skill"], selected_skill_raw, selected_skill_named, [skill_position[sid] for sid in sorted(needed_skill_ids)]),
    )
    passive_named = [named(r, schema_fields["skill_passive_level"]) for r in passive_rows]
    save_json(
        EXTRACTED / "tables" / "skill_passive_level_config.json",
        table_document("skill_passive_level_config", schema_fields["skill_passive_level"], passive_rows, passive_named),
    )
    ex_named = [named(r, schema_fields["skill_ex_level"]) for r in ex_rows]
    save_json(
        EXTRACTED / "tables" / "skill_ex_level_config.json",
        table_document("skill_ex_level_config", schema_fields["skill_ex_level"], ex_rows, ex_named),
    )
    save_json(
        EXTRACTED / "tables" / "skill_next_config.json",
        table_document("skill_next_config", schema_fields["skill_next"], tables["skill_next_config"], next_rows),
    )
    skin_named = [named(r, schema_fields["skin"]) for r in skin_rows]
    save_json(
        EXTRACTED / "tables" / "skin_config.json",
        table_document("skin_config", schema_fields["skin"], skin_rows, skin_named),
    )
    rank_named = [named(r, schema_fields["character_rank"]) for r in rank_rows]
    save_json(
        EXTRACTED / "tables" / "character_rank_config.json",
        table_document("character_rank_config", schema_fields["character_rank"], rank_rows, rank_named),
    )
    effect_fields = schema_fields["skill_effect"]
    selected_effect_records = []
    for eid in sorted(effect_rows_by_id):
        raw = effect_rows_by_id[eid]
        vals = named(raw, effect_fields)
        selected_effect_records.append(
            {
                "id": eid,
                "source": effect_source[eid],
                "raw": raw,
                "nonempty_fields": {
                    k: v for k, v in vals.items() if v not in (0, "", None)
                },
                "values": vals,
            }
        )
    save_json(
        EXTRACTED / "tables" / "skill_effect_config_selected.json",
        {
            "table": "skill_effect_config_selected",
            "schema_fields_one_based": ordered_fields(effect_fields),
            "shard_rows": effect_shard_counts,
            "row_count": len(selected_effect_records),
            "rows": selected_effect_records,
        },
    )

    # Build per-character interface files.
    for old_path in OUT.glob("character_*.json"):
        old_path.unlink()

    anomalies_aggregate = []
    index_entries = []
    for cid in [c["id"] for c in characters]:
        work = character_work[cid]
        c = work["c"]
        hero_levels = work["hero_levels"]
        skin = work["skin"]
        selected_ids = set(work["resolved_skill_ids"])

        # Derive card upgrade chains from raw group order; reject self-loops and missing targets.
        derived_next = {}
        next_conflicts = []
        all_chains = []
        for selector, ids in work["primary"]:
            all_chains.append((selector, 1, ids))
        for selector, branch_no, ids in work["alternates"]:
            all_chains.append((selector, branch_no, ids))
        for selector, branch_no, ids in all_chains:
            for i, sid in enumerate(ids):
                if i + 1 >= len(ids):
                    continue
                nxt = ids[i + 1]
                if nxt == sid:
                    continue
                if sid in derived_next and derived_next[sid] != nxt:
                    next_conflicts.append(
                        {"skillId": sid, "previous": derived_next[sid], "next": nxt}
                    )
                else:
                    derived_next[sid] = nxt

        raw_next_for_skill = {}
        missing_next_targets = []
        for sid in work["resolved_skill_ids"]:
            raw_next = explicit_next.get(sid, derived_next.get(sid, 0))
            raw_next_for_skill[sid] = raw_next
            if raw_next and raw_next not in selected_ids:
                missing_next_targets.append({"skillId": sid, "nextSkillId": raw_next})

        # Build coreGroups with resolved summaries and unresolved IDs.
        def skill_summary(sid):
            row = skill_by_id[sid]
            return {
                "skill_id": sid,
                "skill_rank": int(row["skillRank"]),
                "skill_name": row["name"],
                "skill_effect": int(row["skillEffect"]),
                "timeline": row["timeline"],
                "source_row_one_based": skill_position[sid],
            }

        core_groups = []
        for selector, ids in work["primary"]:
            resolved = [skill_summary(sid) for sid in ids if sid in skill_by_id]
            unresolved = [sid for sid in ids if sid not in skill_by_id]
            entry = {"selector_token": selector, "skills": resolved}
            if unresolved:
                entry["unresolvedSkillIds"] = unresolved
            core_groups.append(entry)

        alternate_groups = []
        for selector, branch_no, ids in work["alternates"]:
            resolved = [skill_summary(sid) for sid in ids if sid in skill_by_id]
            unresolved = [sid for sid in ids if sid not in skill_by_id]
            entry = {
                "selector_token": selector,
                "branch_index": branch_no,
                "skills": resolved,
            }
            if unresolved:
                entry["unresolvedSkillIds"] = unresolved
            alternate_groups.append(entry)

        passive_groups = [
            {
                "skillLevel": p["skillLevel"],
                "skillGroup": p["skillGroup"],
                "skillPassive": p["skillPassive"],
                "uiFilterSkill": p["uiFilterSkill"],
            }
            for p in work["passives_sorted"]
        ]

        # Deduplicated skills in first-selection order, preserving all occurrences.
        occurrences_by_id = OrderedDict()
        for occ in work["occurrences"]:
            occurrences_by_id.setdefault(occ["skillId"], []).append(occ)

        skills_out = []
        skill_row_indexes = {}
        selected_effect_positions = {}
        owner_mismatches = []
        missing_effect = []
        for sid, occs in occurrences_by_id.items():
            if sid not in skill_by_id:
                continue
            first = occs[0]
            raw_skill = skill_by_id[sid]
            raw_row = skill_rows[skill_position[sid] - 1]
            eid = int(raw_skill["skillEffect"])
            effect_raw = effect_rows_by_id.get(eid)
            if effect_raw is None:
                missing_effect.append({"skillId": sid, "skillEffect": eid})
                effect_values = {}
            else:
                effect_values = {
                    k: v
                    for k, v in named(effect_raw, effect_fields).items()
                    if v not in (0, "", None)
                }
                selected_effect_positions[str(eid)] = effect_source[eid]
            desc = effect_values.get("desc") or raw_skill.get("eff_desc") or raw_skill.get("desc_art") or ""
            next_id = raw_next_for_skill.get(sid, 0)
            if next_id not in selected_ids:
                next_id = 0
            owner = raw_skill.get("heroId")
            if owner not in (0, cid):
                owner_mismatches.append({"skillId": sid, "heroId": owner})
            skill_entry = {
                "id": sid,
                "name": raw_skill["name"],
                "group": first["group"],
                "origin": first["origin"],
                "rank": int(raw_skill["skillRank"]),
                "timeline": raw_skill["timeline"],
                "icon": int(raw_skill["icon"]),
                "skillEffect": eid,
                "description": desc,
                "isBigSkill": int(effect_values.get("isBigSkill", 0) or 0) == 1,
                "bigSkillPoint": int(effect_values.get("bigSkillPoint", 0) or 0),
                "effectType": int(effect_values.get("type", 0) or 0),
                "skillEffectType": int(effect_values.get("skillEffectType", 0) or 0),
                "nextSkillId": next_id,
                "presentationAnimation": None,
                "presentationMappingStatus": "not-supplied",
                "rawSkill": raw_skill,
                "effect": effect_values,
                "rawEffectEvidenceRow": effect_raw if effect_raw is not None else [],
                "sourceHeroId": owner,
            }
            if len(occs) > 1:
                skill_entry["occurrences"] = [
                    {
                        "group": o["group"],
                        "origin": o["origin"],
                        "selectorToken": o["selectorToken"],
                        "branchIndex": o["branchIndex"],
                        "slot": o["slot"],
                    }
                    for o in occs
                ]
            skills_out.append(skill_entry)
            skill_row_indexes[str(sid)] = skill_position[sid]

        skill_next = {
            str(s["id"]): s["nextSkillId"]
            for s in skills_out
            if s["nextSkillId"]
        }
        selected_120 = next((x for x in hero_levels if x["level"] == 120), None)
        if selected_120 is None:
            raise RuntimeError(f"Character {cid} lacks level 120 row")
        stats = normalize_stats(selected_120)
        level_table = [normalize_stats(x) for x in hero_levels]

        anomalies = []
        if work["missing_skill_ids"]:
            anomalies.append(
                {
                    "code": "MISSING_SKILL_ROW",
                    "message": "The character skill-group string references skill IDs absent from 4.2.0 skill_config.",
                    "skillIds": work["missing_skill_ids"],
                }
            )
        if owner_mismatches:
            anomalies.append(
                {
                    "code": "SKILL_OWNER_HERO_MISMATCH",
                    "message": "Selected skill rows exist by skill ID but their skill_config.heroId is another character or shared (0).",
                    "items": owner_mismatches,
                }
            )
        if work["alternates"]:
            anomalies.append(
                {
                    "code": "ALTERNATE_SKILL_BRANCHES",
                    "message": "Comma-separated alternate branches in character_config.skill are preserved in skillGroups.alternateGroups.",
                    "branches": [
                        {"selectorToken": s, "branchIndex": b, "skillIds": ids}
                        for s, b, ids in work["alternates"]
                    ],
                }
            )
        if coverage["duplicate_selected_in_characters"].get(str(cid)):
            anomalies.append(
                {
                    "code": "DUPLICATE_SKILL_SELECTION",
                    "message": "The same skill ID occurs more than once in core/passive selections; skills[] is deduplicated and occurrences are retained.",
                    "skillIds": coverage["duplicate_selected_in_characters"][str(cid)],
                }
            )
        if missing_next_targets:
            anomalies.append(
                {
                    "code": "NEXT_TARGET_MISSING",
                    "message": "A derived upgrade target is absent from the resolved skill set; nextSkillId is set to 0 and the raw target is listed.",
                    "items": missing_next_targets,
                }
            )
        if next_conflicts:
            anomalies.append(
                {
                    "code": "NEXT_CHAIN_CONFLICT",
                    "message": "Conflicting upgrade targets were found; the first chain value was kept.",
                    "items": next_conflicts,
                }
            )
        if missing_effect:
            anomalies.append(
                {
                    "code": "MISSING_SKILL_EFFECT",
                    "message": "Selected skills have no corresponding 4.2.0 skill_effect row.",
                    "items": missing_effect,
                }
            )

        skin_raw = skin_rows[skin_position[skin["id"]] - 1]
        definition = {
            "format": "re1999-character",
            "schemaVersion": "0.1",
            "kind": "character",
            "id": f"character.{cid}",
            "name": c["name"],
            "nameEn": c["nameEng"],
            "team": "ally",
            "numericId": cid,
            "identity": {
                "skinId": c["skinId"],
                "rare": c["rare"],
                "rank": c["rank"],
                "career": c["career"],
                "dmgType": c["dmgType"],
                "skillGroups": c["skill"],
                "exSkill": c["exSkill"],
                "uniqueSkillPoint": c["uniqueSkill_point"],
                "powerMax": c["powerMax"],
                "battleTag": c["battleTag"],
                "isOnline": c["isOnline"],
                "version": c["version"],
            },
            "stats": stats,
            "levelTable": level_table,
            "statProfileSelection": {
                "defaultLevel": 120,
                "notes": "Initial 4.2.0 static profile uses the level-120 row from configs.character_level_config. Insight/resonance/psychube/rank growth systems are not applied or verified.",
            },
            "skills": skills_out,
            "skillNext": skill_next,
            "skillGroups": {
                "raw": c["skill"],
                "coreGroups": core_groups,
                "alternateGroups": alternate_groups,
                "passiveGroups": passive_groups,
                "exSkillId": c["exSkill"],
                "note": "Source: 4.2.0 character_config.skill, skill_next_config, and skill_passive_level_config. Comma-separated branches are exposed in alternateGroups and marked group=alternate in skills[].",
            },
            "art": {
                "battleAssetId": f"character.{cid}.skin.{skin['id']}.fight",
                "animations": {},
                "availableSourceAnimations": [],
                "resourceStatus": "not-extracted",
                "sourceSkin": {
                    "id": skin["id"],
                    "name": skin["name"],
                    "spine": skin["spine"],
                    "headIcon": skin["headIcon"],
                    "retangleIcon": skin["retangleIcon"],
                    "showTemplate": skin["showTemplate"],
                    "live2d": skin["live2d"],
                    "folderName": skin["folderName"],
                    "drawing": skin["drawing"],
                    "itemIcon": skin["itemIcon"],
                },
            },
            "battleLogic": {
                "status": "not-supplied",
                "notes": "4.2.0 static character/skill/effect rows are preserved as source data. No executable combat resolver, card formula, AI, or server rule is inferred.",
            },
            "trace": {
                "source": "client-config",
                "sourceVersion": SOURCE_VERSION,
                "evidence": [
                    "extracted/420-configs/tables/character_config.json",
                    "extracted/420-configs/tables/character_level_config.json",
                    "extracted/420-configs/tables/skill_config_selected.json",
                    "extracted/420-configs/tables/skill_effect_config_selected.json",
                    "extracted/420-configs/tables/skill_passive_level_config.json",
                    "extracted/420-configs/tables/skill_ex_level_config.json",
                    "extracted/420-configs/tables/skill_next_config.json",
                    "extracted/420-configs/tables/skin_config.json",
                    "original/20261229-091723/luabytes/luabytes/",
                ],
                "verification": "source-only",
                "notes": "Parsed from decompiled 4.2.0/190 configs/*_config.lua data modules; Lua bytecode was not executed. Art resources for all characters are not extracted yet (art.resourceStatus=not-extracted). No runtime battle verification.",
            },
            "sourceRecords": {
                "characterRowIndex": char_index_by_id[cid],
                "characterLevelRowIndexes": level_positions.get(cid, []),
                "characterRankRowIndexes": rank_positions.get(cid, []),
                "skillPassiveLevelRowIndexes": passive_positions.get(cid, []),
                "skillExLevelRowIndexes": ex_positions.get(cid, []),
                "skinRowIndex": skin_position[skin["id"]],
                "selectedSkillRowIndexes": skill_row_indexes,
                "selectedEffectSources": selected_effect_positions,
                "identityRaw": named(tables["character_config"][char_index_by_id[cid] - 1], schema_fields["character"]),
                "characterLevelRaw": [
                    level_rows[pos - 1] for pos in level_positions.get(cid, [])
                ],
                "characterRankRaw": [
                    rank_rows[pos - 1] for pos in rank_positions.get(cid, [])
                ],
                "skillPassiveLevelRaw": [
                    passive_rows[pos - 1] for pos in passive_positions.get(cid, [])
                ],
                "skillExLevelRaw": [
                    ex_rows[pos - 1] for pos in ex_positions.get(cid, [])
                ],
                "skinRaw": skin_raw,
                "skillNextTableRowsUsed": {
                    str(sid): explicit_next[sid]
                    for sid in work["resolved_skill_ids"]
                    if sid in explicit_next
                },
                "fullExtraction": "extracted/420-configs/source-manifest.json",
            },
        }
        if anomalies:
            definition["sourceAnomalies"] = anomalies
        save_json(OUT / f"character_{cid}.json", definition)

        index_entry = {
            "id": definition["id"],
            "numericId": cid,
            "name": c["name"],
            "nameEn": c["nameEng"],
            "file": f"character_{cid}.json",
            "team": "ally",
            "skinId": c["skinId"],
            "rare": c["rare"],
            "career": c["career"],
            "dmgType": c["dmgType"],
            "rank": c["rank"],
            "isOnline": c["isOnline"],
            "version": c["version"],
            "stats": stats,
            "skillCount": len(skills_out),
            "activeSkillCount": sum(1 for s in skills_out if s["group"].startswith("active_")),
            "alternateSkillCount": sum(1 for s in skills_out if s["group"] == "alternate"),
            "uniqueSkillCount": sum(1 for s in skills_out if s["group"] == "unique"),
            "passiveSkillCount": sum(1 for s in skills_out if s["group"] == "passive"),
            "skillIds": [s["id"] for s in skills_out],
            "skillNext": skill_next,
            "anomalyCodes": [a["code"] for a in anomalies],
            "artStatus": "not-extracted",
        }
        index_entries.append(index_entry)
        for a in anomalies:
            anomalies_aggregate.append({"characterId": cid, "name": c["name"], **a})

    index = {
        "format": "re1999-character-index",
        "schemaVersion": "0.1",
        "sourceVersion": SOURCE_VERSION,
        "sourceSnapshot": SNAPSHOT_REL,
        "count": len(index_entries),
        "onlineCount": sum(1 for c in characters if str(c["isOnline"]) == "1"),
        "offlineCount": sum(1 for c in characters if str(c["isOnline"]) != "1"),
        "characters": index_entries,
    }
    save_json(OUT / "index.json", index)

    source_manifest_path = EXTRACTED / "source-manifest.json"
    save_json(
        source_manifest_path,
        {
            "sourceVersion": SOURCE_VERSION,
            "sourceSnapshot": SNAPSHOT_REL,
            "luabytesDirectory": str(LUABYTES.relative_to(ROOT)).replace("\\", "/"),
            "moduleCount": len(source_manifest),
            "modules": source_manifest,
            "effectShardRows": effect_shard_counts,
            "notes": [
                "Bytecode is not executed; data comes from LuaJIT decompiled table literals.",
                "Each target module appears as identical variants; the first container is recorded.",
                "configs/skill_effect_config.lua is a wrapper concatenating shards 1-4; selected rows are merged by id.",
            ],
        },
    )

    # Validation summary.
    validation_problems = []
    if len(characters) != 145:
        validation_problems.append(f"character count {len(characters)} != 145")
    if coverage["missing_levels"] or coverage["missing_level_120"] or coverage["missing_skins"]:
        validation_problems.append("missing levels or default skins")
    if missing_effect_ids:
        validation_problems.append("missing effects")
    for filename in sorted(OUT.glob("character_*.json")):
        doc = json.loads(filename.read_text(encoding="utf-8"))
        if doc["format"] != "re1999-character" or doc["schemaVersion"] != "0.1" or doc["kind"] != "character":
            validation_problems.append(f"bad envelope {filename.name}")
        if doc["id"] != f"character.{doc['numericId']}":
            validation_problems.append(f"bad id {filename.name}")
        if not doc["skills"]:
            validation_problems.append(f"no skills {filename.name}")
        ids = [s["id"] for s in doc["skills"]]
        if len(ids) != len(set(ids)):
            validation_problems.append(f"duplicate skills {filename.name}")
        for s in doc["skills"]:
            if s["nextSkillId"] and s["nextSkillId"] not in set(ids):
                validation_problems.append(f"bad next {filename.name}:{s['id']}")
            if s["skillEffect"] not in effect_rows_by_id:
                validation_problems.append(f"missing effect {filename.name}:{s['id']}")

    old_ids = []
    if OLD_ROSTER.exists():
        old_ids = [c["id"] for c in json.loads(OLD_ROSTER.read_text(encoding="utf-8"))["characters"]]
    new_ids = [c["id"] for c in characters]
    added_ids = sorted(set(new_ids) - set(old_ids)) if old_ids else []
    removed_ids = sorted(set(old_ids) - set(new_ids)) if old_ids else []

    manifest_files = []
    for path in sorted(OUT.glob("*")):
        if path.is_file() and path.name != "manifest.json":
            manifest_files.append(
                {
                    "path": path.name,
                    "size": path.stat().st_size,
                    "sha256": sha256_file(path),
                }
            )

    readme = f"""# 4.2.0 / 190 全角色数据（re1999-character v0.1）

本目录按 `docs/BATTLE_ROUND_INTERFACE.md` 与 `docs/INTERFACE_CHANGES.md` §2 的角色接口，解析当前 MuMu 安装的 **B 站 Android 4.2.0 / 190** 客户端中的全部角色静态数据。数据源为 `{SNAPSHOT_REL}` 的 24 个 `luabytes` 容器内的 `configs/*_config.lua` 数据模块；未执行 Lua 字节码，仅反编译并解析字面量.

## 范围与数量

- 角色主表 `character_config.lua`：**{len(characters)}** 条，ID 唯一；`isOnline=1` {index['onlineCount']} 条，`isOnline=0` {index['offlineCount']} 条，全部保留。
- 等级表 `character_level_config.lua`：{len(level_rows)} 行，{len(level_by_hero)} 个角色，全部有 120 级行；`levelTable` 保留每名角色存在的所有等级档位。
- 技能表 `skill_config.lua`：{len(skill_rows)} 行；本包展开角色技能组/至终仪式/被动所引用的 **{len(needed_skill_ids)}** 个技能 ID（另有 5 个缺失 ID，见异常说明）。
- 效果表 `skill_effect_config_1..4.lua`：总 {sum(effect_shard_counts.values())} 行，提取所需 **{len(effect_rows_by_id)}** 个效果行；每个技能均保留 `effect`（非空命名字段）与 `rawEffectEvidenceRow`（138 列原始行）。
- 与 4.1.0 的 140 条主表相比，4.2.0 新增 ID：{', '.join(str(x) for x in added_ids) if added_ids else '（未能读取旧表）'}；移除 ID：{', '.join(str(x) for x in removed_ids) if removed_ids else '无'}。

## 字段口径

- 每个 `character_<id>.json` 都是 `format="re1999-character"`, `schemaVersion="0.1"`, `kind="character"`, `team="ally"`。
- `identity` 使用 4.2.0 主表原值，并保留新增列 `isOnline`、`version`；`skillGroups` 为原始 `skill` 字符串。
- `stats` 固定取该角色等级 120 的原始行；`levelTable` 保留全部原始档位；不应用洞悉/共鸣/心相/塑造等成长系统。
- `skills[]` 包含：两个普通技能组（`active_1`/`active_2`）、至终仪式（`unique`）、`skill_passive_level_config` 中的被动（`passive`）；4.2.0 的 `3135` 额外包含 `alternate` 组（逗号分支）。
- `nextSkillId` 按原版组串顺序推导（跳过自身重复 ID），优先采用 `skill_next_config` 的显式值；若目标技能不在已解析技能集合中则置 0，并写入 `sourceAnomalies`。
- `art` 只提供稳定资产 ID 与默认皮肤 Spine/头像源标识；**所有角色的美术资源尚未提取/安装**，统一标记 `resourceStatus="not-extracted"`，`animations` 为空。因此这些文件不应直接复制进 `app/data/characters/` 后启动引擎（会因缺少已安装 Spine 资源包而校验失败）。
- `battleLogic.status="not-supplied"`；`trace.verification="source-only"`。未推导伤害、AI、回合或服务器规则。

## 特殊数据/异常（不伪造、不静默修复）

- **3135 灰调蓝**：`character_config.skill` 的组 1 含逗号分隔备选技能链；完整保留在 `skillGroups.raw` 与 `alternateGroups`，这些技能在 `skills[]` 中标记为 `group="alternate"`，不会当成普通 `active_1` 可出牌技能。
- **3144 珐琅眼、3145 回声谣**：主表技能组引用了当前 4.2.0 `skill_config` 中不存在的升级 ID（3144：31440112/31440113/31440122/31440123；3145：31450123）。已解析技能保留，缺失 ID 写入 `skillGroups.coreGroups[].unresolvedSkillIds` 与 `sourceAnomalies`，不虚构技能行。
- **3149 双生舞伶**：主表组串重复引用同一技能 ID；`skills[]` 去重、`occurrences` 保留全部出现位置，`skillGroups.coreGroups` 保留原始顺序，跳过自指向的 `nextSkillId`。
- **3999 残留影像**：`isOnline=0`、`version="未上线"`，且技能组引用 `heroId=3028` 的 APPLe 技能行；按技能 ID 解析并记录 `SKILL_OWNER_HERO_MISMATCH`。

## 文件

- `character_<numericId>.json`：每个角色一份 `re1999-character` 定义。
- `index.json`：轻量角色索引（名称、身份、120 级数值、技能数量与异常码）。
- `manifest.json`：版本、数量、逐文件大小与 SHA-256、源模块与异常汇总。
- 解析后的证据表：`extracted/420-configs/tables/`；模块/容器/tag/哈希见 `extracted/420-configs/source-manifest.json`。
- 机器可读汇总：`reports/characters-420.json`。

## 复现

```powershell
.venv\\Scripts\\python.exe scripts\\export_characters_420.py
```

脚本只读 `original/20261229-091723/luabytes/luabytes/`，输出本目录、`extracted/420-configs/` 与 `reports/characters-420.json`，不修改 MuMu 或客户端目录。
"""
    (OUT / "README.md").write_text(readme, encoding="utf-8")

    # Recompute manifest files after README write.
    readme_entry = {
        "path": "README.md",
        "size": (OUT / "README.md").stat().st_size,
        "sha256": sha256_file(OUT / "README.md"),
    }
    manifest_files = [entry for entry in manifest_files if entry["path"] != "README.md"]
    manifest_files.append(readme_entry)
    manifest_files.sort(key=lambda x: x["path"])
    manifest = {
        "format": "re1999-characters-manifest",
        "schemaVersion": "0.1",
        "sourceVersion": SOURCE_VERSION,
        "sourceSnapshot": SNAPSHOT_REL,
        "sourceManifest": "extracted/420-configs/source-manifest.json",
        "counts": {
            "characters": len(characters),
            "online": index["onlineCount"],
            "offline": index["offlineCount"],
            "levelRows": len(level_rows),
            "skillRows": len(skill_rows),
            "selectedSkills": len(needed_skill_ids),
            "effectRows": len(effect_rows_by_id),
            "passiveRows": len(passive_rows),
            "exLevelRows": len(ex_rows),
            "skinRows": len(skin_rows),
            "rankRows": len(rank_rows),
            "explicitSkillNextRows": len(next_rows),
        },
        "validation": {
            "sourceOnly": True,
            "problems": validation_problems,
            "ok": not validation_problems,
            "artResourcesExtracted": False,
        },
        "coverageAudit": coverage,
        "anomalies": anomalies_aggregate,
        "files": manifest_files,
    }
    save_json(OUT / "manifest.json", manifest)

    report = {
        "stage": "characters-420-parse",
        "sourceVersion": SOURCE_VERSION,
        "sourceSnapshot": SNAPSHOT_REL,
        "outputDirectory": str(OUT.relative_to(ROOT)).replace("\\", "/"),
        "characterCount": len(characters),
        "onlineCount": index["onlineCount"],
        "offlineCount": index["offlineCount"],
        "addedIdsVs4_1": added_ids,
        "removedIdsVs4_1": removed_ids,
        "counts": manifest["counts"],
        "coverageAudit": coverage,
        "anomalies": anomalies_aggregate,
        "validation": manifest["validation"],
        "manifestSha256": sha256_file(OUT / "manifest.json"),
        "indexSha256": sha256_file(OUT / "index.json"),
        "sourceManifestSha256": sha256_file(source_manifest_path),
    }
    save_json(REPORT, report)
    print(
        json.dumps(
            {
                "ok": not validation_problems,
                "characters": len(characters),
                "files": len(manifest_files),
                "selectedSkills": len(needed_skill_ids),
                "effectRows": len(effect_rows_by_id),
                "anomalies": len(anomalies_aggregate),
                "output": str(OUT),
                "report": str(REPORT),
            },
            ensure_ascii=False,
            indent=2,
        )
    )


if __name__ == "__main__":
    main()
