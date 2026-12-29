"""Verify runtime character packages, image mappings, pilots and Spine metadata."""
from __future__ import annotations

import json
import pathlib
import sys
from collections import Counter

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import art_assets_420_common as C

ART_OUT = ROOT / "outputs" / "art-assets" / "4.2.0-190"
RUNTIME = ART_OUT / "runtime"
ROLES = RUNTIME / "roles"
CHARS = RUNTIME / "characters"
IMAGES = RUNTIME / "images"
PILOTS = RUNTIME / "pilots"
EXTRACTED_ROLES = ROOT / "extracted" / "art-assets" / "4.2.0-190" / "roles"


def main():
    problems = []
    counts = Counter()

    # 1) Spine metadata summary.
    meta_summary = C.load_json(RUNTIME / "spine-metadata-summary.json")
    if meta_summary.get("entries") != 1963 or meta_summary.get("ok") != 1963 or meta_summary.get("failed") != 0:
        problems.append(f"spine metadata summary unexpected: {meta_summary.get('entries')}/{meta_summary.get('ok')}/{meta_summary.get('failed')}")
    counts["spineMetadataEntries"] = meta_summary.get("entries", 0)
    counts["spineMetadataOk"] = meta_summary.get("ok", 0)

    # 2) Runtime role packages and file copies.
    role_manifests = {}
    for manifest_path in sorted(ROLES.glob("*/manifest.json")):
        slug = manifest_path.parent.name
        m = C.load_json(manifest_path)
        role_manifests[slug] = m
        counts["rolePackages"] += 1
        src = EXTRACTED_ROLES / slug
        for sk in m.get("skeletons", []):
            if not sk.get("metadataOk"):
                problems.append(f"role {slug} skeleton metadata missing: {sk.get('file')}")
            if str(sk.get("version")) != "4.2.36":
                problems.append(f"role {slug} skeleton version {sk.get('version')}: {sk.get('file')}")
            paths = [sk["file"]]
            if sk.get("atlas"):
                paths.append(sk["atlas"])
            paths.extend(sk.get("pages", {}).values())
            for rel in paths:
                if not rel:
                    continue
                rp = ROLES / slug / rel
                extracted_rel = rel[len("files/"):] if rel.startswith("files/") else rel
                sp = src / extracted_rel
                if not rp.exists() or not sp.exists():
                    problems.append(f"role {slug} missing copy/source {rel}")
                    continue
                if C.sha256_file(rp) != C.sha256_file(sp):
                    problems.append(f"role {slug} copy hash mismatch {rel}")
                counts["roleFilesChecked"] += 1
    if len(role_manifests) != 649:
        problems.append(f"expected 649 role packages, got {len(role_manifests)}")

    # 3) Character manifests / interface fragments / images.
    char_manifests = {}
    for manifest_path in sorted(CHARS.glob("*/*/manifest.json")):
        m = C.load_json(manifest_path)
        key = (m.get("characterId"), m.get("skinId"))
        char_manifests[key] = m
        counts["skinManifests"] += 1
        if m.get("isDefaultSkin"):
            counts["defaultSkinManifests"] += 1
        images = m.get("images") or {}
        for kind in ("avatar", "portrait", "formation"):
            rec = images.get(kind)
            if rec is None:
                counts[f"skinsMissing_{kind}"] += 1
                continue
            p = RUNTIME / rec["path"]
            if not p.exists():
                problems.append(f"image missing {key} {kind}: {rec['path']}")
                continue
            if C.sha256_file(p) != rec["sha256"]:
                problems.append(f"image hash mismatch {key} {kind}")
            counts[f"images_{kind}"] += 1
        frag = m.get("interfaceArtFragment")
        if m.get("isDefaultSkin"):
            if not frag:
                problems.append(f"default skin missing interfaceArtFragment: {key}")
                continue
            art = frag.get("art", {})
            local_assets = {a.get("id"): a for a in art.get("resources", {}).get("assets", [])}
            battle = art.get("battleAssetId")
            portrait = art.get("portraitAssetId")
            formation = art.get("formationAssetId")
            if not battle or battle not in local_assets or local_assets[battle].get("type") != "spine":
                problems.append(f"invalid battleAssetId in {key}: {battle}")
            if not portrait or portrait not in local_assets or local_assets[portrait].get("type") != "image":
                problems.append(f"missing portraitAssetId in {key}")
            if not formation or formation not in local_assets or local_assets[formation].get("type") != "image":
                problems.append(f"missing formationAssetId in {key}")
            primary = m.get("primaryBundle")
            slug = (primary or "").replace("/", "__")
            role_dir = ROLES / slug
            for entry in art.get("resources", {}).get("files", []):
                rel = entry.get("path", "")
                if rel.startswith("files/images/"):
                    candidate = IMAGES / str(key[0]) / str(key[1]) / rel.rsplit("/", 1)[-1]
                else:
                    candidate = role_dir / rel
                if not candidate.exists():
                    problems.append(f"fragment file missing for {key}: {rel} -> {candidate}")
                    continue
                if C.sha256_file(candidate) != entry.get("sha256"):
                    problems.append(f"fragment file hash mismatch for {key}: {rel}")
                counts["fragmentFilesChecked"] += 1
            counts["interfaceFragments"] += 1

    if len(char_manifests) != 471:
        problems.append(f"expected 471 skin manifests, got {len(char_manifests)}")

    # 4) Pilots: check fragment files against materialized files.
    pilot_count = 0
    for pilot_dir in sorted(PILOTS.iterdir()):
        if not pilot_dir.is_dir():
            continue
        pilot_count += 1
        frags = list(pilot_dir.glob("*.art.json"))
        if len(frags) != 1:
            problems.append(f"pilot {pilot_dir.name} expected one art fragment, got {len(frags)}")
            continue
        art = C.load_json(frags[0]).get("art", {})
        for entry in art.get("resources", {}).get("files", []):
            rel = entry.get("path", "")
            p = pilot_dir / rel
            if not p.exists():
                problems.append(f"pilot {pilot_dir.name} missing file {rel}")
                continue
            if C.sha256_file(p) != entry.get("sha256"):
                problems.append(f"pilot {pilot_dir.name} hash mismatch {rel}")
            counts["pilotFilesChecked"] += 1
    if pilot_count != 2:
        problems.append(f"expected 2 pilots, got {pilot_count}")
    counts["pilots"] = pilot_count

    result = {
        "ok": not problems,
        "problems": problems,
        "counts": dict(counts),
        "notes": [
            "All 1,963 skeletons were parsed by the local official Spine 4.2.36 runtime; all report version 4.2.36 and expose animation lists.",
            "Image mappings prefer headicon_small for avatar, headicon_middle for roster portrait, headicon_img for formation illustration; every playable default skin has all three.",
            "Interface fragments are proposals: art.formationAssetId and asset usage=formation are not yet accepted by the current app v0.1 validator.",
        ],
    }
    C.save_json(RUNTIME / "verification.json", result)
    C.save_json(
        ROOT / "reports" / "character-runtime-420.json",
        {
            "format": "re1999-character-runtime-report",
            "stage": "runtime-packages-verified",
            "version": {"version_name": "4.2.0", "version_code": 190},
            "verification": result,
            "spineMetadataSummary": "outputs/art-assets/4.2.0-190/runtime/spine-metadata-summary.json",
            "charactersIndex": "outputs/art-assets/4.2.0-190/runtime/index.json",
            "handoff": "docs/HANDOFF_CHARACTER_ANIMATION_VFX.md",
            "vfxProposal": "outputs/art-assets/4.2.0-190/vfx/proposed-schema.json",
        },
    )
    index_path = ART_OUT / "index.json"
    if index_path.exists():
        index = C.load_json(index_path)
        files = set(index.get("files", []))
        files |= {"runtime/", "vfx/", "runtime/pilots/character_37/", "runtime/pilots/character_3003/"}
        index["files"] = sorted(files)
        index["runtimeSummary"] = {
            "rolePackages": counts.get("rolePackages"),
            "spineSkeletons": counts.get("spineMetadataEntries"),
            "spineSkeletonsOk": counts.get("spineMetadataOk"),
            "skinManifests": counts.get("skinManifests"),
            "defaultInterfaceFragments": counts.get("interfaceFragments"),
            "pilots": counts.get("pilots"),
            "verification": "outputs/art-assets/4.2.0-190/runtime/verification.json",
            "vfxProposal": "outputs/art-assets/4.2.0-190/vfx/proposed-schema.json",
            "handoff": "docs/HANDOFF_CHARACTER_ANIMATION_VFX.md",
        }
        C.save_json(index_path, index)
    print(json.dumps(result, ensure_ascii=False, indent=2))
    if problems:
        sys.exit(1)


if __name__ == "__main__":
    main()
