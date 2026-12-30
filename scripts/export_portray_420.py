"""Build local-only portrayal deltas from 4.2.0 / 190 client constants."""
import json
import re
from pathlib import Path

import collect_37 as worker
import export_characters_420 as export

ROOT = Path(__file__).resolve().parents[1]


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def constants():
    worker.WORK = ROOT / "work/r101"
    worker.WORK.mkdir(parents=True, exist_ok=True)
    worker.init_worker()
    import ljd.rawdump.parser as parser
    skills, effects = {}, {}
    for module, source in export.find_script_candidates().items():
        skill = module == "configs/skill_config.lua"
        if not skill and not module.startswith("configs/skill_effect_config_"):
            continue
        worker.workerfile.write_bytes(source["script"])
        _, proto = parser.parse(str(worker.workerfile),
                                lambda h: worker.ljmain.set_luajit_version(2.1 if h.version == 2 else 2.0))
        for table in proto.constants.complex_constants:
            row = getattr(table, "array", [])
            if len(row) > (8 if skill else 18) and isinstance(row[1], int):
                if skill:
                    skills[row[1]] = row[8]
                else:
                    effects[row[1]] = (row[17], row[18], row[13])
    return skills, effects


def main():
    heroes = {d["numericId"]: d for d in map(read, (ROOT / "database/characters/4.2.0-190").glob("character_*.json"))}
    skills, effects = constants()
    output = {}
    rows = read(ROOT / "extracted/420-configs/tables/skill_ex_level_config.json")["rows"]
    for record in sorted(rows, key=lambda x: x["raw"][:2]):
        hero, level, _, _, desc, _, _, first, second, ritual, passive, *_ = record["raw"]
        d = heroes[hero]
        key = "character.37" if hero == 3066 else d["id"]
        tiers = output.setdefault(key, [])
        assert len(tiers) + 1 == level
        rates, variants = {}, {}
        for group, ids in zip(("active_1", "active_2", "unique"), (first, second, ritual)):
            if not ids or hero == 3120:  # transformed deck lacks a stable base mapping
                continue
            base = sorted((s for s in d["skills"] if s["group"] == group), key=lambda s: s["rank"])
            replacements = list(map(int, str(ids).split(",")[0].split("|")))
            assert len(base) == len(replacements), (key, group, ids)
            for s, new in zip(base, replacements):
                old = s["id"]
                variants[str(old)] = new
                before, after = (effects[skills[i]] for i in (old, new))
                if before[0] and after[0] and before[1:] == after[1:]:
                    rates[str(old)] = after[0]
        for pair in filter(None, passive.split("|")):
            old, new = pair.split("#")
            variants[old] = int(new)
        desc = re.sub(r"<[^>]+>", "", desc)
        for i, label in enumerate(("被动", "咒语一", "咒语二", "仪式")):
            desc = desc.replace(f"▩{i}%s", label + " · ")
        desc = re.sub(r"▩(\d+)%s", r"技能 \1 · ", desc)
        tiers.append(dict(description=desc, variants=variants, rates=rates))
    assert len(output) == len(heroes) and all(len(t) == 5 for t in output.values())
    path = ROOT / "app/data/modifiers/portray.json"
    path.parent.mkdir(exist_ok=True)
    path.write_text(json.dumps(output, ensure_ascii=False), encoding="utf8")
    print(len(output), len(rows), path)


if __name__ == "__main__":
    main()
