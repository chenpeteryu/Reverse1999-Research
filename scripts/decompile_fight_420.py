"""Decompile 4.2.0/190 fight Lua + key schema modules from the original luabytes.

Read-only against original/; writes decompiled text under extracted/420-lua-src/.
Bytecode is never executed; only decompiled (same LuaJIT decompiler as collect_37).
"""
import concurrent.futures
import hashlib
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import collect_37

SNAP = ROOT / "original" / "20261229-091723"
LUABYTES = SNAP / "luabytes" / "luabytes"
OUT = ROOT / "extracted" / "420-lua-src"
OUT.mkdir(parents=True, exist_ok=True)

SCHEMAS = {
    "modules/configs/excel2json/lua_skill_effect.lua",
    "modules/configs/excel2json/lua_skill_buff.lua",
    "modules/configs/excel2json/lua_skill_behavior.lua",
    "modules/configs/excel2json/lua_skill_behavior_condition.lua",
    "modules/configs/excel2json/lua_buff_act.lua",
    "modules/configs/excel2json/lua_skill_bufftype.lua",
    "modules/configs/excel2json/lua_skill.lua",
    "modules/configs/excel2json/lua_battle.lua",
    "modules/configs/excel2json/lua_monster_group.lua",
    "modules/configs/excel2json/lua_monster.lua",
    "modules/configs/excel2json/lua_monster_skill_template.lua",
    "modules/configs/excel2json/lua_monster_template.lua",
    "modules/configs/excel2json/lua_character.lua",
    "modules/configs/excel2json/lua_fight_const.lua",
    "modules/configs/excel2json/lua_card_deck_const.lua",
    "modules/configs/excel2json/lua_fight_next_round_get_card.lua",
    "modules/configs/excel2json/lua_fight_card_choice.lua",
    "modules/configs/excel2json/lua_rule.lua",
    "modules/configs/excel2json/lua_fight_effect.lua",
}


def wanted(name: str) -> bool:
    return name in SCHEMAS or name.startswith("modules/logic/fight/")


def main() -> None:
    variants = {}
    containers = 0
    records = 0
    for path in sorted(LUABYTES.glob("*.dat")):
        containers += 1
        try:
            chunks = list(collect_37.unpack(path.read_bytes()))
        except Exception:
            continue
        for tag, script in chunks:
            name = collect_37.debug_name(script)
            if not name or not wanted(name):
                continue
            records += 1
            sha = hashlib.sha256(script).hexdigest()
            variants.setdefault(name, {})[sha] = {
                "name": name,
                "container": path.name,
                "tag": tag,
                "script_sha256": sha,
                "size": len(script),
                "script": script,
            }
    selected = {}
    for name, by_sha in sorted(variants.items()):
        item = sorted(by_sha.values(), key=lambda x: (x["container"], x["tag"], x["script_sha256"]))[-1]
        item["variant_count"] = len(by_sha)
        selected[name] = item
    print(f"containers={containers} records={records} modules={len(selected)}", flush=True)

    report = []
    with concurrent.futures.ProcessPoolExecutor(
        max_workers=4, initializer=collect_37.init_worker
    ) as pool:
        jobs = [(item, item["script"]) for item in selected.values()]
        for item, text, log, error in pool.map(collect_37.decompile, jobs, chunksize=8):
            safe = item["name"].replace("/", "__")
            out = OUT / safe
            if text:
                out.write_text(
                    "-- Decompiled client bytecode; not original source.\n"
                    "-- SHA256: " + item["script_sha256"] + "\n" + text,
                    encoding="utf-8",
                )
            report.append(
                {
                    "name": item["name"],
                    "container": item["container"],
                    "tag": item["tag"],
                    "script_sha256": item["script_sha256"],
                    "size": item["size"],
                    "variant_count": item["variant_count"],
                    "output": str(out.relative_to(ROOT)).replace("\\", "/"),
                    "output_bytes": len(text.encode("utf-8")) if text else 0,
                    "error": error,
                }
            )
    (OUT / "manifest.json").write_text(
        json.dumps(
            {
                "version": {"version_name": "4.2.0", "version_code": 190},
                "source": "original/20261229-091723/luabytes/luabytes/",
                "note": "Lua bytecode was not executed; decompiled with project tools/re1999-tools LuaJIT decompiler.",
                "modules": report,
            },
            ensure_ascii=False,
            indent=2,
        )
        + "\n",
        encoding="utf-8",
    )
    errors = [x for x in report if x["error"]]
    print(f"decompiled={len(report)} errors={len(errors)}", flush=True)
    for e in errors[:10]:
        print("ERR", e["name"], e["error"], flush=True)


if __name__ == "__main__":
    main()
