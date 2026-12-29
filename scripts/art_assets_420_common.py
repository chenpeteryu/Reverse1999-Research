"""Shared helpers for 4.2.0/190 art asset planning, pulling and extraction.

All paths are resolved from the repository root. The source snapshot is read-only
except for newly pulled raw bundles and the regenerated snapshot manifest.
"""
from __future__ import annotations

import gzip
import hashlib
import json
import pathlib
import re
import subprocess
from collections import deque

ROOT = pathlib.Path(__file__).resolve().parents[1]
SNAPSHOT = ROOT / "original" / "20261229-091723"
CONFIGS = SNAPSHOT / "configs"
TABLES = ROOT / "extracted" / "420-configs" / "tables"
CHARACTERS = ROOT / "database" / "characters" / "4.2.0-190"
ART_OUT = ROOT / "outputs" / "art-assets" / "4.2.0-190"
EXTRACTED = ROOT / "extracted" / "art-assets" / "4.2.0-190"
REPORT = ROOT / "reports" / "art-assets-420.json"

ADB = r"D:\Program Files\Netease\MuMu\nx_main\adb.exe"
SERIAL = "127.0.0.1:16384"
PACKAGE = "com.shenlan.m.reverse1999.bilibili"
REMOTE = f"/sdcard/Android/data/{PACKAGE}/files/ResLib/Android"
EXPECTED_VERSION_NAME = "4.2.0"
EXPECTED_VERSION_CODE = 190


def save_json(path: pathlib.Path, value) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(
        json.dumps(value, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )


def load_json(path: pathlib.Path):
    return json.loads(path.read_text(encoding="utf-8"))


def sha256_file(path: pathlib.Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def md5_file(path: pathlib.Path) -> str:
    h = hashlib.md5()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def safe_name(name: str) -> str:
    name = re.sub(r'[<>:"/\\|?*\x00-\x1f]', "_", str(name))
    return name.strip(" .") or "unnamed"


def bundle_physical(ab_name: str) -> str:
    return hashlib.md5(ab_name.encode("utf-8")).hexdigest() + ".dat"


def load_manifest():
    manifest = json.loads(
        gzip.decompress((CONFIGS / "allmanifest.dat").read_bytes()).decode("utf-8")
    )
    resinfo = json.loads(
        gzip.decompress((CONFIGS / "resinfo.dat").read_bytes()).decode("utf-8")
    )
    common = resinfo.get("main", {}).get("common", {})
    by_name = {entry["abName"]: entry for entry in manifest}
    return manifest, common, by_name


def load_remote_files() -> set[str]:
    text = (SNAPSHOT / "remote-files.txt").read_text(encoding="utf-8", errors="replace")
    prefix = REMOTE + "/"
    return {line.strip()[len(prefix):] for line in text.splitlines() if line.strip().startswith(prefix)}


def load_table_rows(name: str) -> list[dict]:
    doc = load_json(TABLES / name)
    return [row["values"] for row in doc["rows"]]


def resolve_dependency(dependency: str, by_name: dict) -> str | None:
    candidates = [dependency]
    if dependency.endswith(".dat"):
        candidates.insert(0, dependency[:-4])
    for candidate in candidates:
        if candidate in by_name:
            return candidate
    return None


def parse_version() -> dict:
    text = (SNAPSHOT / "package.txt").read_text(encoding="utf-8", errors="replace")
    version = re.search(r"versionName=([^\s]+)", text)
    code = re.search(r"versionCode=([0-9]+)", text)
    if not version or not code:
        raise RuntimeError("Could not parse package version from snapshot package.txt")
    result = {"version_name": version.group(1), "version_code": int(code.group(1))}
    if (
        result["version_name"] != EXPECTED_VERSION_NAME
        or result["version_code"] != EXPECTED_VERSION_CODE
    ):
        raise RuntimeError(f"Unexpected snapshot version: {result}")
    return result


_LOCALHASH_CACHE = None


def _localhash():
    global _LOCALHASH_CACHE
    if _LOCALHASH_CACHE is None:
        try:
            _LOCALHASH_CACHE = load_json(SNAPSHOT / "localhash")
        except Exception:
            _LOCALHASH_CACHE = {}
    return _LOCALHASH_CACHE


def bundle_metadata(ab_name: str, by_name: dict, common: dict, remote_files: set[str]) -> dict:
    entry = by_name.get(ab_name)
    if entry is None:
        raise RuntimeError(f"Missing allmanifest entry: {ab_name}")
    physical = bundle_physical(ab_name)
    res = common.get("bundles/" + physical)
    if res is None:
        # 4.2.0 resinfo may omit unchanged bundles; fall back to localhash.
        localhash = _localhash()
        local_md5 = localhash.get("bundles/" + physical) if isinstance(localhash, dict) else None
        if local_md5:
            res = {"md5": local_md5, "size": None, "v": None}
    if res is None:
        res = {"md5": None, "size": None, "v": None}
    return {
        "ab_name": ab_name,
        "physical_file": physical,
        "remote_path": REMOTE + "/bundles/" + physical,
        "remote_present": ("bundles/" + physical) in remote_files,
        "resinfo_size": res.get("size"),
        "resinfo_md5": res.get("md5"),
        "resinfo_version": res.get("v"),
        "assets_count": len(entry.get("assets", [])),
        "direct_dependencies": entry.get("directDependencies", []),
    }


def adb(*args, timeout=600):
    proc = subprocess.run(
        [ADB, "-s", SERIAL, *args],
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        timeout=timeout,
    )
    if proc.returncode:
        raise RuntimeError((proc.stderr or proc.stdout).strip())
    return proc.stdout


def find_raw_bundle(physical: str) -> pathlib.Path:
    return SNAPSHOT / "bundles" / physical


def close_bundle_closure(root_names: list[str], by_name: dict) -> list[str]:
    seen = set(root_names)
    queue = deque(root_names)
    order = []
    while queue:
        current = queue.popleft()
        entry = by_name.get(current)
        if entry is None:
            continue
        order.append(current)
        for dep in entry.get("directDependencies", []):
            target = resolve_dependency(dep, by_name)
            if target and target not in seen:
                seen.add(target)
                queue.append(target)
    return order
