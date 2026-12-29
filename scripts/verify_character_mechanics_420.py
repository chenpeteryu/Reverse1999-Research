"""Verify decompiled 4.2.0 character/fight code files and mechanics index."""
from __future__ import annotations

import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
OUT = ROOT / "outputs" / "character-mechanics-420"
FIGHT = ROOT / "extracted" / "420-lua-src"
CHAR = ROOT / "extracted" / "420-character-lua-src"

problems = []
checked = 0
for label, src in (("fight", FIGHT), ("character", CHAR)):
    manifest = json.loads((src / "manifest.json").read_text(encoding="utf-8"))
    for item in manifest.get("modules", []):
        if item.get("error"):
            problems.append(f"{label}: decompile error {item.get('name')}: {item.get('error')}")
            continue
        out = item.get("output")
        if not out:
            problems.append(f"{label}: missing output path for {item.get('name')}")
            continue
        path = ROOT / out
        if not path.exists():
            problems.append(f"{label}: missing output file {out}")
            continue
        header = (
            "-- Decompiled client bytecode; not original source.\n"
            "-- SHA256: " + item.get("script_sha256", "") + "\n"
        ).encode("utf-8")
        data = path.read_bytes().replace(b"\r\n", b"\n")
        if not data.startswith(header):
            problems.append(f"{label}: header mismatch {out}")
        elif item.get("output_bytes") is not None:
            body = data[len(header):]
            if len(body) != item["output_bytes"]:
                problems.append(
                    f"{label}: normalized size mismatch {out}: {len(body)} != {item['output_bytes']}"
                )
        checked += 1

index_doc = json.loads((OUT / "index.json").read_text(encoding="utf-8"))
sm = index_doc.get("skillMapping", {})
for key in ("effectsMissing", "behaviorUnresolved", "conditionUnresolved"):
    if sm.get(key, 0) != 0:
        problems.append(f"skill mapping {key} = {sm.get(key)}")
if sm.get("characters") != 145:
    problems.append(f"expected 145 characters, got {sm.get('characters')}")

entry_doc = json.loads((OUT / "entrypoints.json").read_text(encoding="utf-8"))
for entry in entry_doc.get("entrypoints", []):
    if not entry.get("available") or not entry.get("sourcePath"):
        problems.append(f"entrypoint unavailable: {entry.get('module')}")
    elif not (ROOT / entry["sourcePath"]).exists():
        problems.append(f"entrypoint source missing: {entry['sourcePath']}")

result = {
    "ok": not problems,
    "problems": problems,
    "checkedModules": checked,
    "fightModules": len(json.loads((FIGHT / "manifest.json").read_text(encoding="utf-8")).get("modules", [])),
    "characterModules": len(json.loads((CHAR / "manifest.json").read_text(encoding="utf-8")).get("modules", [])),
    "charactersMapped": sm.get("characters"),
    "skillOccurrences": sm.get("skillOccurrences"),
    "uniqueSkillIds": sm.get("uniqueSkillIds"),
    "uniqueEffectIds": sm.get("uniqueEffectIds"),
    "behaviorOccurrences": sm.get("behaviorOccurrences"),
    "conditionOccurrences": sm.get("conditionOccurrences"),
    "entrypoints": len(entry_doc.get("entrypoints", [])),
}
(OUT / "verification.json").write_text(
    json.dumps(result, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
)
print(json.dumps(result, ensure_ascii=False, indent=2))
if problems:
    sys.exit(1)
