"""Assemble static config + extracted art into the deliverable package and ZIP."""
from __future__ import annotations

import datetime
import gzip
import hashlib
import json
import pathlib
import shutil
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
STATIC = ROOT / "outputs" / "basic-test" / "enemy-180201_stage-10805"
ART_META = ROOT / "outputs" / "basic-test" / "art"
ART_EXTRACTED = ROOT / "extracted" / "basic-test" / "art"
REPORT = ROOT / "reports" / "basic-test-sample.json"
ART_REPORT = ROOT / "reports" / "basic-test-art.json"
ZIP_PATH = ROOT / "outputs" / "basic-test" / "enemy-180201_stage-10805.zip"
ZIP_CHECKSUM = ZIP_PATH.with_name(ZIP_PATH.name + ".sha256")

ART_MARKER = "\n## 美术资源（4.2.0 / 190 提取）"


def sha256_file(path: pathlib.Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def load_json(path: pathlib.Path):
    return json.loads(path.read_text(encoding="utf-8"))


def save_json(path: pathlib.Path, value) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(
        json.dumps(value, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )


def package_asset_path(extracted_file: str) -> str:
    prefix = pathlib.PurePosixPath("extracted/basic-test/art")
    p = pathlib.PurePosixPath(extracted_file)
    return "assets/" + p.relative_to(prefix).as_posix()


def texture_entry(rec):
    return {
        "asset_name": rec["name"],
        "package_path": package_asset_path(rec["file"]),
        "width": rec["width"],
        "height": rec["height"],
        "pillow_mode": rec["pillow_mode"],
        "sha256": rec["png_sha256"],
    }


def spine_entry(rec):
    out = {
        "asset_name": rec["name"],
        "kind": rec["kind"],
        "package_path": package_asset_path(rec["file"]),
        "bytes": rec["bytes"],
        "sha256": rec["sha256"],
        "raw_bytes_verified_in_unity_object": rec.get(
            "raw_bytes_verified_in_unity_object"
        ),
    }
    if rec.get("version"):
        out["version"] = rec["version"]
    if rec.get("atlas"):
        out["atlas"] = rec["atlas"]
    return out


def mesh_entry(rec):
    return {
        "asset_name": rec["name"],
        "package_path": package_asset_path(rec["file"]),
        "bytes": rec["obj_size"],
        "sha256": rec["obj_sha256"],
        "vertices": rec["vertices"],
        "faces": rec["faces"],
    }


def main():
    pulled = load_json(ART_META / "bundles-pulled.json")
    plan = load_json(ART_META / "bundle-plan.json")
    extraction = load_json(ART_META / "extraction-summary.json")
    spine_runtime_test = load_json(ART_META / "spine-runtime-test.json")
    art_report = load_json(ART_REPORT)
    invs = {}
    for path in sorted((ART_META / "inventory").glob("*.json")):
        invs[path.stem] = load_json(path)
    if len(invs) != 5:
        raise RuntimeError(f"Expected five root inventories, got {len(invs)}")

    fallback_res = json.loads(
        gzip.decompress(
            (ROOT / "original" / "20261228-214032" / "configs" / "resinfo.dat").read_bytes()
        ).decode("utf-8")
    )
    common_41 = fallback_res["main"]["common"]
    snapshot = pathlib.Path(extraction["source_snapshot"])

    def bundle_record(ab_name):
        rec = next(x for x in pulled if x["ab_name"] == ab_name)
        old = common_41.get("bundles/" + rec["physical_file"])
        return {
            "ab_name": ab_name,
            "physical_file": rec["physical_file"],
            "size": rec["actual_size"],
            "md5": rec["actual_md5"],
            "sha256": rec["actual_sha256"],
            "resinfo_metadata_source": rec.get("metadata_source"),
            "matches_4_1_0_resinfo": {
                "md5": None if old is None else old.get("md5") == rec["actual_md5"],
                "size": None
                if old is None
                else old.get("size") == rec["actual_size"],
            },
        }

    root_categories = {
        "enemy_model": "roles/v2a2_640123_hd",
        "enemy_headicon": "singlebg/headicon_monster",
        "scene": "scenes/v2a2_m_s254_dwehyl",
        "chapter_pic": "singlebg/dungeon_basics",
        "chapter_pic_locked": "singlebg/dungeon",
    }
    root_bundles = {
        role: bundle_record(ab_name) for role, ab_name in root_categories.items()
    }

    art_source = {
        "version_name": extraction["source_version"]["version_name"],
        "version_code": extraction["source_version"]["version_code"],
        "snapshot": str(snapshot.relative_to(ROOT)).replace("\\", "/"),
        "snapshot_manifest_sha256": sha256_file(snapshot / "manifest.json"),
        "evidence_class": "extracted_client_art_assets",
        "runtime_verification": "not_rendered_in_original_game",
        "config_relation": (
            "Static configuration in this package remains from the 4.1.0 / 180 snapshot. "
            "The current device is 4.2.0 / 190; its configs directory no longer contains datacfg_*.dat."
        ),
        "bundle_version_relation": (
            "The scene root bundle and chapter pic bundle are byte-identical to 4.1.0 resinfo. "
            "The enemy, head icon and locked chapter pic bundles were updated in 4.2.0."
        ),
        "art_manifest": "art-manifest.json",
        "project_extraction_report": "reports/basic-test-art.json",
    }

    # Copy extracted art and provenance material into the assembly package.
    assets_dest = STATIC / "assets"
    if assets_dest.exists():
        shutil.rmtree(assets_dest)
    shutil.copytree(ART_EXTRACTED, assets_dest)
    runtime_dest = STATIC / "runtime" / "enemy-spine"
    if runtime_dest.parent.exists():
        shutil.rmtree(runtime_dest.parent)
    runtime_dest.mkdir(parents=True)
    for source_name, target_name in (
        ("textures/640123_hd.png", "640123_hd.png"),
        ("textures/640123_hd_bloom.png", "640123_hd_bloom.png"),
        ("spine/640123_hd.atlas", "640123_hd.atlas"),
        ("spine/640123_hd_fight.skel", "640123_hd_fight.skel"),
        ("spine/640123_hd_ui.skel", "640123_hd_ui.skel"),
    ):
        shutil.copy2(
            assets_dest / "roles__v2a2_640123_hd" / source_name,
            runtime_dest / target_name,
        )
    previews_dest = STATIC / "previews"
    if previews_dest.exists():
        shutil.rmtree(previews_dest)
    previews_dest.mkdir(parents=True)
    shutil.copy2(
        ART_META / "preview-contact-sheet.png",
        previews_dest / "assets-contact-sheet.png",
    )
    shutil.copy2(
        ART_META / "preview-scene-approx.png",
        previews_dest / "stage-preview-approx.png",
    )
    inventories_dest = STATIC / "art-inventories"
    if inventories_dest.exists():
        shutil.rmtree(inventories_dest)
    inventories_dest.mkdir(parents=True)
    for path in sorted((ART_META / "inventory").glob("*.json")):
        shutil.copy2(path, inventories_dest / path.name)
    for name in (
        "bundle-plan.json",
        "bundles-pulled.json",
        "pull-report.json",
        "extraction-summary.json",
        "scene-graph.json",
        "spine-runtime-test.json",
    ):
        shutil.copy2(ART_META / name, inventories_dest / name)

    enemy_inv = invs["roles__v2a2_640123_hd"]
    head_inv = invs["singlebg__headicon_monster"]
    scene_inv = invs["scenes__v2a2_m_s254_dwehyl"]
    dungeon_basics_inv = invs["singlebg__dungeon_basics"]
    dungeon_lock_inv = invs["singlebg__dungeon"]

    def find_named(items, name):
        return next(item for item in items if item["name"] == name)

    enemy_primary = find_named(enemy_inv["textures"], "640123_hd")
    enemy_bloom = find_named(enemy_inv["textures"], "640123_hd_bloom")
    enemy_atlas = find_named(enemy_inv["spine_text_assets"], "640123_hd.atlas")
    enemy_skeletons = [
        spine_entry(x)
        for x in sorted(enemy_inv["spine_text_assets"], key=lambda x: x["name"])
        if x["kind"] == "spine_skeleton_binary"
    ]
    enemy_material = find_named(enemy_inv["materials"], "640123_hd_material")
    enemy_art = {
        "source_bundle": root_bundles["enemy_model"],
        "primary_texture": texture_entry(enemy_primary),
        "secondary_textures": [texture_entry(enemy_bloom)],
        "atlas": spine_entry(enemy_atlas),
        "spine_skeletons": enemy_skeletons,
        "mesh": mesh_entry(enemy_inv["meshes"][0]),
        "head_icon": texture_entry(head_inv["textures"][0]),
        "exported_material_texture_references": [
            {
                "material": enemy_material["name"],
                "texture_references": enemy_material["texture_references"],
            }
        ],
        "preview_contact_sheet": "previews/assets-contact-sheet.png",
        "runtime_ready_spine_directory": "runtime/enemy-spine",
        "runtime_ready_note": "Copies of the atlas, both .skel files, and both PNG pages co-located so 640123_hd.atlas resolves 640123_hd.png directly.",
        "runtime_parse_test": "art-inventories/spine-runtime-test.json",
        "recommended_runtime": "Spine 4.2.x (both exported .skel files report 4.2.36)",
        "note": "The atlas references 640123_hd.png; the material record also references 640123_hd_bloom as _NormalMap. Runtime shader semantics are not applied here.",
    }

    chapter_pic = texture_entry(
        find_named(dungeon_basics_inv["textures"], "pic_108")
    )
    chapter_pic_locked = texture_entry(
        find_named(dungeon_lock_inv["textures"], "pic_108_lock")
    )
    stage_art = {
        "source_bundle": root_bundles["scene"],
        "textures": [texture_entry(t) for t in scene_inv["textures"]],
        "mesh_count": len(scene_inv["meshes"]),
        "mesh_files": [
            {
                "asset_name": m["name"],
                "package_path": package_asset_path(m["file"]),
                "sha256": m["obj_sha256"],
            }
            for m in scene_inv["meshes"]
        ],
        "material_count": len(scene_inv["materials"]),
        "scene_graph": "art-inventories/scene-graph.json",
        "chapter_images": {
            "normal": chapter_pic,
            "locked": chapter_pic_locked,
        },
        "preview": "previews/stage-preview-approx.png",
        "preview_note": "Approximate software render from extracted meshes and main textures, with a manually chosen camera and simplified alpha/fog. It is not original runtime output; shaders, particles, animation and the game camera are not applied.",
    }

    enemy = load_json(STATIC / "enemy.json")
    stage = load_json(STATIC / "stage.json")
    sample = load_json(STATIC / "sample.json")
    art_note = "Artwork is included in this package; see art_source, art and art-manifest.json. The static-config-only warning was superseded by asset extraction."
    enemy["notes"] = [
        note
        for note in enemy.get("notes", [])
        if not note.startswith("No enemy/stage artwork bundle is included")
        and note != art_note
    ] + [art_note]
    stage["notes"] = [
        note
        for note in stage.get("notes", [])
        if not note.startswith("No enemy/stage artwork bundle is included")
        and note != art_note
    ] + [art_note]
    sample["notes"] = [
        note
        for note in sample.get("notes", [])
        if not note.startswith("No enemy/stage artwork bundle is included")
        and note != art_note
    ] + [art_note]
    enemy["schema_version"] = "re1999.static-sample.v2"
    enemy["art_source"] = art_source
    enemy["art"] = enemy_art
    stage["schema_version"] = "re1999.static-sample.v2"
    stage["art_source"] = art_source
    stage["art"] = stage_art
    sample["schema_version"] = "re1999.static-sample.v2"
    sample["art_source"] = art_source
    sample["enemy"] = enemy
    sample["stage"] = stage
    sample["files"].update(
        {
            "assets": "assets/",
            "previews": "previews/",
            "art_manifest": "art-manifest.json",
            "art_inventories": "art-inventories/",
            "runtime_spine": "runtime/enemy-spine/",
        }
    )
    save_json(STATIC / "enemy.json", enemy)
    save_json(STATIC / "stage.json", stage)
    save_json(STATIC / "sample.json", sample)

    # Package-level art manifest.
    assets = []
    for path in sorted((STATIC / "assets").rglob("*")):
        if path.is_file():
            source_rel = "extracted/basic-test/art/" + path.relative_to(
                assets_dest
            ).as_posix()
            assets.append(
                {
                    "package_path": path.relative_to(STATIC).as_posix(),
                    "size": path.stat().st_size,
                    "sha256": sha256_file(path),
                    "project_extracted_path": source_rel,
                }
            )
    all_textures = []
    all_spine = []
    for slug, inv in invs.items():
        for texture in inv["textures"]:
            entry = texture_entry(texture)
            entry["source_bundle"] = inv["ab_name"]
            all_textures.append(entry)
        for asset in inv["spine_text_assets"]:
            entry = spine_entry(asset)
            entry["source_bundle"] = inv["ab_name"]
            all_spine.append(entry)
    runtime_files = [
        {
            "package_path": path.relative_to(STATIC).as_posix(),
            "size": path.stat().st_size,
            "sha256": sha256_file(path),
        }
        for path in sorted(runtime_dest.rglob("*"))
        if path.is_file()
    ]

    art_manifest = {
        "schema_version": "re1999.static-sample.art.v1",
        "art_source": art_source,
        "root_bundles": root_bundles,
        "pulled_bundle_count": len(pulled),
        "root_bundle_count": len(root_bundles),
        "dependency_bundle_count": len(pulled) - len(root_bundles),
        "asset_file_count": len(assets),
        "texture_count": len(all_textures),
        "spine_text_asset_count": len(all_spine),
        "mesh_count": sum(len(inv["meshes"]) for inv in invs.values()),
        "material_count": sum(len(inv["materials"]) for inv in invs.values()),
        "runtime_spine_file_count": len(runtime_files),
        "runtime_spine_files": runtime_files,
        "textures": all_textures,
        "spine_text_assets": all_spine,
        "assets": assets,
        "inventories": [
            "art-inventories/scene-graph.json",
            *[f"art-inventories/{p.name}" for p in sorted((STATIC / "art-inventories").glob("*.json")) if p.name != "scene-graph.json"],
        ],
        "previews": [
            {
                "package_path": "previews/assets-contact-sheet.png",
                "kind": "texture and icon contact sheet",
                "sha256": sha256_file(STATIC / "previews" / "assets-contact-sheet.png"),
            },
            {
                "package_path": "previews/stage-preview-approx.png",
                "kind": "approximate software scene render; not runtime-accurate",
                "sha256": sha256_file(STATIC / "previews" / "stage-preview-approx.png"),
            },
        ],
        "extraction_validation": extraction,
        "spine_runtime_test": spine_runtime_test,
    }
    save_json(STATIC / "art-manifest.json", art_manifest)

    # README: keep the static section, add an explicit two-source notice and art section.
    readme_path = STATIC / "README.md"
    readme = readme_path.read_text(encoding="utf-8")
    base_readme = readme.split(ART_MARKER)[0].rstrip()
    notice = (
        "> 本包包含两套来源：静态配置来自 **4.1.0 / 180**；美术资源从当前 **4.2.0 / 190** 客户端提取，"
        "场景根包与章节图基础包和 4.1.0 字节一致，敌人、头像等包已更新。详见“美术资源”章节与 `manifest.json`。"
    )
    lines = base_readme.splitlines()
    lines = [line for line in lines if not line.startswith("> 本包包含两套来源")]
    if len(lines) > 1 and lines[1] == "":
        lines[1:2] = ["", notice, ""]
    else:
        lines[1:1] = ["", notice, ""]
    base_readme = "\n".join(lines).rstrip()
    base_readme = base_readme.replace(
        "本目录是原版客户端静态配置样本，供后续客户端基础加载测试使用。它只包含配置表解密结果与字段还原，不包含战斗逻辑、技能效果解释或运行时规则结论。",
        "本目录是原版客户端基础测试资源包：包含 4.1.0 静态配置，以及从 4.2.0 客户端提取的敌人、关卡、头像和章节美术资源（版本关系见下）。不包含战斗逻辑、技能效果解释或运行时规则结论。",
    )
    base_readme = base_readme.replace(
        "- 未拉取或渲染敌人/关卡美术资源；Skin、Spine、场景和音频字段仅为配置中的静态标识字符串。",
        "- 静态配置章节中的 Skin/Spine/场景/音频字段保留原始配置值；实际提取的美术资产与版本说明见“美术资源”章节。",
    )
    base_readme = base_readme.replace(
        "脚本输出本目录和 `reports/basic-test-sample.json`；不会修改 `original/`。",
        "以上命令仅重建 4.1.0 配置部分，不会修改 `original/`。完整包含美术资源的包需按“美术资源”章节的流程提取并运行 `scripts/assemble_basic_test_package.py`。",
    )

    texture_lines = "\n".join(
        f"  - `{t['package_path']}`（{t['width']}×{t['height']}，SHA-256 `{t['sha256']}`）"
        for t in stage_art["textures"]
    )
    spine_lines = "\n".join(
        f"  - `{s['package_path']}`（Spine {s.get('version')}，SHA-256 `{s['sha256']}`）"
        for s in enemy_art["spine_skeletons"]
    )
    root_rows = "\n".join(
        f"| `{info['ab_name']}` | `{info['physical_file']}` | {info['size']} | "
        f"`{info['md5']}` | {info['matches_4_1_0_resinfo']['md5']} |"
        for info in root_bundles.values()
    )
    art_section = f"""{ART_MARKER}

美术提取来源为独立快照 `{art_source['snapshot']}`（客户端 **4.2.0 / 190**）。静态配置来源仍为 `original/20261228-214032`（4.1.0 / 180）；4.2.0 的 configs 目录已不再包含 `datacfg_*.dat`，因此没有把配置静态样本静默升级为 4.2.0。

### 版本关系

- 4.1.0 的“河盗”敌人包 `roles/v2a2_640123_hd` 已不在当前设备；当前设备对应包的 MD5 为 `58e03a1e4336a0d7933921d6040aca07`（4.1.0 清单为 `fa5f162baaa87819609d8269bf81a4ec`），因此敌人主体、头像和章节锁定图的美术字节来自 4.2.0。
- 场景根包 `scenes/v2a2_m_s254_dwehyl` 的 MD5 为 `1f026a17be86c8a371eb996f6ff6d323`，与 4.1.0 清单完全一致；章节普通图包 `singlebg/dungeon_basics` 也与 4.1.0 一致。
- 所有根包的实际 MD5、SHA-256 和是否与 4.1.0 一致记录在 `art-manifest.json` 与 `art-inventories/bundles-pulled.json`。

### 已提取的河盗美术

- 主图集：`{enemy_art['primary_texture']['package_path']}`（{enemy_art['primary_texture']['width']}×{enemy_art['primary_texture']['height']}，31 个图集区域）
- Bloom 图集：`{enemy_art['secondary_textures'][0]['package_path']}`（{enemy_art['secondary_textures'][0]['width']}×{enemy_art['secondary_textures'][0]['height']}）
- Atlas 描述：`{enemy_art['atlas']['package_path']}`（单页，主图 `640123_hd.png`）
- Spine 骨架：
{spine_lines}
- 辅助网格：`{enemy_art['mesh']['package_path']}`（{enemy_art['mesh']['vertices']} 顶点 / {enemy_art['mesh']['faces']} 面）
- 怪物头像：`{enemy_art['head_icon']['package_path']}`（{enemy_art['head_icon']['width']}×{enemy_art['head_icon']['height']}）
- 直接可加载的 Spine 目录：`runtime/enemy-spine/`（把 `640123_hd.atlas`、两个 `.skel`、`640123_hd.png` 与 `640123_hd_bloom.png` 放在一起，atlas 可按原文件名直接解析主图；这些文件与 `assets/` 中原始提取副本内容相同）。
- 原始材质引用：`640123_hd_material` 的 `_MainTex` → `640123_hd`，`_NormalMap` → `640123_hd_bloom`（仅记录原始引用，未应用 Shader）。

### 已提取的关卡美术

- 场景贴图（{len(stage_art['textures'])} 张）：
{texture_lines}
- 场景网格：{stage_art['mesh_count']} 个 OBJ，位于 `assets/scenes__v2a2_m_s254_dwehyl/meshes/`；节点/变换/网格/材质对应关系见 `art-inventories/scene-graph.json`。
- 章节图：`{chapter_pic['package_path']}`；锁定图：`{chapter_pic_locked['package_path']}`。
- 近似预览：`previews/stage-preview-approx.png`（由提取网格与主贴图进行软件合成，使用手工预览相机；未应用原始 Shader、粒子、动画或游戏相机，因此不是原版运行画面）。
- 资源总览：`previews/assets-contact-sheet.png`。

### 美术校验

- 提取 11 张 PNG、52 个 OBJ、3 个 Spine TextAsset（2 个 `.skel` 均为 4.2.36，1 个 `.atlas`）；全部 PNG 可解码、OBJ 索引有效、TextAsset 原始字节在 Unity 对象中命中。
- 官方 `@esotericsoftware/spine-core@4.2.36` 解析通过：`640123_hd_fight.skel` 为 53 骨骼 / 31 插槽 / 8 个动作，`640123_hd_ui.skel` 为 53 骨骼 / 31 插槽 / 2 个动作；结果见 `art-inventories/spine-runtime-test.json`。
- 拉取 {len(pulled)} 个 bundle（5 个根包 + {len(pulled) - len(root_bundles)} 个依赖），MD5/大小与对应清单一致。
- 全部包内文件哈希汇总在 `manifest.json`；美术元数据与提取校验汇总在 `art-manifest.json` 与 `art-inventories/extraction-summary.json`。

### 根包校验摘要

| 资源包 | 物理文件 | 字节数 | 实际 MD5 | 与 4.1.0 MD5 一致 |
|---|---:|---:|---|---|
{root_rows}
"""
    readme_path.write_text(base_readme + "\n" + art_section, encoding="utf-8")

    # Standalone art pipeline README under outputs/basic-test/art.
    art_readme = f"""# 基础测试美术提取记录（4.2.0 / 190）

本目录记录为敌人 180201“河盗”和关卡 10805“地狱之船”提取的原版美术资源及校验过程。原始 bundle 位于 `{art_source['snapshot']}/bundles/`，派生资源位于 `extracted/basic-test/art/`，最终打包副本位于 `outputs/basic-test/enemy-180201_stage-10805/assets/`。

## 根包与版本差异

| 资源包 | 物理文件 | 字节数 | 实际 MD5 | 与 4.1.0 MD5 一致 |
|---|---:|---:|---|---|
{root_rows}

4.1.0 的敌人包已不在当前设备；场景根包和章节普通图包与 4.1.0 逐字节一致。静态配置仍是 4.1.0。

## 提取结果

- 根包：{extraction['root_bundle_count']}；拉取闭包：{len(pulled)} 个 bundle。
- PNG：{extraction['texture_count']} 张；OBJ：{extraction['mesh_count']} 个；Spine TextAsset：{extraction['spine_text_asset_count']} 个（2 个 `.skel` 为 4.2.36，1 个 `.atlas` 含 31 个区域）。
- 材质记录：{extraction['material_count']} 条，见 `inventory/`。
- 场景节点/渲染器：76 个节点，59 个启用网格渲染器（含 zwrite 重复 pass），51 个网格，7 个材质，6 张场景贴图；见 `scene-graph.json`。
- 全部 PNG、OBJ、TextAsset 校验通过；详见 `extraction-summary.json` 与 `reports/basic-test-art.json`。
- 官方 `@esotericsoftware/spine-core@4.2.36` 运行时解析两个 `.skel` 通过（fight：53 骨骼 / 31 插槽 / 8 动作；ui：53 骨骼 / 31 插槽 / 2 动作），见 `spine-runtime-test.json`。

## 预览

- `preview-contact-sheet.png`：11 张贴图/图标的原始预览总览。
- `preview-scene-approx.png`：根据提取网格和主贴图进行的近似软件合成，手工选择预览相机并简化 alpha/fog；未应用原始 Shader、粒子、动画或游戏相机，不是原版运行截图。

## 复现

```powershell
.venv\\Scripts\\python.exe scripts\\collect_basic_test_art.py snapshot
.venv\\Scripts\\python.exe scripts\\collect_basic_test_art.py plan
.venv\\Scripts\\python.exe scripts\\collect_basic_test_art.py pull
.venv\\Scripts\\python.exe scripts\\extract_basic_test_art.py
.venv\\Scripts\\python.exe scripts\\export_basic_test_scene_graph.py
.venv\\Scripts\\python.exe scripts\\assemble_basic_test_package.py
```

场景近似预览使用项目运行环境的 numpy/Pillow 由 `work/basic-test/export_scene_render_data.py` 与 `work/basic-test/render_scene_preview.py` 生成；它仅用于查看，不属于原版资产的完整性校验条件。
"""
    (ART_META / "README.md").write_text(art_readme, encoding="utf-8")

    # Update manifest.
    manifest_path = STATIC / "manifest.json"
    manifest = load_json(manifest_path)
    if "validation" in manifest and "warnings" in manifest["validation"]:
        manifest["validation"]["warnings"] = [
            note
            for note in manifest["validation"]["warnings"]
            if not note.startswith("No enemy/stage artwork bundle is included")
        ]
    manifest["schema_version"] = "re1999.static-sample.manifest.v2"
    manifest["assembled_at_utc"] = datetime.datetime.now(
        datetime.timezone.utc
    ).isoformat()
    manifest["assembler_script"] = {
        "path": "scripts/assemble_basic_test_package.py",
        "sha256": sha256_file(pathlib.Path(__file__)),
    }
    manifest["art_source"] = art_source
    manifest["art_manifest"] = "art-manifest.json"
    manifest["art_root_bundles"] = root_bundles
    manifest["art_pipeline_scripts"] = [
        {
            "path": path,
            "sha256": sha256_file(ROOT / path),
        }
        for path in (
            "scripts/collect_basic_test_art.py",
            "scripts/extract_basic_test_art.py",
            "scripts/export_basic_test_scene_graph.py",
            "scripts/assemble_basic_test_package.py",
        )
    ]
    manifest["art_validation"] = {
        "ok": extraction["ok"],
        "texture_count": extraction["texture_count"],
        "mesh_count": extraction["mesh_count"],
        "spine_text_asset_count": extraction["spine_text_asset_count"],
        "material_count": extraction["material_count"],
        "root_bundle_count": extraction["root_bundle_count"],
        "pulled_bundle_count": len(pulled),
        "previews": [
            "previews/assets-contact-sheet.png",
            "previews/stage-preview-approx.png",
        ],
        "spine_runtime_parse_ok": spine_runtime_test["ok"],
        "spine_runtime_test": "art-inventories/spine-runtime-test.json",
    }
    files = []
    for path in sorted(STATIC.rglob("*")):
        if path.is_file() and path.name != "manifest.json":
            files.append(
                {
                    "path": path.relative_to(STATIC).as_posix(),
                    "size": path.stat().st_size,
                    "sha256": sha256_file(path),
                }
            )
    manifest["files"] = files
    save_json(manifest_path, manifest)

    # Create final ZIP and checksum.
    source_files = sorted(path for path in STATIC.rglob("*") if path.is_file())
    expected_names = [
        f"{STATIC.name}/{path.relative_to(STATIC).as_posix()}" for path in source_files
    ]
    with zipfile.ZipFile(
        ZIP_PATH, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9
    ) as archive:
        for path, archive_name in zip(source_files, expected_names):
            archive.write(path, archive_name)
    with zipfile.ZipFile(ZIP_PATH) as archive:
        if archive.testzip() is not None:
            raise RuntimeError("ZIP CRC validation failed")
        if archive.namelist() != expected_names:
            raise RuntimeError("ZIP member mismatch")
        for path, archive_name in zip(source_files, expected_names):
            if archive.read(archive_name) != path.read_bytes():
                raise RuntimeError(f"ZIP content mismatch: {archive_name}")
    zip_sha = sha256_file(ZIP_PATH)
    ZIP_CHECKSUM.write_text(f"{zip_sha}  {ZIP_PATH.name}\n", encoding="ascii")

    # Update project report and art report.
    report = load_json(REPORT)
    report["manifest_sha256"] = sha256_file(manifest_path)
    report["validation"] = manifest["validation"]
    report["art_source"] = art_source
    report["art_manifest"] = "art-manifest.json"
    report["art_summary"] = {
        "texture_count": extraction["texture_count"],
        "mesh_count": extraction["mesh_count"],
        "spine_text_asset_count": extraction["spine_text_asset_count"],
        "material_count": extraction["material_count"],
        "root_bundle_count": extraction["root_bundle_count"],
        "pulled_bundle_count": len(pulled),
        "spine_runtime_parse_ok": spine_runtime_test["ok"],
    }
    report["zip"] = {
        "path": str(ZIP_PATH.relative_to(ROOT)).replace("\\", "/"),
        "size": ZIP_PATH.stat().st_size,
        "sha256": zip_sha,
        "checksum_file": str(ZIP_CHECKSUM.relative_to(ROOT)).replace("\\", "/"),
        "member_count": len(source_files),
    }
    report["created_files"] = [
        entry["path"] for entry in files
    ] + ["manifest.json"]
    save_json(REPORT, report)

    art_report["preview_scene_approx"] = "outputs/basic-test/art/preview-scene-approx.png"
    art_report["scene_graph"] = "outputs/basic-test/art/scene-graph.json"
    art_report["art_readme"] = "outputs/basic-test/art/README.md"
    art_report["packaged_manifest"] = str(manifest_path.relative_to(ROOT)).replace("\\", "/")
    art_report["spine_runtime_test"] = spine_runtime_test
    save_json(ART_REPORT, art_report)

    print(
        json.dumps(
            {
                "ok": True,
                "package": str(STATIC),
                "files": len(source_files),
                "asset_files": len(assets),
                "zip": str(ZIP_PATH),
                "zip_bytes": ZIP_PATH.stat().st_size,
                "zip_sha256": zip_sha,
                "manifest_sha256": sha256_file(manifest_path),
            },
            ensure_ascii=False,
            indent=2,
        )
    )


if __name__ == "__main__":
    main()
