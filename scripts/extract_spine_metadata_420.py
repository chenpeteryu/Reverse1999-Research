"""Extract Spine skeleton/animation metadata for all runtime role packages.

Uses the project's local official spine-webgl 4.2 runtime inside headless Chrome.
No WebGL rendering is needed: TextureAtlas parses the atlas text and
SkeletonBinary/SkeletonJson read skeleton data (attachments do not require pixels).
"""
from __future__ import annotations

import argparse
import functools
import http.server
import json
import os
import pathlib
import socket
import sys
import threading
import time
from collections import Counter, defaultdict

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import art_assets_420_common as C
from viewer_cdp import ChromeViewerSession

RUNTIME = ROOT / "outputs" / "art-assets" / "4.2.0-190" / "runtime"
ROLES = RUNTIME / "roles"
HTML_REL = "work/art-assets/spine_meta.html"


class QuietHandler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {
        **http.server.SimpleHTTPRequestHandler.extensions_map,
        ".skel": "application/octet-stream",
        ".atlas": "text/plain; charset=utf-8",
        ".js": "text/javascript; charset=utf-8",
    }

    def log_message(self, fmt, *args):
        pass


class QuietServer(http.server.ThreadingHTTPServer):
    daemon_threads = True


def start_server():
    handler = functools.partial(QuietHandler, directory=str(ROOT))
    server = QuietServer(("127.0.0.1", 0), handler)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    return server, server.server_address[1]


def find_chrome():
    candidates = [
        os.environ.get("CHROME"),
        r"C:\Program Files\Google\Chrome\Application\chrome.exe",
        r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
        r"C:\Program Files\Microsoft\Edge\Application\msedge.exe",
    ]
    for candidate in candidates:
        if candidate and pathlib.Path(candidate).exists():
            return candidate
    raise RuntimeError("Chrome/Edge executable not found")


def build_entries(limit=None):
    entries = []
    for role_dir in sorted(ROLES.iterdir()):
        if not role_dir.is_dir():
            continue
        manifest_path = role_dir / "manifest.json"
        if not manifest_path.exists():
            continue
        manifest = C.load_json(manifest_path)
        atlases = manifest.get("atlases", [])
        if not atlases:
            continue
        for sk in manifest.get("skeletons", []):
            atlas = sk.get("atlas") or atlases[0]["file"]
            entries.append(
                {
                    "id": role_dir.name + "|" + sk["file"],
                    "slug": role_dir.name,
                    "skeletonFile": sk["file"],
                    "usage": sk.get("usage"),
                    "format": sk.get("format", "binary"),
                    "skeleton": (
                        "outputs/art-assets/4.2.0-190/runtime/roles/"
                        + role_dir.name
                        + "/"
                        + sk["file"]
                    ),
                    "atlas": (
                        "outputs/art-assets/4.2.0-190/runtime/roles/"
                        + role_dir.name
                        + "/"
                        + atlas
                    ),
                }
            )
            if limit and len(entries) >= limit:
                return entries
    return entries


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--limit", type=int, default=None)
    args = parser.parse_args()
    entries = build_entries(args.limit)
    print(f"entries={len(entries)}", flush=True)
    if not entries:
        raise RuntimeError("No runtime role manifests found; run package_runtime_roles_420.py first")
    server, port = start_server()
    url = f"http://127.0.0.1:{port}/{HTML_REL}"
    try:
        with ChromeViewerSession(find_chrome(), width=640, height=480) as session:
            session.cdp.ws.sock.settimeout(600)
            session.navigate(url)
            deadline = time.time() + 60
            while time.time() < deadline:
                if session.cdp.evaluate("window.__spineMetaReady === true"):
                    break
                time.sleep(0.2)
            else:
                raise RuntimeError("spine metadata page did not become ready")
            results = []
            chunk_size = 80
            for offset in range(0, len(entries), chunk_size):
                chunk = entries[offset : offset + chunk_size]
                payload = [
                    {
                        "id": e["id"],
                        "skeleton": e["skeleton"],
                        "atlas": e["atlas"],
                        "format": e["format"],
                    }
                    for e in chunk
                ]
                expression = "window.__loadSpineMeta(" + json.dumps(payload) + ")"
                got = session.cdp.evaluate(expression)
                if not isinstance(got, list):
                    raise RuntimeError(f"unexpected metadata result: {type(got)}")
                results.extend(got)
                print(
                    f"metadata {len(results)}/{len(entries)} ok={sum(1 for r in results if r.get('ok'))} "
                    f"fail={sum(1 for r in results if not r.get('ok'))}",
                    flush=True,
                )
    finally:
        server.shutdown()

    if len(results) != len(entries):
        raise RuntimeError(f"metadata result count mismatch {len(results)} != {len(entries)}")
    if args.limit:
        C.save_json(
            RUNTIME / "spine-metadata-preview.json",
            {"version": {"version_name": "4.2.0", "version_code": 190}, "results": results},
        )
        print(json.dumps({"ok": sum(1 for r in results if r.get("ok")), "fail": sum(1 for r in results if not r.get("ok"))}, ensure_ascii=False))
        return

    by_id = {r["id"]: r for r in results}
    versions = Counter()
    anim_counts = Counter()
    usage_counts = Counter()
    role_manifest_updates = 0
    for role_dir in sorted(ROLES.iterdir()):
        if not role_dir.is_dir():
            continue
        manifest_path = role_dir / "manifest.json"
        if not manifest_path.exists():
            continue
        manifest = C.load_json(manifest_path)
        for sk in manifest.get("skeletons", []):
            rid = role_dir.name + "|" + sk["file"]
            rec = by_id.get(rid)
            if not rec:
                sk["metadataError"] = "no metadata result"
                continue
            if not rec.get("ok"):
                sk["metadataError"] = rec.get("error")
                continue
            sk.update(
                {
                    "version": rec.get("version"),
                    "boneCount": rec.get("bones"),
                    "slotCount": rec.get("slots"),
                    "skinCount": rec.get("skins"),
                    "eventCount": rec.get("events"),
                    "ikConstraintCount": rec.get("ikConstraints"),
                    "transformConstraintCount": rec.get("transformConstraints"),
                    "pathConstraintCount": rec.get("pathConstraints"),
                    "animations": rec.get("animations", []),
                    "metadataOk": True,
                }
            )
            versions[str(rec.get("version"))] += 1
            usage_counts[str(sk.get("usage"))] += 1
            for anim in rec.get("animations", []):
                anim_counts[anim["name"]] += 1
        C.save_json(manifest_path, manifest)
        role_manifest_updates += 1

    summary = {
        "version": {"version_name": "4.2.0", "version_code": 190},
        "entries": len(entries),
        "ok": sum(1 for r in results if r.get("ok")),
        "failed": sum(1 for r in results if not r.get("ok")),
        "spineVersions": dict(versions),
        "usageCounts": dict(usage_counts),
        "topAnimationNames": anim_counts.most_common(80),
        "roleManifestsUpdated": role_manifest_updates,
        "failedSamples": [
            {"id": r["id"], "error": r.get("error")} for r in results if not r.get("ok")
        ][:30],
    }
    C.save_json(
        RUNTIME / "spine-metadata.json",
        {
            "version": summary["version"],
            "summary": {k: v for k, v in summary.items() if k not in ("version", "topAnimationNames")},
            "results": results,
        },
    )
    C.save_json(RUNTIME / "spine-metadata-summary.json", summary)
    print(json.dumps(summary, ensure_ascii=False, indent=2), flush=True)
    if summary["failed"]:
        sys.exit(1)


if __name__ == "__main__":
    main()
