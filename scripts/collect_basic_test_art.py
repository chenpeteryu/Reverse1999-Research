"""Snapshot 4.2.0 metadata and pull enemy/stage art bundles for the basic test.

All device access is read-only ADB to the game's public resource directory.
Raw bundles are stored under original/<new snapshot>/bundles and never edited.
"""
from __future__ import annotations

import argparse
import datetime
import gzip
import hashlib
import json
import pathlib
import re
import subprocess
from collections import deque

from research import ADB, PACKAGE, REMOTE, ROOT, SERIAL, adb, save

ART_OUT = ROOT / "outputs" / "basic-test" / "art"
ACQUISITION_REPORT = ROOT / "reports" / "latest-acquisition.json"
FALLBACK_SNAPSHOT = ROOT / "original" / "20261228-214032"
EXPECTED_VERSION_NAME = "4.2.0"
EXPECTED_VERSION_CODE = 190

ROOTS = {
    "enemy_model": {
        "ab_name": "roles/v2a2_640123_hd",
        "asset_contains": "",
        "reason": "json_monster_skin[640123].spine = v2a2_640123_hd/640123_hd",
    },
    "enemy_headicon": {
        "ab_name": "singlebg/headicon_monster",
        "asset_contains": "640123",
        "reason": "json_monster_skin[640123].headIcon = 640123",
    },
    "scene": {
        "ab_name": "scenes/v2a2_m_s254_dwehyl",
        "asset_contains": "",
        "reason": "json_scene_level[25401].resName = v2a2_m_s254_dwehyl",
    },
    "chapter_pic": {
        "ab_name": "singlebg/dungeon_basics",
        "asset_contains": "pic_108",
        "reason": "json_chapter[108].chapterpic = pic_108",
    },
    "chapter_pic_locked": {
        "ab_name": "singlebg/dungeon",
        "asset_contains": "pic_108",
        "reason": "json_chapter[108].chapterpic = pic_108 (lock variant bundle)",
    },
}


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


def parse_versions(package_text: str) -> dict:
    v = re.search(r"versionName=([^\s]+)", package_text)
    c = re.search(r"versionCode=([0-9]+)", package_text)
    if not v or not c:
        raise RuntimeError("Could not parse package version")
    return {"version_name": v.group(1), "version_code": int(c.group(1))}


def write_snapshot_manifest(snap: pathlib.Path) -> list[dict]:
    entries = []
    for path in sorted(snap.rglob("*")):
        if path.is_file() and path.name != "manifest.json":
            entries.append(
                {
                    "path": path.relative_to(snap).as_posix(),
                    "size": path.stat().st_size,
                    "sha256": sha256_file(path),
                }
            )
    save(snap / "manifest.json", entries)
    return entries


def snapshot() -> None:
    subprocess.run([ADB, "connect", SERIAL], check=True, timeout=30)
    package_text = adb("shell", "dumpsys", "package", PACKAGE, timeout=180)
    versions = parse_versions(package_text)
    if (
        versions["version_name"] != EXPECTED_VERSION_NAME
        or versions["version_code"] != EXPECTED_VERSION_CODE
    ):
        raise RuntimeError(
            f"Device version changed: {versions}; expected "
            f"{EXPECTED_VERSION_NAME}/{EXPECTED_VERSION_CODE}"
        )
    stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    dest = ROOT / "original" / stamp
    dest.mkdir(parents=True)
    (dest / "package.txt").write_text(package_text, encoding="utf-8")
    adb("pull", "-Z", REMOTE + "/configs", str(dest / "configs"), timeout=600)
    adb("pull", "-Z", REMOTE + "/localhash", str(dest / "localhash"), timeout=180)
    (dest / "resource-size.txt").write_text(
        adb("shell", "du", "-sh", REMOTE, timeout=180), encoding="utf-8"
    )
    (dest / "remote-files.txt").write_text(
        adb("shell", "find", REMOTE, "-type", "f", timeout=300), encoding="utf-8"
    )
    manifest = write_snapshot_manifest(dest)
    report = {
        "stage": "snapshot",
        "snapshot": str(dest),
        "package": PACKAGE,
        "serial": SERIAL,
        **versions,
        "files": len(manifest),
        "full_resources": False,
        "download_complete": "unverified",
        "note": "4.2.0 package/config/manifests snapshot; datacfg_*.dat not present in configs; art bundles pulled separately.",
    }
    save(ACQUISITION_REPORT, report)
    print(json.dumps(report, ensure_ascii=False, indent=2))


def load_snapshot(explicit: str | None = None) -> pathlib.Path:
    if explicit:
        return pathlib.Path(explicit).resolve()
    data = json.loads(ACQUISITION_REPORT.read_text(encoding="utf-8"))
    return pathlib.Path(data["snapshot"]).resolve()


def load_manifest(snap: pathlib.Path):
    cfg = snap / "configs"
    allmanifest = json.loads(
        gzip.decompress((cfg / "allmanifest.dat").read_bytes()).decode("utf-8")
    )
    resinfo = json.loads(
        gzip.decompress((cfg / "resinfo.dat").read_bytes()).decode("utf-8")
    )
    return allmanifest, resinfo.get("main", {}).get("common", {})


def load_fallback_common() -> dict:
    cfg = FALLBACK_SNAPSHOT / "configs"
    resinfo = json.loads(
        gzip.decompress((cfg / "resinfo.dat").read_bytes()).decode("utf-8")
    )
    return resinfo.get("main", {}).get("common", {})


def resolve_dependency(dependency: str, by_name: dict) -> str | None:
    candidates = [dependency]
    if dependency.endswith(".dat"):
        candidates.insert(0, dependency[:-4])
    for candidate in candidates:
        if candidate in by_name:
            return candidate
    return None


def build_plan(snap: pathlib.Path) -> dict:
    allmanifest, common = load_manifest(snap)
    fallback_common = load_fallback_common()
    localhash = json.loads((snap / "localhash").read_text(encoding="utf-8", errors="replace"))
    by_name = {entry["abName"]: entry for entry in allmanifest}
    remote_text = (snap / "remote-files.txt").read_text(
        encoding="utf-8", errors="replace"
    )
    remote_files = {
        line.strip()[len(REMOTE) + 1 :]
        for line in remote_text.splitlines()
        if line.strip().startswith(REMOTE + "/")
    }
    bundle_records = {}

    def add_bundle(ab_name: str, category: str, reason: str):
        if ab_name in bundle_records:
            return
        entry = by_name.get(ab_name)
        if entry is None:
            raise RuntimeError(f"Missing bundle in allmanifest: {ab_name}")
        physical = hashlib.md5(ab_name.encode("utf-8")).hexdigest() + ".dat"
        res = common.get("bundles/" + physical)
        metadata_source = "4.2.0 resinfo"
        if res is None:
            local_md5 = localhash.get("bundles/" + physical)
            if local_md5:
                res = {"md5": local_md5, "size": None, "v": None}
                metadata_source = "4.2.0 localhash"
            elif "bundles/" + physical in fallback_common:
                res = fallback_common["bundles/" + physical]
                metadata_source = "4.1.0 resinfo fallback (unchanged bundle omitted from 4.2.0 resinfo)"
            else:
                raise RuntimeError(f"Missing resinfo record: {ab_name} / {physical}")
        matched = []
        bundle_records[ab_name] = {
            "ab_name": ab_name,
            "physical_file": physical,
            "remote_path": REMOTE + "/bundles/" + physical,
            "remote_present": "bundles/" + physical in remote_files,
            "resinfo_size": res.get("size"),
            "resinfo_md5": res.get("md5"),
            "resinfo_version": res.get("v"),
            "metadata_source": metadata_source,
            "assets": entry.get("assets", []),
            "direct_dependencies": entry.get("directDependencies", []),
            "category": category,
            "selection_reason": reason,
            "matched_assets": matched,
        }

    # Add roots first so matching assets can be recorded.
    for key, root in ROOTS.items():
        ab_name = root["ab_name"]
        entry = by_name.get(ab_name)
        if entry is None:
            raise RuntimeError(f"Missing root bundle: {ab_name}")
        contains = root["asset_contains"].lower()
        matched = [
            asset
            for asset in entry.get("assets", [])
            if not contains or contains in asset.lower()
        ]
        if not matched:
            raise RuntimeError(f"No matching assets in {ab_name} for {key}")
        add_bundle(ab_name, f"root:{key}", root["reason"])
        bundle_records[ab_name]["matched_assets"] = matched

    edges = []
    unresolved = []
    queue = deque(bundle_records)
    while queue:
        current = queue.popleft()
        for dep in by_name[current].get("directDependencies", []):
            target = resolve_dependency(dep, by_name)
            edges.append(
                {"from": current, "declared": dep, "resolved_ab_name": target}
            )
            if target is None:
                unresolved.append({"from": current, "declared": dep})
                continue
            if target not in bundle_records:
                add_bundle(
                    target,
                    "dependency",
                    f"transitive dependency of {current}",
                )
                queue.append(target)

    report = {
        "stage": "plan",
        "snapshot": str(snap),
        "version": parse_versions(
            (snap / "package.txt").read_text(encoding="utf-8", errors="replace")
        ),
        "roots": ROOTS,
        "root_bundle_names": sorted(
            {record["ab_name"] for record in bundle_records.values() if record["category"].startswith("root:")}
        ),
        "closure_bundle_names": sorted(bundle_records),
        "dependency_edges": edges,
        "unresolved_dependencies": unresolved,
        "bundles": bundle_records,
        "notes": [
            "Only the listed enemy/stage/icon/chapter bundles and their declared dependency closure are in scope.",
            "Skill effect prefabs and skill timelines are not pulled by this art-only plan.",
            "4.2.0 configs directory has no datacfg_*.dat; static IDs come from the 4.1.0 sample and are matched by manifest asset names.",
        ],
    }
    ART_OUT.mkdir(parents=True, exist_ok=True)
    save(ART_OUT / "bundle-plan.json", report)
    print(
        json.dumps(
            {
                "stage": "plan",
                "snapshot": str(snap),
                "root_bundles": len(report["root_bundle_names"]),
                "closure_bundles": len(report["closure_bundle_names"]),
                "edges": len(edges),
                "unresolved": len(unresolved),
                "plan": str(ART_OUT / "bundle-plan.json"),
            },
            ensure_ascii=False,
            indent=2,
        )
    )


def pull(snapshot_arg: str | None = None) -> None:
    snap = load_snapshot(snapshot_arg)
    plan = json.loads((ART_OUT / "bundle-plan.json").read_text(encoding="utf-8"))
    if pathlib.Path(plan["snapshot"]).resolve() != snap.resolve():
        raise RuntimeError("bundle-plan.json belongs to another snapshot; run plan first")
    bundles_dir = snap / "bundles"
    bundles_dir.mkdir(parents=True, exist_ok=True)
    records = []
    for index, name in enumerate(plan["closure_bundle_names"], 1):
        info = plan["bundles"][name]
        dest = bundles_dir / info["physical_file"]
        if not info["remote_present"]:
            records.append({**info, "status": "not_remote_present"})
            continue
        expected_size = info.get("resinfo_size")
        needs_pull = (
            not dest.exists()
            or md5_file(dest) != info["resinfo_md5"]
            or (expected_size is not None and dest.stat().st_size != expected_size)
        )
        if needs_pull:
            adb("pull", "-Z", info["remote_path"], str(dest), timeout=600)
        actual_md5 = md5_file(dest)
        actual_size = dest.stat().st_size
        expected_size = info.get("resinfo_size")
        records.append(
            {
                **info,
                "local_path": str(dest.relative_to(ROOT)),
                "actual_md5": actual_md5,
                "actual_sha256": sha256_file(dest),
                "actual_size": actual_size,
                "md5_matches_resinfo": actual_md5 == info["resinfo_md5"],
                "size_matches_resinfo": (
                    None if expected_size is None else actual_size == expected_size
                ),
                "status": "pulled",
            }
        )
        if index % 5 == 0 or index == len(plan["closure_bundle_names"]):
            print(f"Pulled {index}/{len(plan['closure_bundle_names'])}", flush=True)
    save(ART_OUT / "bundles-pulled.json", records)
    manifest = write_snapshot_manifest(snap)
    report = {
        "stage": "pull",
        "snapshot": str(snap),
        "requested": len(records),
        "pulled": sum(record["status"] == "pulled" for record in records),
        "md5_mismatches": sum(
            record.get("md5_matches_resinfo") is False for record in records
        ),
        "size_mismatches": sum(
            record.get("size_matches_resinfo") is False for record in records
        ),
        "snapshot_manifest_files": len(manifest),
        "pulled_manifest": str((ART_OUT / "bundles-pulled.json").relative_to(ROOT)),
    }
    save(ART_OUT / "pull-report.json", report)
    print(json.dumps(report, ensure_ascii=False, indent=2))


def main():
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("snapshot")
    p_plan = sub.add_parser("plan")
    p_plan.add_argument("--snapshot")
    p_pull = sub.add_parser("pull")
    p_pull.add_argument("--snapshot")
    args = parser.parse_args()
    if args.command == "snapshot":
        snapshot()
    elif args.command == "plan":
        build_plan(load_snapshot(args.snapshot))
    elif args.command == "pull":
        pull(args.snapshot)


if __name__ == "__main__":
    main()
