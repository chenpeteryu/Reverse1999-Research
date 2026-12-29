"""Create a portable zip of 4.2.0 character/fight Lua code and mechanics indexes."""
from __future__ import annotations

import hashlib
import json
import pathlib
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
OUT = ROOT / "outputs" / "character-mechanics-420"
ZIP_PATH = OUT / "character-mechanics-lua-420.zip"
CODE_DIRS = [
    ("420-lua-src", ROOT / "extracted" / "420-lua-src"),
    ("420-character-lua-src", ROOT / "extracted" / "420-character-lua-src"),
]
TOP_FILES = [
    "README.md",
    "index.json",
    "character-skill-code-map.json",
    "behavior-legend.json",
    "condition-legend.json",
    "effect-type-dispatch.json",
    "entrypoints.json",
    "code-inventory.json",
    "verification.json",
]


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


members = []
with zipfile.ZipFile(ZIP_PATH, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
    for name in TOP_FILES:
        path = OUT / name
        if not path.exists():
            raise RuntimeError(f"missing top file {path}")
        z.write(path, name)
        members.append({"path": name, "bytes": path.stat().st_size, "sha256": sha256_bytes(path.read_bytes())})
    for prefix, directory in CODE_DIRS:
        if not directory.exists():
            raise RuntimeError(f"missing code directory {directory}")
        for path in sorted(directory.iterdir()):
            if not path.is_file():
                continue
            arcname = prefix + "/" + path.name
            z.write(path, arcname)
            members.append({"path": arcname, "bytes": path.stat().st_size, "sha256": sha256_bytes(path.read_bytes())})
    manifest = json.dumps(
        {
            "version": {"version_name": "4.2.0", "version_code": 190},
            "snapshot": "original/20261229-091723",
            "note": "Decompiled client Lua for local research; bytecode was not executed.",
            "members": members,
        },
        ensure_ascii=False,
        indent=2,
    ).encode("utf-8")
    z.writestr("archive-manifest.json", manifest)

archive = json.loads((OUT / "verification.json").read_text(encoding="utf-8"))
archive.update(
    {
        "archive": str(ZIP_PATH.relative_to(ROOT)).replace("\\", "/"),
        "archiveBytes": ZIP_PATH.stat().st_size,
        "archiveSha256": hashlib.sha256(ZIP_PATH.read_bytes()).hexdigest(),
        "archiveMembers": len(members) + 1,
    }
)
(OUT / "archive.json").write_text(json.dumps(archive, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
print(json.dumps({k: v for k, v in archive.items() if k in ("archive", "archiveBytes", "archiveSha256", "archiveMembers")}, ensure_ascii=False, indent=2))
