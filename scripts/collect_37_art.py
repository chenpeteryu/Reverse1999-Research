"""Snapshot current client metadata and plan/pull character 37 art bundles.

Only public game resource files are read through MuMu ADB. The installed
client and emulator files are never modified.
"""
import argparse
import datetime
import gzip
import hashlib
import json
import pathlib
import re
import subprocess
import sys
from collections import deque

from Crypto.Cipher import AES
from research import ADB, PACKAGE, REMOTE, ROOT, SERIAL, adb, save

ART_OUT = ROOT / "outputs" / "37" / "art"
ART_REPORT = ROOT / "reports" / "latest-37-art.json"
TABLE_SCHEMA_DIR = ROOT / "outputs" / "37" / "config_37"


def sha256_file(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def md5_file(path):
    h = hashlib.md5()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def parse_package_versions(text):
    version_name = re.search(r"versionName=([^\s]+)", text)
    version_code = re.search(r"versionCode=([0-9]+)", text)
    return {
        "version_name": version_name.group(1) if version_name else None,
        "version_code": int(version_code.group(1)) if version_code else None,
    }


def save_manifest(dest):
    manifest = []
    for path in sorted(dest.rglob("*")):
        if path.is_file() and path.name != "manifest.json":
            manifest.append(
                {
                    "path": str(path.relative_to(dest)),
                    "size": path.stat().st_size,
                    "sha256": sha256_file(path),
                }
            )
    save(dest / "manifest.json", manifest)
    return manifest


def snapshot():
    subprocess.run([ADB, "connect", SERIAL], check=True, timeout=30)
    stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    dest = ROOT / "original" / stamp
    dest.mkdir(parents=True)
    package_text = adb("shell", "dumpsys", "package", PACKAGE, timeout=180)
    (dest / "package.txt").write_text(package_text, encoding="utf-8")
    versions = parse_package_versions(package_text)
    (dest / "resource-size.txt").write_text(
        adb("shell", "du", "-sh", REMOTE, timeout=180), encoding="utf-8"
    )
    (dest / "remote-files.txt").write_text(
        adb("shell", "find", REMOTE, "-type", "f", timeout=300), encoding="utf-8"
    )
    adb("pull", "-Z", REMOTE + "/configs", str(dest / "configs"), timeout=600)
    try:
        adb("pull", "-Z", REMOTE + "/localhash", str(dest / "localhash"), timeout=120)
    except RuntimeError as exc:
        (dest / "localhash-error.txt").write_text(str(exc), encoding="utf-8")
    manifest = save_manifest(dest)
    report = {
        "stage": "snapshot",
        "snapshot": str(dest),
        "package": PACKAGE,
        "serial": SERIAL,
        **versions,
        "files": len(manifest),
        "full_resources": False,
        "download_complete": "unverified",
        "note": "Current package/config/manifests only; not a full art snapshot.",
    }
    save(ART_REPORT, report)
    save(ROOT / "reports" / "latest-acquisition.json", report)
    print(json.dumps(report, ensure_ascii=False, indent=2))


def decrypt_tables(snap):
    tables = {}
    for path in sorted((snap / "configs").glob("datacfg_*.dat")):
        raw = path.read_bytes()
        plain = AES.new(
            b"@_#*&Reverse2806                ",
            AES.MODE_CBC,
            b"!_#@2022_Skyfly)",
        ).decrypt(raw[48:])
        obj = json.loads(plain.rstrip(bytes(range(17))))
        for key, value in obj.items():
            tables[key] = json.loads(value)
    return tables


def load_schema(table):
    path = TABLE_SCHEMA_DIR / ("json_" + table + ".json")
    if not path.exists():
        return {}
    data = json.loads(path.read_text(encoding="utf-8"))
    return {k: int(v) - 1 for k, v in data.get("fields_one_based", {}).items()}


def named(row, fields):
    if not fields or len(row) != max(fields.values()) + 1:
        return {}
    return {k: row[i] for k, i in fields.items()}


def load_manifest(snap):
    configs = snap / "configs"
    allmanifest = json.loads(
        gzip.decompress((configs / "allmanifest.dat").read_bytes()).decode("utf-8")
    )
    resinfo = json.loads(
        gzip.decompress((configs / "resinfo.dat").read_bytes()).decode("utf-8")
    )
    metainfo = json.loads(
        gzip.decompress((configs / "metainfo.dat").read_bytes()).decode("utf-8")
    )
    return (
        allmanifest,
        resinfo.get("main", {}).get("common", {}),
        metainfo,
    )


def infer_snapshot(explicit=None):
    if explicit:
        return pathlib.Path(explicit).resolve()
    if ART_REPORT.exists():
        return pathlib.Path(json.loads(ART_REPORT.read_text(encoding="utf-8"))["snapshot"])
    acquisition = json.loads(
        (ROOT / "reports" / "latest-acquisition.json").read_text(encoding="utf-8")
    )
    return pathlib.Path(acquisition["directory"])


def plan(snapshot_arg=None):
    snap = infer_snapshot(snapshot_arg)
    tables = decrypt_tables(snap)
    allmanifest, common, metainfo = load_manifest(snap)
    by_name = {entry["abName"]: entry for entry in allmanifest}
    remote_text = (snap / "remote-files.txt").read_text(encoding="utf-8")
    remote_files = {
        line.strip()[len(REMOTE) + 1 :]
        for line in remote_text.splitlines()
        if line.strip().startswith(REMOTE + "/")
    }
    meta_by_file = {pathlib.PurePosixPath(k).name: v for k, v in metainfo.items()}
    versions = parse_package_versions(
        (snap / "package.txt").read_text(encoding="utf-8", errors="replace")
    )

    char_fields = load_schema("character")
    skin_fields = load_schema("skin")
    character_rows = tables["json_character"][1]
    skin_rows = tables["json_skin"][1]
    characters = [named(row, char_fields) for row in character_rows]
    skins_all = [named(row, skin_fields) for row in skin_rows]
    character = next((row for row in characters if row.get("id") == 3066), None)
    skins = [row for row in skins_all if row.get("characterId") == 3066]
    if character is None or not skins:
        raise RuntimeError("Character 3066 or its skin rows are missing from current config")

    def bundle_info(ab_name, category=None, reason=None):
        physical = hashlib.md5(ab_name.encode("utf-8")).hexdigest() + ".dat"
        res = common.get("bundles/" + physical)
        entry = by_name.get(ab_name)
        return {
            "ab_name": ab_name,
            "physical_file": physical,
            "remote_path": REMOTE + "/bundles/" + physical,
            "remote_present": "bundles/" + physical in remote_files,
            "declared_in_allmanifest": entry is not None,
            "resinfo_size": res.get("size") if res else None,
            "resinfo_md5": res.get("md5") if res else None,
            "resinfo_version": res.get("v") if res else None,
            "metainfo_hash": meta_by_file.get(physical),
            "assets": entry.get("assets", []) if entry else [],
            "direct_dependencies": entry.get("directDependencies", []) if entry else [],
            "category": category,
            "selection_reason": reason,
        }

    model_names = {}

    def add_model(ab_name, reason):
        if ab_name in by_name and ab_name not in model_names:
            model_names[ab_name] = reason

    for skin in skins:
        sid = skin.get("id")
        for field in ("spine", "alternateSpine"):
            value = str(skin.get(field) or "")
            if "/" in value:
                folder = value.split("/", 1)[0]
                add_model("roles/" + folder, f"skin {sid} {field}")
        folder_name = skin.get("folderName")
        if folder_name:
            add_model("live2d/roles/" + str(folder_name), f"skin {sid} folderName")
            story = "rolesstory/rolesprefab/" + str(folder_name)
            add_model(story, f"skin {sid} story prefab")
        params = str(skin.get("skin2dParams") or "")
        if "/" in params:
            add_model("roles_bust/" + params.split("/", 1)[0], f"skin {sid} skin2dParams")

    # A few shared/special 37 bundles are not reachable from skin rows alone.
    for ab_name in sorted(by_name):
        if ab_name.startswith("roles_special/roles_ytm/") and "306601" in ab_name:
            add_model(ab_name, "special 37 role bundle")

    # Explicit effect configuration from the previously indexed 37 tables.
    effect_config_records = {}
    for table, key_field in (
        ("character_motion_effect", "heroResName"),
        ("fight_change_buff_effect_by_skin", "skinId"),
        ("fight_effect_buff_skin", "skinId"),
    ):
        if "json_" + table not in tables:
            continue
        fields = load_schema(table)
        rows = [named(row, fields) for row in tables["json_" + table][1]]
        if table == "fight_change_buff_effect_by_skin":
            rows = [row for row in rows if row.get("skinId") in {s.get("id") for s in skins}]
        elif table == "fight_effect_buff_skin":
            rows = [row for row in rows if row.get("skinId") in {s.get("id") for s in skins}]
        elif table == "character_motion_effect":
            rows = [
                row
                for row in rows
                if any(str(row.get(k, "")).startswith(str(s.get("id")) + "_37") for s in skins for k in ("heroResName",))
                or "37_" in " ".join(str(v) for v in row.values())
            ]
        effect_config_records[table] = rows

    effect_names = set()
    for ab_name in by_name:
        if ab_name.startswith("effects/prefabs/") and re.search(
            r"(^|[^0-9])(37|3066)([^0-9]|$)", ab_name, re.IGNORECASE
        ):
            effect_names.add(ab_name)
    for table, rows in effect_config_records.items():
        for row in rows:
            for field in ("effectPath", "changedPath"):
                value = str(row.get(field) or "")
                if "/" in value:
                    effect_names.add("effects/prefabs/" + value.split("/", 1)[0])
    effect_names = {name for name in effect_names if name in by_name}

    # Shared bundles that contain explicit 37 effects/timelines. These are
    # catalogued from allmanifest without requiring a pull.
    shared_effect_records = {}
    for ab_name in ("effects/effects_share", "effects/cameraanim", "rolestimeline"):
        entry = by_name.get(ab_name)
        if not entry:
            continue
        selected_assets = [
            asset
            for asset in entry.get("assets", [])
            if re.search(r"(^|[^0-9])(37|3066)([^0-9]|$)", asset, re.IGNORECASE)
        ]
        shared_effect_records[ab_name] = {
            **bundle_info(ab_name, "shared_effect_record", "explicit 37 assets"),
            "matching_assets": selected_assets,
            "total_assets": len(entry.get("assets", [])),
        }

    def resolve_dependency(dependency):
        candidates = [dependency]
        if dependency.endswith(".dat"):
            candidates.insert(0, dependency[:-4])
        for candidate in candidates:
            if candidate in by_name:
                return candidate
        return None

    def closure(names):
        seen = set(names)
        queue = deque(names)
        edges = []
        unresolved = []
        while queue:
            current = queue.popleft()
            for dependency in by_name.get(current, {}).get("directDependencies", []):
                target = resolve_dependency(dependency)
                edges.append(
                    {"from": current, "declared": dependency, "resolved_ab_name": target}
                )
                if target is None:
                    unresolved.append({"from": current, "declared": dependency})
                elif target not in seen:
                    seen.add(target)
                    queue.append(target)
        return seen, edges, unresolved

    model_closure, model_edges, model_unresolved = closure(sorted(model_names))
    effect_closure, effect_edges, effect_unresolved = closure(sorted(effect_names))

    bundles = {}
    for ab_name in sorted(model_closure | effect_names):
        if ab_name in model_names:
            category = "model_or_live2d"
            reason = model_names[ab_name]
        elif ab_name in effect_names:
            category = "effect_prefab"
            reason = "explicit 37 effect bundle"
        else:
            category = "model_dependency"
            reason = "transitive dependency of character 37 model bundle"
        bundles[ab_name] = bundle_info(ab_name, category, reason)
    for ab_name, record in shared_effect_records.items():
        bundles[ab_name] = {
            **record,
            "category": "shared_effect_record",
            "selection_reason": "shared bundle with explicit 37 assets (record only)",
        }

    # Record all other 37-related manifest entries so later work can discover
    # story/UI/room assets without conflating them with battle models.
    target_rx = re.compile(r"(306601|306602|306603|306604|306605|30660001|37_)")
    other_hits = []
    for entry in allmanifest:
        name = entry["abName"]
        if name in bundles:
            continue
        matched = [a for a in entry.get("assets", []) if target_rx.search(a)]
        if name.startswith(("effects/prefabs/",)) and re.search(
            r"(^|[^0-9])(37|3066)([^0-9]|$)", name, re.IGNORECASE
        ):
            other_hits.append({"ab_name": name, "reason": "37 effect name", "assets": matched[:40]})
        elif name.startswith(("roles/", "roles_special/", "rolesstory/", "live2d/roles/", "roles_bust/")):
            if any("3066" in a or "37" in a for a in matched):
                other_hits.append({"ab_name": name, "reason": "37 role/UI asset mention", "assets": matched[:20]})

    plan_data = {
        "stage": "plan",
        "snapshot": str(snap),
        "package": PACKAGE,
        **versions,
        "character_id": 3066,
        "character": character,
        "skins": skins,
        "skin_schema_source": "outputs/37/config_37/json_skin.json (4.0.0 fields; row-width checked)",
        "model_bundle_names": sorted(model_names),
        "model_closure_names": sorted(model_closure),
        "effect_bundle_names": sorted(effect_names),
        "effect_closure_names": sorted(effect_closure),
        "model_dependency_edges": model_edges,
        "model_unresolved_dependencies": model_unresolved,
        "effect_dependency_edges": effect_edges,
        "effect_unresolved_dependencies": effect_unresolved,
        "effect_config_records": effect_config_records,
        "shared_effect_records": shared_effect_records,
        "other_37_manifest_hits": other_hits,
        "bundles": bundles,
        "notes": [
            "Physical bundle filename is md5(abName) + .dat.",
            "Effect entries are manifest/config records only; no effect rendering is attempted.",
            "Size/md5 fields come from resinfo; metainfo hash is a build-time value.",
        ],
    }
    ART_OUT.mkdir(parents=True, exist_ok=True)
    save(ART_OUT / "bundle-plan.json", plan_data)
    report = {
        "stage": "plan",
        "snapshot": str(snap),
        **versions,
        "skins": len(skins),
        "model_bundles": len(model_names),
        "model_closure_bundles": len(model_closure),
        "effect_bundles": len(effect_names),
        "shared_effect_bundles": len(shared_effect_records),
        "other_37_manifest_hits": len(other_hits),
        "plan": str(ART_OUT / "bundle-plan.json"),
    }
    save(ART_REPORT, {**report, "last_snapshot": str(snap)})
    print(json.dumps(report, ensure_ascii=False, indent=2))


def pull(snapshot_arg=None, include_live2d=False, include_effects=False):
    snap = infer_snapshot(snapshot_arg)
    plan_path = ART_OUT / "bundle-plan.json"
    plan_data = json.loads(plan_path.read_text(encoding="utf-8"))
    if pathlib.Path(plan_data["snapshot"]).resolve() != snap.resolve():
        raise RuntimeError("bundle-plan.json belongs to another snapshot; run plan first")
    # Resolve only what is reachable from the selected root bundles. Live2D
    # bundles pull in large shared effect/scene closures, so they are opt-in.
    roots = {
        name
        for name in plan_data["model_bundle_names"]
        if include_live2d or not name.startswith("live2d/")
    }
    adjacency = {}
    for edge in plan_data.get("model_dependency_edges", []):
        target = edge.get("resolved_ab_name")
        if target:
            adjacency.setdefault(edge["from"], []).append(target)
    names = set(roots)
    queue = deque(roots)
    while queue:
        current = queue.popleft()
        for target in adjacency.get(current, []):
            if target not in names:
                names.add(target)
                queue.append(target)
    if include_effects:
        names |= set(plan_data["effect_bundle_names"])
    records = []
    bundles_dir = snap / "bundles"
    bundles_dir.mkdir(parents=True, exist_ok=True)
    for index, ab_name in enumerate(sorted(names), 1):
        info = plan_data["bundles"][ab_name]
        if not info.get("remote_present"):
            records.append({**info, "status": "not_remote_present"})
            continue
        dest = bundles_dir / info["physical_file"]
        if not dest.exists() or (info.get("resinfo_md5") and md5_file(dest) != info["resinfo_md5"]):
            adb("pull", "-Z", info["remote_path"], str(dest), timeout=300)
        actual_md5 = md5_file(dest)
        records.append(
            {
                **info,
                "local_path": str(dest.relative_to(ROOT)),
                "actual_md5": actual_md5,
                "actual_sha256": sha256_file(dest),
                "actual_size": dest.stat().st_size,
                "md5_matches_resinfo": bool(info.get("resinfo_md5") and actual_md5 == info["resinfo_md5"]),
                "size_matches_resinfo": bool(info.get("resinfo_size") and dest.stat().st_size == info["resinfo_size"]),
                "status": "pulled",
            }
        )
        if index % 10 == 0:
            print(f"Pulled {index}/{len(names)}", flush=True)
    save(ART_OUT / "pulled-bundles.json", records)
    manifest = save_manifest(snap)
    report = {
        "stage": "pull",
        "snapshot": str(snap),
        "requested": len(names),
        "pulled": sum(r["status"] == "pulled" for r in records),
        "md5_mismatches": sum(r.get("md5_matches_resinfo") is False for r in records),
        "size_mismatches": sum(r.get("size_matches_resinfo") is False for r in records),
        "manifest_files": len(manifest),
        "pulled_manifest": str(ART_OUT / "pulled-bundles.json"),
    }
    save(ART_REPORT, {**report, "last_snapshot": str(snap)})
    print(json.dumps(report, ensure_ascii=False, indent=2))


def main():
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("snapshot")
    p_plan = sub.add_parser("plan")
    p_plan.add_argument("--snapshot")
    p_pull = sub.add_parser("pull")
    p_pull.add_argument("--snapshot")
    p_pull.add_argument("--include-live2d", action="store_true")
    p_pull.add_argument("--include-effects", action="store_true")
    args = parser.parse_args()
    if args.command == "snapshot":
        snapshot()
    elif args.command == "plan":
        plan(args.snapshot)
    elif args.command == "pull":
        pull(args.snapshot, args.include_live2d, args.include_effects)


if __name__ == "__main__":
    main()
