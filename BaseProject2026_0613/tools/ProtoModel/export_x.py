# Blender のシーン(仮モデルの骨 + メッシュ)を DirectX .x(テキスト)に書き出す。DxLib で読んで .mv1 にする
# build_model.py の最後に呼ばれる(引数: -- <out.x> <skeleton_rest.json> <名前>)
#  ・骨の基本姿勢は skeleton_rest.json(Player.mv1 から DxLib で取り出した値)をそのまま使う。
#    こうすると Player.mv1 用のアニメーションが、骨の名前でそのまま当てはまる
#  ・座標は DxLib(左手系・Y 上・cm) = (Blender x, Blender z, Blender y) * 100
#  ・.x は色のテクスチャしか持てないので、光沢・法線のテクスチャは「見えない三角形を持つダミー材質」に
#    入れて読み込ませ、変換ツールで本体の材質に付け直す
import bpy, sys, os, json
from mathutils import Matrix, Vector

args = sys.argv[sys.argv.index("--") + 1:]
OUT, SKEL, NAME = args[0], args[1], args[2]
frames = json.load(open(SKEL, encoding="utf-8"))
by_name = {f["name"]: f for f in frames}


def to_dx(v):
    return (v.x * 100.0, v.z * 100.0, v.y * 100.0)


def to_dx_dir(n):
    v = Vector((n.x, n.z, n.y))
    return v.normalized() if v.length > 0 else Vector((0, 1, 0))


def fmt_mat(m16):
    return ",".join("%.6f" % v for v in m16) + ";;"


def row_major(m16):
    return Matrix([m16[0:4], m16[4:8], m16[8:12], m16[12:16]])


def flat(m):
    return [m[r][c] for r in range(4) for c in range(4)]


# ---------------------------------------------------------------- メッシュを集める
verts, normals, uvs, weights, faces, face_mat = [], [], [], [], [], []
materials = []    # (名前, 色rgba, 発光rgb, テクスチャ名 or None)
mat_index = {}


def material_of(m):
    if m.name in mat_index:
        return mat_index[m.name]
    tex = None; col = (1, 1, 1, 1); emit = (0, 0, 0)
    if m.use_nodes:
        p = m.node_tree.nodes.get("Principled BSDF")
        link = p.inputs["Base Color"].links if p else []
        if link and link[0].from_node.type == 'TEX_IMAGE':
            tex = bpy.path.basename(link[0].from_node.image.filepath_raw or link[0].from_node.image.filepath)
        elif p:
            col = tuple(p.inputs["Base Color"].default_value)
        if p and p.inputs["Emission Strength"].default_value > 0 and not tex:
            e = p.inputs["Emission Color"].default_value; s = min(p.inputs["Emission Strength"].default_value, 1.0)
            emit = (e[0] * s, e[1] * s, e[2] * s)
    mat_index[m.name] = len(materials)
    materials.append((m.name, col, emit, tex))
    return mat_index[m.name]


for obj in bpy.data.objects:
    if obj.type != 'MESH':
        continue
    me = obj.data
    me.calc_loop_triangles()
    mw = obj.matrix_world
    nmw = mw.to_3x3().inverted().transposed()
    uv_layer = me.uv_layers.active.data if me.uv_layers.active else None
    groups = {g.index: g.name for g in obj.vertex_groups}
    corner_normals = me.corner_normals
    remap = {}
    for tri in me.loop_triangles:
        ids = []
        for li, vi in zip(tri.loops, tri.vertices):
            n = corner_normals[li].vector
            uv = tuple(uv_layer[li].uv) if uv_layer else (0.0, 0.0)
            key = (vi, round(uv[0], 5), round(uv[1], 5), round(n.x, 3), round(n.y, 3), round(n.z, 3))
            if key not in remap:
                remap[key] = len(verts)
                verts.append(to_dx(mw @ me.vertices[vi].co))
                normals.append(to_dx_dir(nmw @ n))
                uvs.append((uv[0], 1.0 - uv[1]))
                w = [(groups[g.group], g.weight) for g in me.vertices[vi].groups if g.group in groups and g.weight > 0.0001 and groups[g.group] in by_name]
                w.sort(key=lambda x: -x[1]); w = w[:4]
                s = sum(x[1] for x in w) or 1.0
                weights.append([(b, x / s) for b, x in w] or [("mixamorig:Hips", 1.0)])
            ids.append(remap[key])
        faces.append(ids)
        m = obj.material_slots[tri.material_index].material if obj.material_slots else None
        face_mat.append(material_of(m) if m else 0)

# 光沢・法線のテクスチャ用ダミー材質(腰の位置に見えない三角形を1つずつ)
extra = []
for img in bpy.data.images:
    fn = bpy.path.basename(img.filepath_raw or img.filepath)
    if fn.startswith(NAME + "_") and ("_Specular" in fn or "_Normal" in fn):
        extra.append(fn)
for fn in sorted(extra):
    mi = len(materials)
    materials.append(("__map_" + os.path.splitext(fn)[0], (1, 1, 1, 1), (0, 0, 0), fn))
    base = len(verts)
    for k in range(3):
        verts.append((0.0, 100.0, 0.0)); normals.append(Vector((0, 1, 0))); uvs.append((0.0, 0.0)); weights.append([("mixamorig:Hips", 1.0)])
    faces.append([base, base + 1, base + 2]); face_mat.append(mi)

# ---------------------------------------------------------------- 書き出し
out = ["xof 0303txt 0032", ""]
children = {}
for f in frames:
    children.setdefault(f["parent"], []).append(f)


def write_frame(f, depth):
    ind = " " * depth
    out.append('%sFrame %s {' % (ind, f["name"]))
    out.append("%s FrameTransformMatrix { %s }" % (ind, fmt_mat(f["base"])))
    if f["name"] == "Ch44":
        write_mesh(ind + " ")
    for c in children.get(f["i"], []):
        write_frame(c, depth + 1)
    out.append("%s}" % ind)


def write_mesh(ind):
    out.append(ind + "Mesh Body {")
    out.append(ind + " %d;" % len(verts))
    out.append(",\n".join(ind + "  %.4f;%.4f;%.4f;" % v for v in verts) + ";")
    out.append(ind + " %d;" % len(faces))
    out.append(",\n".join(ind + "  3;%d,%d,%d;" % (f[0], f[2], f[1]) for f in faces) + ";")
    out.append(ind + " MeshNormals {")
    out.append(ind + "  %d;" % len(normals))
    out.append(",\n".join(ind + "  %.4f;%.4f;%.4f;" % (n.x, n.y, n.z) for n in normals) + ";")
    out.append(ind + "  %d;" % len(faces))
    out.append(",\n".join(ind + "  3;%d,%d,%d;" % (f[0], f[2], f[1]) for f in faces) + ";")
    out.append(ind + " }")
    out.append(ind + " MeshTextureCoords {")
    out.append(ind + "  %d;" % len(uvs))
    out.append(",\n".join(ind + "  %.5f;%.5f;" % uv for uv in uvs) + ";")
    out.append(ind + " }")
    out.append(ind + " MeshMaterialList {")
    out.append(ind + "  %d;" % len(materials))
    out.append(ind + "  %d;" % len(face_mat))
    out.append(ind + "  " + ",".join(str(m) for m in face_mat) + ";")
    for name, col, emit, tex in materials:
        out.append(ind + "  Material %s {" % name.replace(" ", "_").replace(".", "_"))
        out.append(ind + "   %.4f;%.4f;%.4f;%.4f;;" % tuple(col))
        out.append(ind + "   10.0;")
        out.append(ind + "   0.200;0.200;0.200;;")
        out.append(ind + "   %.4f;%.4f;%.4f;;" % emit)
        if tex:
            out.append(ind + '   TextureFilename { "%s"; }' % tex)
        out.append(ind + "  }")
    out.append(ind + " }")
    # スキン
    per_bone = {}
    for vi, ws in enumerate(weights):
        for b, w in ws:
            per_bone.setdefault(b, []).append((vi, w))
    out.append(ind + " XSkinMeshHeader { 4; 12; %d; }" % len(per_bone))
    for b, lst in per_bone.items():
        inv = row_major(by_name[b]["world"]).inverted()
        out.append(ind + ' SkinWeights {')
        out.append(ind + '  "%s";' % b)
        out.append(ind + "  %d;" % len(lst))
        out.append(ind + "  " + ",".join(str(v) for v, _ in lst) + ";")
        out.append(ind + "  " + ",".join("%.5f" % w for _, w in lst) + ";")
        out.append(ind + "  " + fmt_mat(flat(inv)))
        out.append(ind + " }")
    out.append(ind + "}")


for root in children.get(-2, []):
    write_frame(root, 0)

open(OUT, "w", encoding="utf-8", newline="\n").write("\n".join(out) + "\n")
print("WROTE", OUT, "verts", len(verts), "faces", len(faces), "materials", len(materials))
