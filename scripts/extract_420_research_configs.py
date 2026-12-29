"""Extract key 4.2.0/190 config rows for the A-F mechanism research.

Decompiles selected configs/*_config.lua data modules from original luabytes,
then parses their literal table text (never executes Lua). Outputs under
extracted/420-configs-lua/ including key_rows.json.
"""
import hashlib
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import collect_37
from lua_literal import parse_return_table_text

LUABYTES = ROOT / "original" / "20261229-091723" / "luabytes" / "luabytes"
OUT = ROOT / "extracted" / "420-configs-lua"
OUT.mkdir(parents=True, exist_ok=True)

TARGETS = {
    "configs/skill_buff_config.lua": "skill_buff",
    "configs/skill_behavior_config.lua": "skill_behavior",
    "configs/skill_behavior_condition_config.lua": "skill_behavior_condition",
    "configs/buff_act_config.lua": "buff_act",
    "configs/battle_config.lua": "battle",
    "configs/monster_group_config.lua": "monster_group",
    "configs/monster_config.lua": "monster",
    "configs/monster_skill_template_config.lua": "monster_skill_template",
    "configs/monster_template_config.lua": "monster_template",
    "configs/fight_const_config.lua": "fight_const",
    "configs/fight_const_move_config.lua": "fight_const_move",
    "configs/card_deck_const_config.lua": "card_deck_const",
    "configs/fight_card_choice_config.lua": "fight_card_choice",
    "configs/fight_next_round_get_card_config.lua": "fight_next_round_get_card",
    "configs/rule_config.lua": "rule",
}
IDS = {
    "skill_buff": [4010, 4011, 4012, 4051, 4052, 4071, 4072, 4073, 4101, 306600021, 31280116,
                   51400214, 51400215, 51400216, 901300101, 832071801, 110320140, 110320153],
    "buff_act": [301, 401, 405, 407, 502, 709, 920, 946],
    "skill": [222000311, 222000312, 222000321, 222000322, 222000331, 222000341,
              30660111, 30660112, 30660113, 30660121, 30660122, 30660123, 30660131,
              51400214, 309501131, 231030193, 110120141, 72540301],
    "skill_effect": [30660111, 30660112, 30660113, 30660121, 30660122, 30660123, 30660131,
                     222000311, 222000312, 222000321, 222000322, 222000331, 222000341,
                     30530121, 400931, 401231, 231030193, 1005, 800401, 51400214, 309501131],
    "battle": [1802],
    "monster_group": [180201],
    "monster": [180201, 61412101, 61412102, 61412103],
    "monster_skill_template": [2220003, 51400211, 51400212, 51400213, 7254021, 2310301],
    "monster_template": [180201],
    "rule": [1001],
    "skill_behavior": [1, 30006, 30014, 30015, 10004],
    "skill_behavior_condition": [572081, 192081],
    "fight_const": [],
    "fight_const_move": [],
    "card_deck_const": [],
    "fight_card_choice": [],
    "fight_next_round_get_card": [],
}


def schema_fields(table: str):
    p = ROOT / "extracted" / "420-lua-src" / f"modules__configs__excel2json__lua_{table}.lua"
    if not p.exists():
        return None
    text = p.read_text(encoding="utf-8")
    m = re.search(r"local fields = \{(.*?)\n\}", text, re.S)
    if not m:
        return None
    fields = {k: int(v) for k, v in re.findall(r"(\w+)\s*=\s*(\d+)", m.group(1))}
    return fields


def main():
    variants = {}
    for p in sorted(LUABYTES.glob("*.dat")):
        try:
            chunks = list(collect_37.unpack(p.read_bytes()))
        except Exception:
            continue
        for tag, script in chunks:
            name = collect_37.debug_name(script)
            if name in TARGETS:
                sha = hashlib.sha256(script).hexdigest()
                variants.setdefault(name, {})[sha] = (p.name, tag, script)
    collect_37.init_worker()
    key_rows = {}
    manifest = []
    for name, table in TARGETS.items():
        vs = variants.get(name)
        if not vs:
            manifest.append({"module": name, "table": table, "error": "missing"})
            continue
        sha, (container, tag, script) = sorted(vs.items(), key=lambda kv: (kv[1][0], kv[1][1], kv[0]))[-1]
        _, text, _, error = collect_37.decompile(({"name": name}, script))
        safe = name.replace("/", "__")
        out = OUT / safe
        if text:
            out.write_text("-- Decompiled client bytecode; not original source.\n-- SHA256: " + sha + "\n" + text, encoding="utf-8")
        body = text
        if body.startswith("-- Decompiled"):
            body = body.split("\n", 2)[2]
        try:
            rows = parse_return_table_text(body.strip())
        except Exception as exc:
            manifest.append({"module": name, "table": table, "error": repr(exc)})
            continue
        fields = schema_fields(table)
        wanted = set(IDS.get(table, []))
        selected = []
        for row in rows if isinstance(rows, list) else []:
            if not isinstance(row, list) or not row:
                continue
            rid = row[0]
            if wanted and rid not in wanted:
                continue
            item = {"raw": row}
            if fields:
                item["fields"] = {k: (row[i - 1] if i - 1 < len(row) else None) for k, i in fields.items()}
            selected.append(item)
        key_rows[table] = selected if wanted or table not in {"fight_const", "fight_const_move", "card_deck_const", "fight_card_choice", "fight_next_round_get_card"} else selected
        manifest.append({"module": name, "table": table, "rows_total": len(rows) if isinstance(rows, list) else None,
                         "selected": len(selected), "container": container, "tag": tag,
                         "script_sha256": sha, "error": error, "output": str(out.relative_to(ROOT)).replace("\\", "/")})
        print(table, "rows", len(rows) if isinstance(rows, list) else "?", "selected", len(selected), "bytes", len(text.encode("utf-8")), "err", error, flush=True)
    (OUT / "key_rows.json").write_text(json.dumps(key_rows, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    (OUT / "manifest.json").write_text(json.dumps({"version": "4.2.0/190", "source": "original/20261229-091723/luabytes/luabytes/", "modules": manifest}, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
