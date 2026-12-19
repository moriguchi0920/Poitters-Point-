# -*- coding: utf-8 -*-
"""Player のアニメーションを数値で作るスクリプト(Blender も FBX も使わない)。

使い方:  python make_anims.py [出力フォルダ]
  → <出力フォルダ>/<名前>.x を書き出す。convert.cmd で .mv1 に変換して data/Game/Models/Player/Anims/ に置く。

しくみ:
  - skeleton_rest.json / pose_idle0.json は Player.mv1(Mixamo の骨)から DxLib で読み出した骨の行列
  - 待機アニメの最初のポーズを土台にして、キーごとに「どの骨をどの向きに何度曲げるか」を書く
  - キーの間は骨ごとに回転を球面補間(slerp)して 30fps で全フレームを書き出す

座標(モデルの空間。DxLib と同じ):  上 +Y / 前 -Z / キャラクターの左 +X。単位は cm(ゲームでは 0.11 倍)
曲げる向きの目安(X 軸まわりの角度):
  腕・太もも  +  → 前へ上がる      ひざ  -  → 後ろへ曲がる
  胴体        +  → 後ろへ反る      -   → 前へかがむ
  腕を横へ上げる: 左腕は Z 軸まわり +、右腕は Z 軸まわり -
"""
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from xwriter import write_x  # noqa: E402

FPS = 30
P = "mixamorig:"

# ---------------------------------------------------------------------------
# 行列(DxLib と同じ行ベクトルの並び。16個の float、[12..14] が平行移動)
# ---------------------------------------------------------------------------


def mmul(a, b):
    return [sum(a[r * 4 + k] * b[k * 4 + c] for k in range(4)) for r in range(4) for c in range(4)]


def minv(m):
    # 回転 + 平行移動(拡大なし)の逆行列
    r = [m[0], m[4], m[8], 0, m[1], m[5], m[9], 0, m[2], m[6], m[10], 0, 0, 0, 0, 1]
    t = m[12:15]
    r[12] = -(t[0] * r[0] + t[1] * r[4] + t[2] * r[8])
    r[13] = -(t[0] * r[1] + t[1] * r[5] + t[2] * r[9])
    r[14] = -(t[0] * r[2] + t[1] * r[6] + t[2] * r[10])
    return r


def mtrans(x, y, z):
    return [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, y, z, 1]


def mrot(axis, deg):
    # 列ベクトルの Rodrigues を作り、行ベクトル用に転置する
    x, y, z = axis
    n = math.sqrt(x * x + y * y + z * z)
    x, y, z = x / n, y / n, z / n
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    t = 1 - c
    col = [
        [t * x * x + c, t * x * y - s * z, t * x * z + s * y],
        [t * x * y + s * z, t * y * y + c, t * y * z - s * x],
        [t * x * z - s * y, t * y * z + s * x, t * z * z + c],
    ]
    return [col[0][0], col[1][0], col[2][0], 0, col[0][1], col[1][1], col[2][1], 0, col[0][2], col[1][2], col[2][2], 0, 0, 0, 0, 1]


def to_quat(m):
    # 行ベクトルの 3x3 → 列ベクトルの回転行列 R(R[i][j] = m[j*4+i])
    r00, r01, r02 = m[0], m[4], m[8]
    r10, r11, r12 = m[1], m[5], m[9]
    r20, r21, r22 = m[2], m[6], m[10]
    tr = r00 + r11 + r22
    if tr > 0:
        s = math.sqrt(tr + 1.0) * 2
        q = [0.25 * s, (r21 - r12) / s, (r02 - r20) / s, (r10 - r01) / s]
    elif r00 > r11 and r00 > r22:
        s = math.sqrt(1.0 + r00 - r11 - r22) * 2
        q = [(r21 - r12) / s, 0.25 * s, (r01 + r10) / s, (r02 + r20) / s]
    elif r11 > r22:
        s = math.sqrt(1.0 + r11 - r00 - r22) * 2
        q = [(r02 - r20) / s, (r01 + r10) / s, 0.25 * s, (r12 + r21) / s]
    else:
        s = math.sqrt(1.0 + r22 - r00 - r11) * 2
        q = [(r10 - r01) / s, (r02 + r20) / s, (r12 + r21) / s, 0.25 * s]
    return q  # w, x, y, z


def from_quat(q, t):
    w, x, y, z = q
    col = [
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)],
    ]
    return [col[0][0], col[1][0], col[2][0], 0, col[0][1], col[1][1], col[2][1], 0, col[0][2], col[1][2], col[2][2], 0, t[0], t[1], t[2], 1]


def slerp(a, b, t):
    d = sum(i * j for i, j in zip(a, b))
    if d < 0:
        b, d = [-v for v in b], -d
    if d > 0.9995:
        r = [i + (j - i) * t for i, j in zip(a, b)]
    else:
        th = math.acos(d)
        sa, sb = math.sin((1 - t) * th) / math.sin(th), math.sin(t * th) / math.sin(th)
        r = [i * sa + j * sb for i, j in zip(a, b)]
    n = math.sqrt(sum(v * v for v in r))
    return [v / n for v in r]


EASE = {
    "linear": lambda t: t,
    "inout": lambda t: t * t * (3 - 2 * t),
    "out": lambda t: 1 - (1 - t) ** 3,  # 速く動いて、ゆっくり止まる
    "in": lambda t: t ** 3,  # ゆっくり動き出して、速く当たる
}

# ---------------------------------------------------------------------------
# 骨
# ---------------------------------------------------------------------------
with open(os.path.join(HERE, "skeleton_rest.json"), encoding="utf-8") as fp:
    SKELETON = [f for f in json.load(fp) if f["name"].startswith(P)]
with open(os.path.join(HERE, "pose_idle0.json"), encoding="utf-8") as fp:
    IDLE = {f["i"]: f["local"] for f in json.load(fp)}

BY_NAME = {f["name"][len(P):]: f for f in SKELETON}
ORDER = [f["i"] for f in SKELETON]  # 親が先に並んでいる
PARENT = {f["i"]: f["parent"] for f in SKELETON}
CHILDREN = {}
for f in SKELETON:
    CHILDREN.setdefault(f["parent"], []).append(f["i"])


def subtree(i):
    out = [i]
    for c in CHILDREN.get(i, []):
        out += subtree(c)
    return out


class Pose:
    """待機ポーズから始めて、骨をモデルの空間で回していく"""

    def __init__(self):
        self.world = {}
        for i in ORDER:
            p = PARENT[i]
            self.world[i] = mmul(IDLE[i], self.world[p]) if p in self.world else list(IDLE[i])

    def pos(self, bone):
        return self.world[BY_NAME[bone]["i"]][12:15]

    def _apply(self, bone, m):
        for i in subtree(BY_NAME[bone]["i"]):
            self.world[i] = mmul(self.world[i], m)

    def rot(self, bone, axis, deg, pivot=None):
        """骨(とその先)を関節を中心に回す。axis はモデルの空間の向き"""
        p = pivot if pivot is not None else self.pos(bone)
        self._apply(bone, mmul(mmul(mtrans(-p[0], -p[1], -p[2]), mrot(axis, deg)), mtrans(*p)))
        return self

    def bend(self, bone, deg):
        return self.rot(bone, (1, 0, 0), deg)

    def both(self, side_bone, deg, axis=(1, 0, 0), mirror=False):
        """左右の同じ骨を回す(mirror=True なら右は逆向き。腕を横へ上げる時など)"""
        self.rot("Left" + side_bone, axis, deg)
        self.rot("Right" + side_bone, axis, -deg if mirror else deg)
        return self

    def move(self, x=0.0, y=0.0, z=0.0):
        self._apply("Hips", mtrans(x, y, z))
        return self

    def place(self, x=None, z=None):
        """腰の水平位置を決める"""
        h = self.pos("Hips")
        return self.move(0 if x is None else x - h[0], 0, 0 if z is None else z - h[2])

    def ground(self, contacts):
        """contacts: {骨: 高さ}。どれか一つがちょうどその高さに来るよう全体を上下させる(他は上に来る)"""
        dy = min(self.pos(b)[1] - h for b, h in contacts.items())
        return self.move(0, -dy, 0)

    def locals(self):
        out = {}
        for i in ORDER:
            p = PARENT[i]
            out[i] = mmul(self.world[i], minv(self.world[p])) if p in self.world else list(self.world[i])
        return out


# よく使う接地のしかた
FEET = {"LeftFoot": 10.0, "RightFoot": 10.0, "LeftToeBase": 1.0, "RightToeBase": 1.0}
BACK = {"Hips": 12.0, "Spine1": 11.0, "Spine2": 12.0, "Head": 10.0, "LeftFoot": 8.0, "RightFoot": 8.0}
BELLY = {"Spine1": 13.0, "Spine2": 14.0, "Head": 11.0, "Hips": 13.0, "LeftLeg": 7.0, "RightLeg": 7.0}
SIT = {"Hips": 11.0, "LeftFoot": 9.0, "RightFoot": 9.0, "LeftToeBase": 1.0, "RightToeBase": 1.0}


def lean(p, deg):
    """胴体ごと(腰から上)を前後に傾ける。+ で後ろへ反る"""
    return p.rot("Spine", (1, 0, 0), deg)


def whole(p, deg, axis=(1, 0, 0)):
    """体全体を腰を中心に回す。+ で後ろへ倒れる"""
    return p.rot("Hips", axis, deg)


def bake(keys):
    """keys: [(frame, Pose, ease)] → {骨: [(frame, 行列)]}"""
    poses = [(f, p.locals(), e) for f, p, e in keys]
    out = {i: [] for i in ORDER}
    for k in range(len(poses) - 1):
        f0, a, _ = poses[k]
        f1, b, ease = poses[k + 1]
        for f in range(f0, f1 + (1 if k == len(poses) - 2 else 0)):
            t = EASE[ease]((f - f0) / float(f1 - f0))
            for i in ORDER:
                qa, qb = to_quat(a[i]), to_quat(b[i])
                ta, tb = a[i][12:15], b[i][12:15]
                tt = [x + (y - x) * t for x, y in zip(ta, tb)]
                out[i].append((f, from_quat(slerp(qa, qb, t), tt)))
    return out


# ---------------------------------------------------------------------------
# ポーズ
# ---------------------------------------------------------------------------
def idle():
    return Pose()


def lying_on_back():
    """仰向けに倒れて止まった形(ダウンの最後・起き上がりの最初)"""
    p = Pose()
    p.both("UpLeg", 8).both("Leg", -18)
    p.both("Arm", 62, axis=(0, 0, 1), mirror=True).both("ForeArm", 35, axis=(0, 0, 1), mirror=True)
    p.rot("Head", (0, 1, 0), 18)
    whole(p, 90)
    return p.place(0, 12).ground(BACK)


def down_keys():
    # 0: 当たった瞬間。のけぞり、腕が前へ投げ出される
    k0 = Pose()
    k0.both("Arm", 55).both("Arm", 25, axis=(0, 0, 1), mirror=True).both("ForeArm", 25)
    k0.both("UpLeg", 12).both("Leg", -22)
    k0.rot("Head", (1, 0, 0), 22)
    lean(k0, 24)
    k0.place(0, 2).ground(FEET)

    # 5: 後ろへ倒れていく。脚が浮き、腕は上へ
    k1 = Pose()
    k1.both("Arm", 110).both("Arm", 30, axis=(0, 0, 1), mirror=True).both("ForeArm", 30)
    k1.both("UpLeg", 35).both("Leg", -40)
    k1.rot("Head", (1, 0, 0), -12)
    lean(k1, 10)
    whole(k1, 45)
    k1.place(0, 7).ground({"LeftFoot": 14.0, "RightFoot": 14.0, "Hips": 40.0})

    # 10: 背中から落ちる。脚がはね上がる
    k2 = Pose()
    k2.both("Arm", 75, axis=(0, 0, 1), mirror=True).both("ForeArm", 20, axis=(0, 0, 1), mirror=True)
    k2.both("UpLeg", 42).both("Leg", -35)
    k2.rot("Head", (1, 0, 0), -20)
    whole(k2, 92)
    k2.place(0, 12).ground(BACK)

    # 13: はね返り(脚が落ちる)
    k3 = Pose()
    k3.both("Arm", 68, axis=(0, 0, 1), mirror=True).both("ForeArm", 30, axis=(0, 0, 1), mirror=True)
    k3.both("UpLeg", 14).both("Leg", -12)
    k3.rot("Head", (1, 0, 0), -8)
    whole(k3, 88)
    k3.place(0, 12).ground(BACK)

    return [(0, k0, "out"), (5, k1, "in"), (10, k2, "in"), (13, k3, "out"), (18, lying_on_back(), "inout")]


def getup_keys():
    # 6: 上半身を起こす。手を後ろについて、ひざを立てる
    k1 = Pose()
    k1.both("UpLeg", 75).both("Leg", -125)
    k1.both("Arm", -35).both("Arm", 18, axis=(0, 0, 1), mirror=True)
    k1.rot("Head", (1, 0, 0), -10)
    lean(k1, 8)
    whole(k1, 38)
    k1.place(0, 12).ground(SIT)

    # 12: しゃがむ(重心を足の上へ)
    k2 = Pose()
    k2.both("UpLeg", 105).both("Leg", -130)
    k2.both("Arm", 45).both("ForeArm", 30)
    lean(k2, -32)
    k2.place(0, 4).ground(FEET)

    # 18: 立ち上がりかけ
    k3 = Pose()
    k3.both("UpLeg", 35).both("Leg", -55)
    k3.both("Arm", 15)
    lean(k3, -12)
    k3.place(0, 1).ground(FEET)

    return [(0, lying_on_back(), "inout"), (6, k1, "out"), (12, k2, "inout"), (18, k3, "inout"), (24, idle(), "inout")]


def dodge_keys():
    # 3: かがんで踏み切る。腕を後ろへ引く
    k1 = Pose()
    k1.both("UpLeg", 55).both("Leg", -75)
    k1.both("Arm", -40).both("ForeArm", 15)
    lean(k1, -30)
    k1.place(0, 0).ground(FEET)

    # 8: 頭から飛び込む。腕を前へ伸ばし、脚は後ろへ
    k2 = Pose()
    k2.both("Arm", 165).both("ForeArm", 10)
    k2.rot("LeftUpLeg", (1, 0, 0), -12).rot("RightUpLeg", (1, 0, 0), 4).both("Leg", -20)
    k2.rot("Head", (1, 0, 0), 25)
    whole(k2, -78)
    k2.place(0, -8).ground({"Hips": 30.0})

    # 11: 胸から着地(すべり込み)
    k3 = Pose()
    k3.both("Arm", 150).both("Arm", 15, axis=(0, 0, 1), mirror=True).both("ForeArm", 25)
    k3.both("UpLeg", -6).both("Leg", -25)
    k3.rot("Head", (1, 0, 0), 30)
    whole(k3, -88)
    k3.place(0, -12).ground(BELLY)

    # 20: 伏せたまま、手を胸の横について起き上がる準備
    k4 = Pose()
    k4.both("Arm", 70).both("Arm", 40, axis=(0, 0, 1), mirror=True).both("ForeArm", -60)
    k4.both("UpLeg", -4).both("Leg", -15)
    k4.rot("Head", (1, 0, 0), 30)
    whole(k4, -82)
    k4.place(0, -12).ground(BELLY)

    # 25: 腕で押して、しゃがみへ
    k5 = Pose()
    k5.both("UpLeg", 100).both("Leg", -125)
    k5.both("Arm", 40).both("ForeArm", 25)
    lean(k5, -35)
    k5.place(0, -5).ground(FEET)

    return [(0, idle(), "out"), (3, k1, "inout"), (8, k2, "out"), (11, k3, "in"), (20, k4, "inout"), (25, k5, "out"), (29, idle(), "inout")]


def special_slash_keys():
    """騎士の必殺技「円形の斬撃」。体全体の回転(ComponentSpecialCircleSlash がモデルを Y 軸で回す)と合わせて使う
    溜め 0.6 秒(18 フレーム) → 回転斬り 0.5 秒で 2 回転(15 フレーム) → 戻り 0.5 秒(15 フレーム)
    回転の間は右腕を真横へ伸ばしたまま(剣が水平に円を描く)
    剣は右手の骨の X(握りこぶしの親指側)に出る。腕・手を先に曲げ、そのあと胴体をひねる(ひねりで腕ごと回る)"""

    def crouch(p, knee, lean_deg, stance=12):
        p.rot("LeftUpLeg", (0, 0, 1), stance).rot("RightUpLeg", (0, 0, 1), -stance)
        p.both("UpLeg", knee).both("Leg", -knee * 1.45)
        lean(p, lean_deg)

    # 6: 構え始め。右手を胸の前へ引き寄せ、剣を立てる。少し沈む
    k1 = Pose()
    k1.rot("RightArm", (0, 0, 1), 35).rot("RightArm", (1, 0, 0), 30).rot("RightForeArm", (1, 0, 0), 55)
    k1.rot("RightHand", (0, 1, 0), 150)
    k1.rot("LeftArm", (0, 0, 1), 25).rot("LeftArm", (1, 0, 0), 25)
    crouch(k1, 25, -8, 8)
    k1.rot("Spine", (0, 1, 0), -20)
    k1.place(0, 0).ground(FEET)

    # 16: 溜め切り。深く沈み、胴体を大きく左へひねる。剣は肩の上で立てて光を集める。左手は前へ突き出して狙う
    k2 = Pose()
    k2.rot("RightArm", (0, 0, 1), 48).rot("RightArm", (1, 0, 0), 22).rot("RightForeArm", (1, 0, 0), 70)
    k2.rot("RightHand", (0, 1, 0), 165).rot("RightHand", (1, 0, 0), -20)
    k2.rot("LeftArm", (0, 0, 1), 70).rot("LeftArm", (1, 0, 0), 35).rot("LeftForeArm", (0, 0, 1), 15)
    crouch(k2, 55, -20, 16)
    k2.rot("Spine", (0, 1, 0), -48).rot("Head", (0, 1, 0), 30)
    k2.place(0, 0).ground(FEET)

    # 18: 力をためて震える(わずかに深く)
    k3 = Pose()
    k3.rot("RightArm", (0, 0, 1), 50).rot("RightArm", (1, 0, 0), 20).rot("RightForeArm", (1, 0, 0), 72)
    k3.rot("RightHand", (0, 1, 0), 168).rot("RightHand", (1, 0, 0), -22)
    k3.rot("LeftArm", (0, 0, 1), 72).rot("LeftArm", (1, 0, 0), 35).rot("LeftForeArm", (0, 0, 1), 15)
    crouch(k3, 60, -22, 17)
    k3.rot("Spine", (0, 1, 0), -52).rot("Head", (0, 1, 0), 32)
    k3.place(0, 0).ground(FEET)

    # 20: 抜き放つ。右腕を真横へ伸ばし、剣は外へ水平に。胴体のひねりがほどける
    k4 = Pose()
    k4.rot("RightArm", (0, 0, 1), -88).rot("RightArm", (1, 0, 0), 8)
    k4.rot("RightHand", (0, 1, 0), 80)
    k4.rot("LeftArm", (0, 0, 1), 55).rot("LeftArm", (1, 0, 0), -10).rot("LeftForeArm", (1, 0, 0), 40)
    crouch(k4, 45, -14, 16)
    k4.rot("Spine", (0, 1, 0), 18)
    k4.place(0, 0).ground(FEET)

    # 31: 回り切り。腕は伸ばしたまま、胴体はさらに先へ
    k5 = Pose()
    k5.rot("RightArm", (0, 0, 1), -84).rot("RightArm", (1, 0, 0), 2)
    k5.rot("RightHand", (0, 1, 0), 70)
    k5.rot("LeftArm", (0, 0, 1), 50).rot("LeftArm", (1, 0, 0), -15).rot("LeftForeArm", (1, 0, 0), 45)
    crouch(k5, 42, -12, 16)
    k5.rot("Spine", (0, 1, 0), 30)
    k5.place(0, 0).ground(FEET)

    # 37: 決め。少し起き、剣を斜め下へ払って止める
    k6 = Pose()
    k6.rot("RightArm", (0, 0, 1), -55).rot("RightArm", (1, 0, 0), 15)
    k6.rot("RightHand", (0, 1, 0), 40).rot("RightHand", (0, 0, 1), 35)
    k6.rot("LeftArm", (0, 0, 1), 30)
    crouch(k6, 25, -6, 12)
    k6.rot("Spine", (0, 1, 0), 12)
    k6.place(0, 0).ground(FEET)

    return [(0, idle(), "inout"), (6, k1, "out"), (16, k2, "inout"), (18, k3, "in"), (20, k4, "out"),
            (31, k5, "linear"), (37, k6, "inout"), (48, idle(), "inout")]


ANIMS = {
    "Down": down_keys,      # 吹き飛んで仰向けに倒れる(最後のポーズのまま止まる)
    "GetUp": getup_keys,    # 仰向けから起き上がる
    "Dodge": dodge_keys,    # 頭から飛び込んで、伏せて、起き上がる(回避の 0.97 秒に合わせて 29 フレーム)
    "SpecialSlash": special_slash_keys,    # 騎士の必殺技「円形の斬撃」(1.6 秒 = 48 フレーム。溜め 18・回転 15・戻り 15)
}


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "out")
    os.makedirs(out_dir, exist_ok=True)
    base = {f["i"]: f["base"] for f in SKELETON}
    for name, fn in ANIMS.items():
        keys = bake(fn())
        path = os.path.join(out_dir, name + ".x")
        write_x(path, SKELETON, base, name, keys, FPS)
        print("wrote", path, "frames", len(next(iter(keys.values()))))


if __name__ == "__main__":
    main()
