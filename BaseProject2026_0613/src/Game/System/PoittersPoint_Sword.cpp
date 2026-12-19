//---------------------------------------------------------------------------
//! @file   PoittersPoint_Sword.cpp
//! @brief  手に持たせる剣を三角形で描く
//---------------------------------------------------------------------------
#include "PoittersPoint_Sword.h"
#include "PoittersPoint_LightFx.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace PoittersPoint::Sword {

namespace {

//! @brief 剣の空間(u: 刃の向き / v: 刃の幅の向き / w: 刃の平らな面の向き)からワールドへ
struct Basis
{
    float3 o, u, v, w;
    float3 At(float a, float b, float c) const { return o + u * a + v * b + w * c; }
};

//! @brief 面ごとに明るさを変える(上とカメラの方から光が来る。少し金属らしく、正面で強く光る)
COLOR_U8 Shade(const float3& base, const float3& normal, const float3& emissive, float alpha)
{
    const VECTOR cam      = GetCameraPosition();
    const VECTOR target   = GetCameraTarget();
    const float3 to_cam   = normalize(float3(cam.x - target.x, cam.y - target.y, cam.z - target.z));
    const float3 key      = normalize(to_cam + float3(0.0f, 1.2f, 0.0f));
    const float  diffuse  = std::max(0.0f, (float)dot(normal, key));
    const float  facing   = std::abs((float)dot(normal, to_cam));
    const float  specular = std::pow(facing, 12.0f) * 0.8f;
    const float  light    = 0.38f + 0.62f * diffuse;

    auto ch = [&](float b, float e) { return static_cast<BYTE>(std::clamp(b * light + specular + e, 0.0f, 1.0f) * 255.0f); };
    return GetColorU8(ch((float)base.x, (float)emissive.x),
                      ch((float)base.y, (float)emissive.y),
                      ch((float)base.z, (float)emissive.z),
                      static_cast<int>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f));
}

class Mesh
{
public:
    //! @brief 平らな三角形(法線は 3 点から求める。表裏どちらから見ても同じ明るさ)
    void Tri(const float3& a, const float3& b, const float3& c, const float3& base, const float3& emissive, float alpha)
    {
        float3      n   = cross(b - a, c - a);
        const float len = (float)length(n);
        if(len < 1e-6f) {
            return;
        }
        n                  /= len;
        const COLOR_U8 col  = Shade(base, n, emissive, alpha);
        for(const float3* p : {&a, &b, &c}) {
            VERTEX3D v{};
            v.pos  = VGet((float)p->x, (float)p->y, (float)p->z);
            v.norm = VGet((float)n.x, (float)n.y, (float)n.z);
            v.dif  = col;
            v.spc  = GetColorU8(0, 0, 0, 0);
            vertices_.push_back(v);
        }
    }
    void Quad(const float3& a, const float3& b, const float3& c, const float3& d, const float3& base, const float3& emissive, float alpha)
    {
        Tri(a, b, c, base, emissive, alpha);
        Tri(a, c, d, base, emissive, alpha);
    }
    //! @brief 箱(剣の空間で u0〜u1・幅 hv・厚み hw)
    void Box(const Basis& s, float u0, float u1, float hv, float hw, const float3& base, const float3& emissive, float alpha)
    {
        float3 p[8];
        for(int i = 0; i < 8; i++) {
            p[i] = s.At(i & 1 ? u1 : u0, i & 2 ? hv : -hv, i & 4 ? hw : -hw);
        }
        Quad(p[0], p[1], p[3], p[2], base, emissive, alpha);
        Quad(p[4], p[6], p[7], p[5], base, emissive, alpha);
        Quad(p[0], p[4], p[5], p[1], base, emissive, alpha);
        Quad(p[2], p[3], p[7], p[6], base, emissive, alpha);
        Quad(p[0], p[2], p[6], p[4], base, emissive, alpha);
        Quad(p[1], p[5], p[7], p[3], base, emissive, alpha);
    }
    //! @brief 八面体(柄頭・つばの宝石)
    void Gem(const Basis& s, float u, float r, float ru, const float3& base, const float3& emissive, float alpha)
    {
        const float3 top = s.At(u + ru, 0, 0), bottom = s.At(u - ru, 0, 0);
        const float3 ring[4] = {s.At(u, r, 0), s.At(u, 0, r), s.At(u, -r, 0), s.At(u, 0, -r)};
        for(int i = 0; i < 4; i++) {
            Tri(top, ring[i], ring[(i + 1) % 4], base, emissive, alpha);
            Tri(bottom, ring[(i + 1) % 4], ring[i], base, emissive, alpha);
        }
    }
    void Flush()
    {
        if(vertices_.size() >= 3) {
            DrawPolygon3D(vertices_.data(), static_cast<int>(vertices_.size() / 3), DX_NONE_GRAPH, TRUE);
        }
        vertices_.clear();
    }

private:
    std::vector<VERTEX3D> vertices_;
};

float EaseOut(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
}

}    // namespace

SwordFrame MakeFrameFromHand(const matrix& hand, float palm_offset)
{
    float3 ax = normalize(hand._11_12_13);    // 親指側 = 刃の向き
    float3 ay = normalize(hand._21_22_23);    // 指先 = 刃の幅の向き(握ると指の付け根が刃の向きを向く)
    ay        = normalize(ay - ax * (float)dot(ay, ax));

    SwordFrame frame;
    frame.blade = ax;
    frame.edge  = ay;
    frame.grip  = hand._41_42_43 + ay * palm_offset;
    return frame;
}

void GetBladeEnds(const SwordFrame& frame, const SwordStyle& style, float reveal, float3& root, float3& tip)
{
    root = frame.grip + frame.blade * 0.35f;
    tip  = frame.grip + frame.blade * (0.35f + style.blade_length * EaseOut(reveal));
}

void Draw(const SwordFrame& frame, const SwordStyle& style, float reveal, float power)
{
    if(reveal <= 0.0f) {
        return;
    }
    const float alpha = std::clamp(reveal * 2.5f, 0.0f, 1.0f);    // 現れ始めは透けている
    const float white = 1.0f - EaseOut(reveal);                   // 現れる時は白く光る
    const float glow  = std::clamp(power, 0.0f, 1.0f);

    Basis s;
    s.u = normalize(frame.blade);
    s.v = normalize(frame.edge);
    s.w = normalize(cross(s.u, s.v));
    s.o = frame.grip;

    const float3 none     = {0.0f, 0.0f, 0.0f};
    const float3 hot      = float3(1.0f, 1.0f, 1.0f) * white;
    const float3 gold_em  = style.gold * (0.15f + 0.35f * glow) + hot;
    const float3 steel_em = style.gold * (0.08f + 0.30f * glow) + hot;

    //--- 柄・つば・柄頭(つばの手前 0.35 が刃の根元) ---
    const float guard_u = 0.35f;
    Mesh        mesh;
    mesh.Box(s, -style.grip_length, 0.0f, 0.26f, 0.26f, style.leather, hot, alpha);                                                // 柄
    mesh.Box(s, 0.0f, guard_u, style.guard_width * 0.5f, 0.38f, style.gold, gold_em, alpha);                                       // つば
    mesh.Box(s, guard_u * 0.2f, guard_u * 0.8f, style.guard_width * 0.5f + 0.35f, 0.22f, style.gold * 0.8f, gold_em, alpha);       // つばの先(少し張り出す)
    mesh.Gem(s, guard_u * 0.5f, 0.5f, 0.5f, float3(0.35f, 0.65f, 1.0f), float3(0.1f, 0.3f, 0.6f) * (0.5f + glow) + hot, alpha);    // つばの宝石
    mesh.Gem(s, -style.grip_length - 0.35f, 0.48f, 0.48f, style.gold, gold_em, alpha);                                             // 柄頭

    //--- 刃: しのぎ(厚い中心線)と刃先(薄い縁)の菱形の断面。先の 16% でとがる ---
    const float len = style.blade_length * EaseOut(reveal);
    if(len > 0.05f) {
        const float point = std::min(len, style.blade_length * 0.16f);
        const float body  = len - point;
        const float hw0 = style.blade_width * 0.5f, hw1 = style.blade_width * 0.42f;
        const float ht0 = 0.16f, ht1 = 0.12f;
        struct Ring
        {
            float u, hv, hw;
        };
        const Ring rings[] = {
            {              guard_u,                hw0,                ht0},
            {guard_u + body * 0.5f, (hw0 + hw1) * 0.5f, (ht0 + ht1) * 0.5f},
            {       guard_u + body,                hw1,                ht1},
            {        guard_u + len,               0.0f,               0.0f}
        };
        for(int i = 0; i + 1 < 4; i++) {
            const Ring&  a    = rings[i];
            const Ring&  b    = rings[i + 1];
            const float3 a_e1 = s.At(a.u, a.hv, 0), a_f = s.At(a.u, 0, a.hw), a_e2 = s.At(a.u, -a.hv, 0), a_b = s.At(a.u, 0, -a.hw);
            const float3 b_e1 = s.At(b.u, b.hv, 0), b_f = s.At(b.u, 0, b.hw), b_e2 = s.At(b.u, -b.hv, 0), b_b = s.At(b.u, 0, -b.hw);
            mesh.Quad(a_e1, b_e1, b_f, a_f, style.steel, steel_em, alpha);
            mesh.Quad(a_f, b_f, b_e2, a_e2, style.steel, steel_em, alpha);
            mesh.Quad(a_e2, b_e2, b_b, a_b, style.steel, steel_em, alpha);
            mesh.Quad(a_b, b_b, b_e1, a_e1, style.steel, steel_em, alpha);
        }
        // 根元のふた(つばに隠れるが、透けている間に穴が見えないように)
        const Ring& r0 = rings[0];
        mesh.Quad(s.At(r0.u, r0.hv, 0), s.At(r0.u, 0, r0.hw), s.At(r0.u, -r0.hv, 0), s.At(r0.u, 0, -r0.hw), style.steel, steel_em, alpha);
    }

    // 実体: 半透明で、Z を書く(キャラクターや光と前後が合うように)
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
    SetUseLighting(FALSE);
    const int cull = GetUseBackCulling();
    SetUseBackCulling(DX_CULLING_NONE);
    SetUseZBuffer3D(TRUE);
    SetWriteZBuffer3D(alpha >= 0.99f ? TRUE : FALSE);
    mesh.Flush();
    SetUseBackCulling(cull);
    SetUseLighting(TRUE);
    SetWriteZBuffer3D(TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

    //--- 光: 刃の溝(両面)と、刃を包む光。力をためるほど強く ---
    if(len > 0.05f) {
        const float3 root = s.At(guard_u, 0, 0);
        const float3 tip  = s.At(guard_u + len, 0, 0);
        const float  a    = 0.25f + 0.75f * glow;
        LightFx::Begin();
        for(float side : {1.0f, -1.0f}) {
            const float3 off = s.w * (0.17f * side);
            LightFx::DrawBeam(root + s.u * 0.2f + off, root + s.u * (len * 0.78f) + off, 0.28f, 0.12f, float3(1.0f, 0.95f, 0.8f), a);
        }
        // 刃を包む光は細く(太いと剣ではなく平たい三角に見える)。根元と先を細くして、刃の形に沿わせる
        const float3 r2 = root + s.u * (len * 0.06f);
        LightFx::DrawBeam(r2, tip, style.blade_width * (1.1f + 0.6f * glow), style.blade_width * 0.35f, style.gold, (0.1f + 0.35f * glow) * alpha);
        LightFx::DrawBeam(
            r2, tip, style.blade_width * (0.6f + 0.3f * glow), style.blade_width * 0.15f, float3(1.0f, 0.95f, 0.8f), (0.1f + 0.3f * glow + white) * alpha);
        LightFx::End();
    }
}

}    // namespace PoittersPoint::Sword
