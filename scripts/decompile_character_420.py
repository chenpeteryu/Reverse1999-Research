"""Decompile 4.2.0/190 character logic, config schemas and SkillHelper.

Read-only against original/; writes decompiled text under
extracted/420-character-lua-src/. Bytecode is never executed.
"""
from __future__ import annotations

import concurrent.futures
import hashlib
import json
import pathlib
import sys
import time

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import collect_37

SNAP = ROOT / "original" / "20261229-091723"
LUABYTES = SNAP / "luabytes" / "luabytes"
OUT = ROOT / "extracted" / "420-character-lua-src"
OUT.mkdir(parents=True, exist_ok=True)

EXACT = {"modules/common/others/SkillHelper.lua"}
PREFIXES = ("modules/logic/character/", "modules/configs/excel2json/")


def wanted(name: str) -> bool:
    return name in EXACT or name.startswith(PREFIXES)


def category(name: str) -> str:
    if name.startswith("modules/logic/character/"):
        return "character_logic"
    if name.startswith("modules/configs/excel2json/"):
        return "config_schema"
    return "helper"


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
        item = sorted(
            by_sha.values(),
            key=lambda x: (x["container"], x["tag"], x["script_sha256"]),
        )[-1]
        item["variant_count"] = len(by_sha)
        selected[name] = item
    print(
        f"containers={containers} target_records={records} unique_modules={len(selected)}",
        flush=True,
    )

    report = []
    started = time.time()
    with concurrent.futures.ProcessPoolExecutor(
        max_workers=4, initializer=collect_37.init_worker
    ) as pool:
        jobs = [(item, item["script"]) for item in selected.values()]
        for index, (item, text, log, error) in enumerate(
            pool.map(collect_37.decompile, jobs, chunksize=8), 1
        ):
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
                    "category": category(item["name"]),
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
            if index % 250 == 0 or index == len(jobs):
                print(
                    f"decompiled {index}/{len(jobs)} elapsed={time.time()-started:.1f}s",
                    flush=True,
                )

    counts = {}
    for item in report:
        counts[item["category"]] = counts.get(item["category"], 0) + 1
    errors = [item for item in report if item["error"]]
    manifest = {
        "version": {"version_name": "4.2.0", "version_code": 190},
        "source": "original/20261229-091723/luabytes/luabytes/",
        "note": (
            "Lua bytecode was not executed; decompiled with project "
            "tools/re1999-tools LuaJIT decompiler."
        ),
        "module_count": len(report),
        "categories": counts,
        "error_count": len(errors),
        "modules": report,
    }
    (OUT / "manifest.json").write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )
    print(
        f"decompiled={len(report)} errors={len(errors)} categories={counts}",
        flush=True,
    )
    for item in errors[:10]:
        print("ERR", item["name"], item["error"], flush=True)


if __name__ == "__main__":
    main()
