# -*- coding: utf-8 -*-
"""DirectX .x(テキスト形式)を書き出す。骨の階層とアニメーションだけ(メッシュなし)。
DxLib はこのファイルを読み込めるので、変換ツールで .mv1 にする。
行列は DxLib と同じ並び(行ベクトル。m[12..14] が平行移動)。"""


def _mat(m):
    return ",".join("%.6f" % v for v in m) + ";;"


def write_x(path, frames, base_locals, anim_name, keys, ticks_per_second=30):
    """frames: [{'i','name','parent'}] / base_locals: {i: 16 floats}
    keys: {i: [ (tick, 16 floats), ... ]}"""
    children = {}
    for f in frames:
        children.setdefault(f["parent"], []).append(f)

    out = ["xof 0303txt 0032", "", "AnimTicksPerSecond {", " %d;" % ticks_per_second, "}", ""]

    def frame(f, depth):
        ind = " " * depth
        out.append('%sFrame %s {' % (ind, f["name"]))
        out.append("%s FrameTransformMatrix {" % ind)
        out.append("%s  %s" % (ind, _mat(base_locals[f["i"]])))
        out.append("%s }" % ind)
        for c in children.get(f["i"], []):
            frame(c, depth + 1)
        out.append("%s}" % ind)

    for root in children.get(-2, []):
        frame(root, 0)

    out.append("")
    out.append("AnimationSet %s {" % anim_name)
    for f in frames:
        ks = keys.get(f["i"])
        if not ks:
            continue
        out.append(" Animation {")
        out.append("  {%s}" % f["name"])
        out.append("  AnimationKey {")
        out.append("   4;")
        out.append("   %d;" % len(ks))
        lines = ["   %d;16;%s" % (t, _mat(m)) for t, m in ks]
        out.append(",\n".join(lines) + ";")
        out.append("  }")
        out.append(" }")
    out.append("}")
    with open(path, "w", encoding="ascii", newline="\n") as fp:
        fp.write("\n".join(out) + "\n")
