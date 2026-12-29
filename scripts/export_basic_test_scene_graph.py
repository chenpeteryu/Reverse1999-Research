"""Export the recovered scene transform/renderer graph for the stage bundle."""
from __future__ import annotations

import io
import json
import pathlib

from UnityPy import Environment

ROOT = pathlib.Path(__file__).resolve().parents[1]
ART_OUT = ROOT / "outputs" / "basic-test" / "art"
PULLED = ART_OUT / "bundles-pulled.json"
INVENTORY = ART_OUT / "inventory" / "scenes__v2a2_m_s254_dwehyl.json"
OUTPUT = ART_OUT / "scene-graph.json"


def pid(value):
    return getattr(value, "m_PathID", None)


def mat_mul(a, b):
    return [
        [sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)]
        for i in range(4)
    ]


def quat_matrix(q):
    x, y, z, w = q.x, q.y, q.z, q.w
    n = x * x + y * y + z * z + w * w
    if n < 1e-12:
        return [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]
    s = 2.0 / n
    xx, yy, zz = x * x * s, y * y * s, z * z * s
    xy, xz, yz = x * y * s, x * z * s, y * z * s
    wx, wy, wz = w * x * s, w * y * s, w * z * s
    return [
        [1 - (yy + zz), xy - wz, xz + wy, 0],
        [xy + wz, 1 - (xx + zz), yz - wx, 0],
        [xz - wy, yz + wx, 1 - (xx + yy), 0],
        [0, 0, 0, 1],
    ]


def local_matrix(t):
    m = quat_matrix(t.m_LocalRotation)
    p, s = t.m_LocalPosition, t.m_LocalScale
    for i in range(3):
        m[i][0] *= s.x
        m[i][1] *= s.y
        m[i][2] *= s.z
        m[i][3] = [p.x, p.y, p.z][i]
    return m


def main():
    pulled = json.loads(PULLED.read_text(encoding="utf-8"))
    entry = next(
        x for x in pulled if x["ab_name"] == "scenes/v2a2_m_s254_dwehyl"
    )
    raw = (ROOT / entry["local_path"]).read_bytes()
    env = Environment()
    env.load_file(io.BytesIO(raw[raw.find(b"UnityFS\0") :]))

    objs = {}
    for obj in env.objects:
        try:
            objs[obj.path_id] = (obj.type.name, obj, obj.read())
        except Exception:
            continue

    inventory = json.loads(INVENTORY.read_text(encoding="utf-8"))
    mesh_by_id = {m["path_id"]: m for m in inventory["meshes"]}
    texture_by_id = {t["path_id"]: t for t in inventory["textures"]}
    material_by_id = {m["path_id"]: m for m in inventory["materials"]}

    transforms = {}
    transform_by_go = {}
    for path_id, (typ, obj, data) in objs.items():
        if typ in ("Transform", "RectTransform"):
            transforms[path_id] = data
            transform_by_go[pid(data.m_GameObject)] = path_id

    world_cache = {}

    def world_matrix(tid, stack=()):
        if tid in world_cache:
            return world_cache[tid]
        if tid in stack:
            raise RuntimeError("transform cycle")
        t = transforms[tid]
        local = local_matrix(t)
        fid = pid(t.m_Father)
        wm = (
            mat_mul(world_matrix(fid, stack + (tid,)), local)
            if fid in transforms
            else local
        )
        world_cache[tid] = wm
        return wm

    def vec(v):
        return [float(v.x), float(v.y), float(v.z)] if v is not None else None

    nodes = []
    for go_id, (typ, obj, data) in objs.items():
        if typ != "GameObject":
            continue
        tid = transform_by_go.get(go_id)
        t = transforms.get(tid)
        components = []
        for pair in getattr(data, "m_Component", []) or []:
            comp = pid(pair.component)
            if comp in objs:
                components.append({"path_id": comp, "type": objs[comp][0]})
        node = {
            "gameobject": {"name": str(data.m_Name), "path_id": go_id, "active": bool(getattr(data, "m_IsActive", True))},
            "transform_path_id": tid,
            "components": components,
        }
        if t is not None:
            father_tid = pid(t.m_Father)
            node.update(
                {
                    "parent_transform_path_id": father_tid if father_tid in transforms else None,
                    "local_position": vec(t.m_LocalPosition),
                    "local_rotation_xyzw": [
                        float(t.m_LocalRotation.x),
                        float(t.m_LocalRotation.y),
                        float(t.m_LocalRotation.z),
                        float(t.m_LocalRotation.w),
                    ],
                    "local_scale": vec(t.m_LocalScale),
                    "world_matrix": world_matrix(tid),
                }
            )
        nodes.append(node)

    renderers = []
    for go_id, (typ, obj, data) in objs.items():
        if typ != "MeshRenderer":
            continue
        mf = None
        renderer_go_id = pid(data.m_GameObject)
        go_data = objs.get(renderer_go_id, (None, None, None))[2]
        if go_data is not None:
            for pair in getattr(go_data, "m_Component", []) or []:
                comp = pid(pair.component)
                if comp in objs and objs[comp][0] == "MeshFilter":
                    mf = objs[comp][2]
                    break
        mesh_id = pid(mf.m_Mesh) if mf is not None else None
        material_refs = []
        for ref in getattr(data, "m_Materials", []) or []:
            mid = pid(ref)
            mat_info = material_by_id.get(mid)
            material_refs.append(
                {
                    "material_path_id": mid,
                    "material_name": mat_info["name"] if mat_info else None,
                    "texture_references": mat_info["texture_references"] if mat_info else [],
                }
            )
        renderers.append(
            {
                "gameobject_name": str(go_data.m_Name) if go_data is not None else None,
                "gameobject_path_id": renderer_go_id,
                "enabled": bool(getattr(data, "m_Enabled", True)),
                "mesh_path_id": mesh_id,
                "mesh_name": mesh_by_id.get(mesh_id, {}).get("name"),
                "mesh_file": mesh_by_id.get(mesh_id, {}).get("file"),
                "materials": material_refs,
            }
        )

    output = {
        "schema_version": "re1999.stage-scene-graph.v1",
        "source_bundle": {
            "ab_name": entry["ab_name"],
            "physical_file": entry["physical_file"],
            "local_bundle": entry["local_path"],
            "bundle_md5": entry["actual_md5"],
            "bundle_sha256": entry["actual_sha256"],
        },
        "note": "Transforms and renderer links are statically recovered from the scene bundle; shaders, particles, animation, and runtime camera are not applied.",
        "root_nodes": [
            node["gameobject"]["name"]
            for node in nodes
            if node.get("parent_transform_path_id") is None
        ],
        "nodes": nodes,
        "renderers": renderers,
        "mesh_lookup": [
            {
                "path_id": m["path_id"],
                "name": m["name"],
                "file": m["file"],
                "vertices": m["vertices"],
                "faces": m["faces"],
            }
            for m in inventory["meshes"]
        ],
        "material_lookup": inventory["materials"],
        "texture_lookup": inventory["textures"],
        "preview_camera_hint": {
            "position": [0, 8, -22],
            "target": [5, 7, 12],
            "fov_y_deg": 65,
            "note": "Chosen for preview framing only; not a recovered game camera.",
        },
    }
    OUTPUT.write_text(
        json.dumps(output, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )
    print(
        json.dumps(
            {
                "output": str(OUTPUT),
                "nodes": len(nodes),
                "renderers": len(renderers),
                "meshes": len(inventory["meshes"]),
                "materials": len(inventory["materials"]),
                "textures": len(inventory["textures"]),
            },
            ensure_ascii=False,
            indent=2,
        )
    )


if __name__ == "__main__":
    main()
