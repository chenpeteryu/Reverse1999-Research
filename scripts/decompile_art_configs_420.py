"""Decompile selected 4.2.0 Lua data/schema modules for art mapping (no Lua execution)."""
import hashlib
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import collect_37

SNAP = ROOT / "original" / "20261229-091723"
LUABYTES = SNAP / "luabytes" / "luabytes"
OUT = ROOT / "outputs" / "art-assets" / "4.2.0-190" / "lua"
OUT.mkdir(parents=True, exist_ok=True)

TARGETS = {
    "configs/character_motion_effect_config.lua",
    "configs/character_motion_effect_animator_config.lua",
    "configs/character_motion_effect_layer_config.lua",
    "configs/character_motion_special_config.lua",
    "configs/fight_card_skin_show_config.lua",
    "configs/fight_card_choice_config.lua",
    "configs/fight_card_footnote_config.lua",
    "modules/configs/excel2json/lua_character_motion_effect.lua",
    "modules/configs/excel2json/lua_character_motion_effect_animator.lua",
    "modules/configs/excel2json/lua_fight_card_skin_show.lua",
}

variants = {}
for path in sorted(LUABYTES.glob("*.dat")):
    try:
        chunks = list(collect_37.unpack(path.read_bytes()))
    except Exception:
        continue
    for tag, script in chunks:
        name = collect_37.debug_name(script)
        if name in TARGETS:
            sha = hashlib.sha256(script).hexdigest()
            variants.setdefault(name, {})[sha] = {
                "name": name,
                "container": path.name,
                "tag": tag,
                "script_sha256": sha,
                "size": len(script),
                "script": script,
            }

wanted_names = []
selected = {}
for name, by_sha in sorted(variants.items()):
    item = sorted(by_sha.values(), key=lambda x: (x["container"], x["tag"], x["script_sha256"]))[-1]
    item["variant_count"] = len(by_sha)
    selected[name] = item
missing = sorted(TARGETS - set(selected))
if missing:
    raise RuntimeError(f"Missing target Lua modules in luabytes: {missing}")

collect_37.init_worker()
report = []
for name, item in sorted(selected.items()):
    _, text, log, error = collect_37.decompile((item, item["script"]))
    if error:
        raise RuntimeError(f"Decompile failed for {name}: {error}")
    safe = name.replace("/", "__")
    out = OUT / safe
    out.write_text(text, encoding="utf-8")
    report.append(
        {
            "name": name,
            "container": item["container"],
            "tag": item["tag"],
            "script_sha256": item["script_sha256"],
            "size": item["size"],
            "variant_count": item["variant_count"],
            "output": str(out.relative_to(ROOT)).replace("\\", "/"),
            "output_bytes": len(text.encode("utf-8")),
            "error": error,
        }
    )
    print(name, "bytes", len(text.encode("utf-8")), flush=True)

(OUT / "manifest.json").write_text(
    json.dumps(
        {
            "version": {"version_name": "4.2.0", "version_code": 190},
            "source": "original/20261229-091723/luabytes/luabytes/",
            "note": "Lua bytecode was not executed; only decompiled table literals are parsed downstream.",
            "modules": report,
        },
        ensure_ascii=False,
        indent=2,
    )
    + "\n",
    encoding="utf-8",
)
