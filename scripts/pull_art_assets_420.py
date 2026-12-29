"""Pull every 4.2.0/190 bundle in the art asset plan into the snapshot.

Resume-safe: existing files with matching metadata are skipped. Raw bundles are
stored under original/20261229-091723/bundles/<md5>.dat and verified against
resinfo/localhash metadata when available. Device access is read-only ADB.
"""
from __future__ import annotations

import concurrent.futures
import hashlib
import json
import os
import pathlib
import subprocess
import sys
import threading
import time

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import art_assets_420_common as C

PLAN_PATH = C.ART_OUT / "bundle-plan.json"
BUNDLES_DIR = C.SNAPSHOT / "bundles"
REPORT_PATH = C.ART_OUT / "pull-report.json"
PULLED_PATH = C.ART_OUT / "bundles-pulled.json"

_DEVICE_VERSION = {"checked": False}


def check_device_version():
    if _DEVICE_VERSION["checked"]:
        return
    out = C.adb("shell", "dumpsys", "package", C.PACKAGE, timeout=180)
    import re

    v = re.search(r"versionName=([^\s]+)", out)
    c = re.search(r"versionCode=([0-9]+)", out)
    if not v or not c:
        raise RuntimeError("Could not read installed package version")
    got = {"version_name": v.group(1), "version_code": int(c.group(1))}
    if got != {"version_name": C.EXPECTED_VERSION_NAME, "version_code": C.EXPECTED_VERSION_CODE}:
        raise RuntimeError(f"Installed client changed: {got}")
    _DEVICE_VERSION["checked"] = True


def md5_file(path: pathlib.Path) -> str:
    h = hashlib.md5()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def matches(dest: pathlib.Path, rec: dict) -> bool:
    if not dest.exists():
        return False
    expected_size = rec.get("resinfo_size")
    if expected_size is not None and dest.stat().st_size != expected_size:
        return False
    expected_md5 = rec.get("resinfo_md5")
    if expected_md5 and md5_file(dest) != expected_md5:
        return False
    return True


def pull_one(item):
    name, rec = item
    dest = BUNDLES_DIR / rec["physical_file"]
    started = time.time()
    base = {
        "ab_name": name,
        "physical_file": rec["physical_file"],
        "groups": rec.get("groups", []),
        "local_path": str(dest.relative_to(C.ROOT)).replace("\\", "/"),
        "expected_size": rec.get("resinfo_size"),
        "expected_md5": rec.get("resinfo_md5"),
        "remote_listed": bool(rec.get("remote_present")),
    }
    if matches(dest, rec):
        actual_size = dest.stat().st_size
        actual_md5 = md5_file(dest)
        return {
            **base,
            "status": "already_present",
            "actual_size": actual_size,
            "actual_md5": actual_md5,
            "md5_matches": (actual_md5 == rec.get("resinfo_md5")) if rec.get("resinfo_md5") else None,
            "size_matches": (actual_size == rec.get("resinfo_size")) if rec.get("resinfo_size") is not None else None,
            "elapsed_seconds": round(time.time() - started, 3),
        }
    tmp = BUNDLES_DIR / (rec["physical_file"] + f".part-{os.getpid()}-{threading.get_ident()}")
    try:
        proc = subprocess.run(
            [C.ADB, "-s", C.SERIAL, "pull", "-Z", rec["remote_path"], str(tmp)],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=900,
        )
        if proc.returncode != 0 or not tmp.exists():
            return {
                **base,
                "status": "pull_failed",
                "error": (proc.stderr or proc.stdout).strip()[-2000:],
                "elapsed_seconds": round(time.time() - started, 3),
            }
        actual_size = tmp.stat().st_size
        actual_md5 = md5_file(tmp)
        md5_ok = (actual_md5 == rec["resinfo_md5"]) if rec.get("resinfo_md5") else None
        size_ok = (actual_size == rec["resinfo_size"]) if rec.get("resinfo_size") is not None else None
        if md5_ok is False or size_ok is False:
            # Keep the downloaded file for diagnosis only as .mismatch, never overwrite a good bundle.
            mismatch = dest.with_name(dest.name + ".mismatch")
            os.replace(tmp, mismatch)
            return {
                **base,
                "status": "metadata_mismatch",
                "actual_size": actual_size,
                "actual_md5": actual_md5,
                "md5_matches": md5_ok,
                "size_matches": size_ok,
                "saved_as": str(mismatch.relative_to(C.ROOT)).replace("\\", "/"),
                "elapsed_seconds": round(time.time() - started, 3),
            }
        os.replace(tmp, dest)
        return {
            **base,
            "status": "pulled",
            "actual_size": actual_size,
            "actual_md5": actual_md5,
            "md5_matches": md5_ok,
            "size_matches": size_ok,
            "elapsed_seconds": round(time.time() - started, 3),
        }
    except Exception as exc:
        try:
            if tmp.exists():
                tmp.unlink()
        except Exception:
            pass
        return {
            **base,
            "status": "pull_error",
            "error": repr(exc),
            "elapsed_seconds": round(time.time() - started, 3),
        }


def refresh_snapshot_manifest():
    entries = []
    paths = [p for p in C.SNAPSHOT.rglob("*") if p.is_file() and p.name != "manifest.json"]
    for index, path in enumerate(sorted(paths), 1):
        entries.append(
            {
                "path": path.relative_to(C.SNAPSHOT).as_posix(),
                "size": path.stat().st_size,
                "sha256": C.sha256_file(path),
            }
        )
        if index % 250 == 0:
            print(f"manifest {index}/{len(paths)}", flush=True)
    C.save_json(C.SNAPSHOT / "manifest.json", entries)
    return entries


def main():
    plan = C.load_json(PLAN_PATH)
    if pathlib.Path(plan["snapshot"]).resolve() != C.SNAPSHOT.resolve():
        raise RuntimeError("bundle-plan.json does not belong to the expected snapshot")
    check_device_version()
    BUNDLES_DIR.mkdir(parents=True, exist_ok=True)

    items = sorted(plan["bundles"].items())
    total = len(items)
    total_expected = sum((rec.get("resinfo_size") or 0) for _, rec in items)
    print(
        f"plan bundles={total} expected={total_expected/1e6:.1f} MB; starting pull",
        flush=True,
    )
    results = []
    counts = {}
    started_all = time.time()
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        futures = {pool.submit(pull_one, item): item[0] for item in items}
        done = 0
        for future in concurrent.futures.as_completed(futures):
            result = future.result()
            results.append(result)
            status = result["status"]
            counts[status] = counts.get(status, 0) + 1
            done += 1
            if done % 25 == 0 or done == total:
                elapsed = time.time() - started_all
                print(
                    f"{done}/{total} {counts} elapsed={elapsed:.1f}s",
                    flush=True,
                )
            if status in ("pull_failed", "metadata_mismatch", "pull_error"):
                print(f"ISSUE {futures[future]}: {status} {result.get('error') or result.get('saved_as')}", flush=True)

    results.sort(key=lambda x: x["ab_name"])
    C.save_json(PULLED_PATH, results)
    bytes_local = 0
    for result in results:
        if result.get("status") in ("pulled", "already_present"):
            bytes_local += result.get("actual_size", 0)
    summary = {
        "stage": "pull",
        "version": plan["version"],
        "snapshot": plan["snapshot"],
        "planned": total,
        "status_counts": counts,
        "localBytes": bytes_local,
        "localMB": round(bytes_local / 1e6, 1),
        "elapsedSeconds": round(time.time() - started_all, 1),
        "issues": [
            {k: r.get(k) for k in ("ab_name", "status", "error", "saved_as", "md5_matches", "size_matches")}
            for r in results
            if r["status"] not in ("pulled", "already_present")
        ],
    }
    C.save_json(REPORT_PATH, summary)
    print(json.dumps(summary, ensure_ascii=False, indent=2), flush=True)

    # Only refresh the snapshot manifest if at least one new bundle was pulled.
    if counts.get("pulled"):
        manifest = refresh_snapshot_manifest()
        summary["snapshotManifestFiles"] = len(manifest)
        C.save_json(REPORT_PATH, summary)
        print(f"snapshot manifest refreshed: {len(manifest)} files", flush=True)


if __name__ == "__main__":
    main()
