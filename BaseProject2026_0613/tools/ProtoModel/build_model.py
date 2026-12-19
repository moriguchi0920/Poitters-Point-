# 仮モデル(Player.fbx / Mixamo の骨)を土台に、魔女・武闘家の仮モデルを作り、DxLib で読める .x に書き出す
# 使い方: blender -b --factory-startup --python build_model.py -- <Player.fbx> <witch|power> <出力フォルダ> <名前> <skeleton_rest.json>
# (ふつうは make.cmd から呼ぶ。手順は make.cmd を参照)
import bpy, bmesh, sys, os, math, runpy
import numpy as np
from mathutils import Vector, Matrix

args = sys.argv[sys.argv.index("--") + 1:]
SRC, KIND, OUT_DIR, OUT_NAME, SKEL = args[0], args[1], args[2], args[3], args[4]
os.makedirs(OUT_DIR, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SRC)
arm  = bpy.data.objects["Armature"]
body = bpy.data.objects["Ch44"]
TEX  = 2048    # テクスチャの大きさ(元は 4096。ゲームでは小さく映るので半分にする)


def bone_pos(name, tail=False):
    b = arm.data.bones["mixamorig:" + name]
    return arm.matrix_world @ (b.tail_local if tail else b.head_local)


def body_slice(z0, z1, xmax):
    """体の頂点のうち、高さ z0〜z1・|x|<xmax にあるものの範囲(ワールド座標)"""
    mw = body.matrix_world
    pts = [mw @ v.co for v in body.data.vertices]
    pts = [p for p in pts if z0 <= p.z <= z1 and abs(p.x) < xmax]
    xs = [p.x for p in pts]; ys = [p.y for p in pts]
    return min(xs), max(xs), min(ys), max(ys)


# ---------------------------------------------------------------- テクスチャ
def process_images(diffuse_fn):
    """本体のテクスチャを半分の大きさで出力フォルダに書き出す。DxLib が使う 色・光沢・法線 だけ。色は diffuse_fn で塗り替える"""
    for mat in body.data.materials:
        for node in mat.node_tree.nodes:
            if node.type != 'TEX_IMAGE' or not node.image:
                continue
            img  = node.image
            base = os.path.splitext(os.path.basename(img.filepath))[0]
            if img.name.startswith(OUT_NAME + "_") or not any(k in base for k in ("Diffuse", "Specular", "Normal")):
                continue
            new = img.copy()
            new.name = f"{OUT_NAME}_{base}"
            new.scale(TEX, TEX)
            px = np.empty(TEX * TEX * 4, dtype=np.float32)
            new.pixels.foreach_get(px)
            px = px.reshape(-1, 4)
            if "Diffuse" in base:
                diffuse_fn(px)
            new.pixels.foreach_set(px.ravel())
            new.filepath_raw = os.path.join(OUT_DIR, new.name + ".png")
            new.file_format  = 'PNG'
            new.save()
            node.image = new


def tint_diffuse(color, gain, lift):
    c = np.array(color, dtype=np.float32)
    def fn(px):
        lum = px[:, :3] @ np.array([0.299, 0.587, 0.114], dtype=np.float32)
        rgb = px[:, :3] * (1.0 - 0.6) + lum[:, None] * 0.6    # 元の色を少し残して色味を入れ替える
        px[:, :3] = np.clip(rgb * c * gain + c * lift, 0, 1)
    return fn




# ---------------------------------------------------------------- 小物
def make_mat(name, color, rough=0.5, metal=0.0, emit=None, emit_strength=1.0):
    m = bpy.data.materials.new(f"{OUT_NAME}_{name}")
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*color, 1)
    p.inputs["Roughness"].default_value  = rough
    p.inputs["Metallic"].default_value   = metal
    if emit:
        p.inputs["Emission Color"].default_value    = (*emit, 1)
        p.inputs["Emission Strength"].default_value = emit_strength
    m.diffuse_color = (*color, 1)
    return m


def finish(obj, bone, mat, solidify=0.0):
    """小物をボーン1本に固定(ウェイト 1)してアーマチュアにつなぐ"""
    if solidify > 0:
        mod = obj.modifiers.new("solid", 'SOLIDIFY'); mod.thickness = solidify; mod.offset = 0
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.modifier_apply(modifier="solid")
    obj.data.materials.append(mat)
    for poly in obj.data.polygons:
        poly.use_smooth = True
    vg = obj.vertex_groups.new(name="mixamorig:" + bone)
    vg.add(list(range(len(obj.data.vertices))), 1.0, 'REPLACE')
    obj.parent = arm
    obj.matrix_parent_inverse = arm.matrix_world.inverted()
    mod = obj.modifiers.new("arm", 'ARMATURE'); mod.object = arm
    return obj


def new_obj(name, bm):
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    obj = bpy.data.objects.new(f"{OUT_NAME}_{name}", me)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def ring_band(name, cx, cy, z, rx, ry, height, thick, seg=48):
    """楕円の帯(はちまき・ベルト)。外側に thick の厚み"""
    bm = bmesh.new()
    rows = []
    for (h, k) in [(-height / 2, 0), (height / 2, 0), (height / 2, 1), (-height / 2, 1)]:
        row = []
        for i in range(seg):
            a = 2 * math.pi * i / seg
            row.append(bm.verts.new((cx + math.cos(a) * (rx + thick * k), cy + math.sin(a) * (ry + thick * k), z + h)))
        rows.append(row)
    for r in range(4):
        a_, b_ = rows[r], rows[(r + 1) % 4]
        for i in range(seg):
            j = (i + 1) % seg
            bm.faces.new((a_[i], a_[j], b_[j], b_[i]))
    return new_obj(name, bm)


def ribbon(name, pts, width, normal_hint=Vector((1, 0, 0))):
    """点列に沿った帯(はちまき・帯の垂れ)"""
    bm = bmesh.new()
    prev = None
    for p in pts:
        a = bm.verts.new(p - normal_hint * width / 2)
        b = bm.verts.new(p + normal_hint * width / 2)
        if prev:
            bm.faces.new((prev[0], prev[1], b, a))
        prev = (a, b)
    return new_obj(name, bm)


def tube_on_bone(name, bone, t0, t1, radius, seg=24):
    """ボーンに沿った筒(リストバンド)"""
    h, t = bone_pos(bone), bone_pos(bone, True)
    p0, p1 = h.lerp(t, t0), h.lerp(t, t1)
    axis = (p1 - p0).normalized()
    side = axis.cross(Vector((0, 0, 1))).normalized(); up = side.cross(axis)
    bm = bmesh.new()
    rings = []
    for p, r in [(p0, radius), (p1, radius), (p1, radius * 1.18), (p0, radius * 1.18)]:
        rings.append([bm.verts.new(p + (side * math.cos(2 * math.pi * i / seg) + up * math.sin(2 * math.pi * i / seg)) * r) for i in range(seg)])
    for r in range(4):
        a_, b_ = rings[r], rings[(r + 1) % 4]
        for i in range(seg):
            j = (i + 1) % seg
            bm.faces.new((a_[i], a_[j], b_[j], b_[i]))
    return new_obj(name, bm)


def limb_radius(bone, t):
    """ボーン上の点のまわりの体の太さ(その点に近い頂点までの距離の中央値)"""
    h, tl = bone_pos(bone), bone_pos(bone, True)
    p = h.lerp(tl, t); axis = (tl - h).normalized()
    mw = body.matrix_world
    ds = []
    for v in body.data.vertices:
        w = mw @ v.co - p
        along = w.dot(axis)
        if abs(along) < 0.015:
            ds.append((w - axis * along).length)
    ds.sort()
    near = [d for d in ds if d < 0.12]
    return near[int(len(near) * 0.9)] if near else 0.05


# ================================================================ 魔女
def build_witch():
    process_images(tint_diffuse((0.62, 0.45, 0.95), 1.25, 0.03))
    x0, x1, y0, y1 = body_slice(1.80, 1.84, 0.2)
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    hr = max(x1 - x0, y1 - y0) / 2
    base_z = 1.83

    hat_col  = (0.10, 0.04, 0.18)
    hat_mat  = make_mat("hat", hat_col, rough=0.7)
    band_mat = make_mat("hat_band", (0.45, 0.15, 0.75), rough=0.3, emit=(0.6, 0.2, 1.0), emit_strength=0.5)

    # つば(少し外側が下がる)
    bm = bmesh.new(); seg = 48
    inner = [bm.verts.new((cx + math.cos(2 * math.pi * i / seg) * hr * 1.02, cy + math.sin(2 * math.pi * i / seg) * hr * 1.02, base_z)) for i in range(seg)]
    outer = [bm.verts.new((cx + math.cos(2 * math.pi * i / seg) * hr * 2.6, cy + math.sin(2 * math.pi * i / seg) * hr * 2.6, base_z - 0.035)) for i in range(seg)]
    for i in range(seg):
        j = (i + 1) % seg
        bm.faces.new((inner[i], inner[j], outer[j], outer[i]))
    finish(new_obj("hat_brim", bm), "Head", hat_mat, solidify=0.012)

    # とんがり(先が後ろへ折れる)
    bm = bmesh.new(); rings = []; steps = 10; height = 0.46
    for s in range(steps + 1):
        t = s / steps
        r = hr * 1.05 * (1 - t) ** 1.1 + 0.004
        z = base_z + height * t - 0.06 * t ** 3
        y = cy + 0.16 * t ** 2.5
        rings.append([bm.verts.new((cx + math.cos(2 * math.pi * i / seg) * r, y + math.sin(2 * math.pi * i / seg) * r, z)) for i in range(seg)])
    for s in range(steps):
        for i in range(seg):
            j = (i + 1) % seg
            bm.faces.new((rings[s][i], rings[s][j], rings[s + 1][j], rings[s + 1][i]))
    tip = bm.verts.new((cx, cy + 0.16, base_z + height - 0.06 + 0.01))
    for i in range(seg):
        bm.faces.new((rings[-1][i], rings[-1][(i + 1) % seg], tip))
    finish(new_obj("hat_cone", bm), "Head", hat_mat)

    # 光る帯
    finish(ring_band("hat_band", cx, cy, base_z + 0.03, hr * 1.0, hr * 1.0, 0.04, 0.012), "Head", band_mat)

    # マント(肩から膝の上まで。背中側に広がる)
    # 高さごとに背中の一番後ろ(y が最大)を測り、そこから少し離して沿わせる。下へ行くほど少し広がる
    cape_mat = make_mat("cape", (0.16, 0.06, 0.26), rough=0.8)
    bm = bmesh.new(); cols = 12; rows_n = 12
    grid = []
    mw = body.matrix_world
    pts = [mw @ v.co for v in body.data.vertices]
    back_max = 0.0
    for r in range(rows_n + 1):
        t = r / rows_n
        z = 1.56 - (1.56 - 0.62) * t
        half = 0.16 + 0.14 * t
        ys = [p.y for p in pts if abs(p.z - z) < 0.04 and abs(p.x) < half]
        back_max = max(back_max, max(ys) if ys else 0.0)   # 上から下へ、一番出っ張った所より内側には入らない
        row = []
        for c in range(cols + 1):
            u = c / cols * 2 - 1
            y = back_max + 0.025 + 0.06 * t ** 1.5 + 0.02 * (1 - u * u) - 0.03 * u * u * (1 - t)
            row.append(bm.verts.new((u * half, y, z)))
        grid.append(row)
    for r in range(rows_n):
        for c in range(cols):
            bm.faces.new((grid[r][c], grid[r][c + 1], grid[r + 1][c + 1], grid[r + 1][c]))
    finish(new_obj("cape", bm), "Spine2", cape_mat, solidify=0.01)



# ================================================================ 武闘家(パワー)
def build_power():
    process_images(tint_diffuse((0.95, 0.72, 0.62), 1.1, 0.015))
    red  = make_mat("cloth_red", (0.70, 0.05, 0.04), rough=0.75)
    gold = make_mat("gold", (0.85, 0.55, 0.10), rough=0.35, emit=(1.0, 0.6, 0.1), emit_strength=0.25)

    # はちまき(おでこ)
    z = 1.845
    x0, x1, y0, y1 = body_slice(z - 0.02, z + 0.02, 0.2)
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    finish(ring_band("headband", cx, cy, z, (x1 - x0) / 2 + 0.003, (y1 - y0) / 2 + 0.003, 0.045, 0.012), "Head", red)
    back = Vector((cx, y1 + 0.01, z))
    for k, side in enumerate([-1, 1]):
        pts = [back + Vector((side * (0.015 + 0.03 * t), 0.06 * t + 0.10 * t * t, -0.20 * t - 0.03 * math.sin(t * 3))) for t in [i / 8 for i in range(9)]]
        finish(ribbon(f"headband_tail{k}", pts, 0.04), "Head", red, solidify=0.006)

    # 帯(腰)
    z = 1.08
    x0, x1, y0, y1 = body_slice(z - 0.03, z + 0.03, 0.3)
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    finish(ring_band("belt", cx, cy, z, (x1 - x0) / 2 + 0.004, (y1 - y0) / 2 + 0.004, 0.075, 0.016), "Hips", red)
    # 結び目と垂れ(前)
    front = Vector((cx + 0.05, y0 - 0.02, z))
    bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=16, v_segments=10, radius=0.035)
    for v in bm.verts:
        v.co = Vector((v.co.x * 1.2, v.co.y * 0.6, v.co.z * 0.9)) + front
    finish(new_obj("belt_knot", bm), "Hips", red)
    for k, (dx, ln) in enumerate([(-0.02, 0.26), (0.035, 0.22)]):
        pts = [front + Vector((dx + 0.02 * t, -0.01 - 0.03 * t, -0.02 - ln * t)) for t in [i / 6 for i in range(7)]]
        finish(ribbon(f"belt_tail{k}", pts, 0.045), "Hips", red, solidify=0.006)

    # リストバンド(手首の少し上)
    for side in ["Left", "Right"]:
        r = limb_radius(side + "ForeArm", 0.82)
        finish(tube_on_bone(f"wrist_{side}", side + "ForeArm", 0.72, 0.92, r + 0.006), side + "ForeArm", gold)


if KIND == "witch":
    build_witch()
else:
    build_power()

# ---------------------------------------------------------------- 書き出し(.x)
sys.argv = [sys.argv[0], "--", os.path.join(OUT_DIR, OUT_NAME + ".x"), SKEL, OUT_NAME]
runpy.run_path(os.path.join(os.path.dirname(os.path.abspath(__file__)), "export_x.py"), run_name="__main__")
