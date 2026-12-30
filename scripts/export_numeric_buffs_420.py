"""Create the local numeric buff catalog. No client files are distributed."""
import csv
import json
from pathlib import Path
from lua_literal import parse_return_table_text

ROOT = Path(__file__).resolve().parents[1]
ATTR = {102: "attack", 103: "defense", 104: "mdefense", 201: "crit",
        202: "critResist", 203: "critDamage", 204: "critDefense",
        205: "damage", 206: "reduction", 213: "penetration", 214: "spellPower",
        217: "genesis", 233: "restraint"}

# Reviewed policies for this version. Do not interpret localized text at runtime.
POLICIES = {}


def policy(mode, cap, *ids):
    for buff in ids:
        assert buff not in POLICIES
        POLICIES[buff] = (mode, cap)


policy("independent", 0, 7111,303901,305301,305401,30161,30710121,7121,8300302,
       311602434,9270208,31270301,31270303,31270305,31270307,31270308)
policy("independent", 3, 307021602,307021625)
policy("independent", 4, 31130121,31130129)
policy("independent", 5, 30521,30530202,30532202,30535202)
policy("independent", 7, 30530203,30530204)
policy("independent", 10, 31280114)
policy("independent", 15, 30770141)
policy("independent", 20, 102411203,108270002,31350151)
policy("independent", 30, 31100111)
policy("independent", 40, 31100112)
policy("refresh", 0, 11310121,3180012,13010013,9290613,9290614,231020163,
       2140011,222001711,817002002,106325103,31100283,5140024,1271001441,
       13040061,215101501,215101502,2160030,117361043,5170005,11830041,
       342440040,342440230,72540429,7253541,7253542,7254032,7254034,6255510,
       9291003,106315004,307020001,307020025)
policy("refresh", 2, 303004023)
policy("refresh", 3, *range(434511,434516))
policy("refresh", 4, 81801031,231020112)
policy("refresh", 5, 102013001,6295055,6210743,6240532,12841011,6305004,82906111,106315010,103374116)
policy("refresh", 8, 6295056)
policy("refresh", 10, 4130025,6200501,6270553,6210603,6210619,6295101,9290321,106315011,23340000,118353081)
policy("refresh", 12, 30830161,*range(434121,434126))
policy("refresh", 15, 6305024)
policy("refresh", 20, 6270555,104335013)
policy("refresh", 50, 103336081)
policy("extend", 0, 31410201,31470003,31472003,31590006,315900061,31592006,315920061,31595006,315950061)


def read_types():
    """Read the includeTypes column from the same version as skill_buff."""
    import collect_37 as worker
    import export_characters_420 as export
    worker.WORK = ROOT / "work/r103"
    worker.WORK.mkdir(parents=True, exist_ok=True)
    worker.init_worker()
    import ljd.rawdump.parser as parser
    module = "configs/skill_bufftype_config.lua"
    previous = export.ALL_TARGET_MODULES
    try:
        export.ALL_TARGET_MODULES = {module}
        worker.workerfile.write_bytes(export.find_script_candidates()[module]["script"])
    finally:
        export.ALL_TARGET_MODULES = previous
    _, proto = parser.parse(str(worker.workerfile),
                            lambda h: worker.ljmain.set_luajit_version(2.1 if h.version == 2 else 2.0))
    rows = [x.array for x in proto.constants.complex_constants if hasattr(x, "array")]
    return {r[1]: r[4] for r in rows if len(r) > 11 and isinstance(r[1], int) and isinstance(r[4], str)}


def parse(row, permanent, types):
    turns = int(row["duringTime"] or 0)
    if turns < 0 or (turns == 0 and int(row["id"]) not in permanent) or not row["typeId"]:
        return None
    modifiers = {}
    for item in row["features"].split("|"):
        parts = item.split("#")
        if len(parts) != 3 or parts[0] != "100" or not parts[1].isdigit():
            return None
        key = ATTR.get(int(parts[1]))
        if not key or not parts[2].lstrip("-").isdigit():
            return None
        modifiers[key] = modifiers.get(key, 0) + int(parts[2]) / 1000
    if not all(v > 0 for v in modifiers.values()) and not all(v < 0 for v in modifiers.values()):
        return None
    include = types.get(int(row["typeId"]), "").split("#")
    # FightSkillBuffMgr.buffIsStackerBuff recognizes these includeTypes.
    mode = "refresh" if include[0] in {"10","12","14","15"} else "replace"
    cap = int(include[1]) if len(include) > 1 and include[1].isdigit() else 0
    mode, override = POLICIES.get(int(row["id"]), (mode, 0))
    cap = (override or cap) if mode in {"refresh","independent"} else 0
    return dict(name=row["name"], group=int(row["typeId"]), turns=turns, modifiers=modifiers,
                negative=next(iter(modifiers.values())) < 0, stacking=mode, cap=cap)


def main():
    types = read_types()
    assert types[31100111] == "10#30" and types[31100121] == "2"
    source = ROOT / "extracted/420-configs-lua/configs__skill_buff_config.lua"
    raw = parse_return_table_text(source.read_text(encoding="utf8").split("\n", 2)[2].strip())
    # Lua fields 6 and 7 are duringTime and effectCount. Zero duration alone is ambiguous.
    permanent = {r[0] for r in raw if isinstance(r, list) and len(r) >= 7 and r[5] == r[6] == 0}
    table = {}
    groups = {}
    with (ROOT / "outputs/buff-mechanics-420/buff_classification.csv").open(encoding="utf-8-sig", newline="") as f:
        for row in csv.DictReader(f):
            buff = parse(row, permanent, types)
            if buff:
                if buff["turns"] == 0:
                    buff["count"] = 0
                # Explicit coexistence exceptions retain their own type.
                if row["id"] not in {"7253532", "7253533"} and row["name"]:
                    buff["group"] = groups.setdefault(row["name"], int(row["id"]))
                else:
                    buff["group"] = int(row["id"])
                table[row["id"]] = buff
    assert table["7111"]["stacking"] == "independent" and table["30239006"]["modifiers"] == {"penetration": .1}
    path = ROOT / "app/data/modifiers/buffs.json"
    path.parent.mkdir(exist_ok=True)
    path.write_text(json.dumps(table, indent=2), encoding="utf8")
    print(len(table), path)


if __name__ == "__main__":
    main()
