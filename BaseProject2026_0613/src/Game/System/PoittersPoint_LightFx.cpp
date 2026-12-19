//---------------------------------------------------------------------------
//! @file   PoittersPoint_LightFx.cpp
//! @brief  光の演出を描く共通処理
//---------------------------------------------------------------------------
#include "PoittersPoint_LightFx.h"

#include <algorithm>
#include <cmath>

namespace PoittersPoint::LightFx {

namespace {

int saved_cull_ = DX_CULLING_NONE;

VECTOR ToVec(const float3& v)
{
    return VGet((float)v.x, (float)v.y, (float)v.z);
}

//! @brief 加算合成で使う頂点の色(明るさは色に掛けておく)
COLOR_U8 ToColor(const float3& color, float alpha)
{
    const float a  = std::clamp(alpha, 0.0f, 1.0f);
    auto        ch = [&](float c) { return static_cast<BYTE>(std::clamp(c * a, 0.0f, 1.0f) * 255.0f); };
    return GetColorU8(ch((float)color.x), ch((float)color.y), ch((float)color.z), 255);
}

VERTEX3D MakeVertex(const float3& pos, const COLOR_U8& color)
{
    VERTEX3D v{};
    v.pos  = ToVec(pos);
    v.norm = VGet(0.0f, 1.0f, 0.0f);
    v.dif  = color;
    v.spc  = GetColorU8(0, 0, 0, 0);
    return v;
}

//! @brief 四角形(a0-a1 が片側、b0-b1 がもう片側)を2枚の三角形で足す
void PushQuad(std::vector<VERTEX3D>& out, const VERTEX3D& a0, const VERTEX3D& a1, const VERTEX3D& b0, const VERTEX3D& b1)
{
    out.push_back(a0);
    out.push_back(b0);
    out.push_back(a1);
    out.push_back(a1);
    out.push_back(b0);
    out.push_back(b1);
}

void Flush(const std::vector<VERTEX3D>& vertices)
{
    if(vertices.size() >= 3) {
        DrawPolygon3D(const_cast<VERTEX3D*>(vertices.data()), static_cast<int>(vertices.size() / 3), DX_NONE_GRAPH, TRUE);
    }
}

//! @brief 線分 root→tip に垂直で、カメラの方を向く横の向き
float3 SideVector(const float3& root, const float3& tip)
{
    const VECTOR cam  = GetCameraPosition();
    const float3 mid  = (root + tip) * 0.5f;
    const float3 view = float3(cam.x, cam.y, cam.z) - mid;
    const float3 dir  = tip - root;
    float3       side = cross(dir, view);
    const float  len  = (float)length(side);
    if(len < 0.0001f) {
        return {1.0f, 0.0f, 0.0f};
    }
    return side / len;
}

}    // namespace

void Begin()
{
    SetDrawBlendMode(DX_BLENDMODE_ADD, 255);
    SetWriteZBuffer3D(FALSE);
    SetUseLighting(FALSE);
    saved_cull_ = GetUseBackCulling();
    SetUseBackCulling(DX_CULLING_NONE);
}

void End()
{
    SetUseBackCulling(saved_cull_);
    SetUseLighting(TRUE);
    SetWriteZBuffer3D(TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void DrawBeam(const float3& root, const float3& tip, float width_root, float width_tip, const float3& color, float alpha)
{
    if(alpha <= 0.0f || (float)length(tip - root) < 0.001f) {
        return;
    }
    const float3   side = SideVector(root, tip);
    const COLOR_U8 c    = ToColor(color, alpha);
    // 先の色は少し暗くして、先へ向かって細く消えていくように見せる
    const COLOR_U8 c_tip = ToColor(color, alpha * 0.6f);

    std::vector<VERTEX3D> v;
    v.reserve(6);
    PushQuad(v,
             MakeVertex(root - side * (width_root * 0.5f), c),
             MakeVertex(root + side * (width_root * 0.5f), c),
             MakeVertex(tip - side * (width_tip * 0.5f), c_tip),
             MakeVertex(tip + side * (width_tip * 0.5f), c_tip));
    Flush(v);
}

void DrawBlade(const float3& root, const float3& tip, float width, const float3& color, float alpha)
{
    // 外側から順に: 広くぼんやりした光 → 色の濃い光 → 白い芯
    DrawBeam(root, tip, width, width * 0.45f, color, alpha * 0.35f);
    DrawBeam(root, tip, width * 0.5f, width * 0.2f, color, alpha * 0.8f);
    DrawBeam(root, tip, width * 0.18f, width * 0.05f, {1.0f, 1.0f, 1.0f}, alpha);
}

void DrawRing(const float3& center, float radius, float width, const float3& color, float alpha, float inner_alpha, int segments)
{
    if(alpha <= 0.0f || radius <= 0.0f) {
        return;
    }
    const float    inner = std::max(radius - width, 0.0f);
    const COLOR_U8 c_out = ToColor(color, alpha);
    const COLOR_U8 c_in  = ToColor(color, alpha * inner_alpha);

    std::vector<VERTEX3D> v;
    v.reserve(segments * 6);
    for(int i = 0; i < segments; ++i) {
        const float  a0 = TAU * static_cast<float>(i) / segments;
        const float  a1 = TAU * static_cast<float>(i + 1) / segments;
        const float3 d0 = {cosf(a0), 0.0f, sinf(a0)};
        const float3 d1 = {cosf(a1), 0.0f, sinf(a1)};
        PushQuad(v,
                 MakeVertex(center + d0 * inner, c_in),
                 MakeVertex(center + d1 * inner, c_in),
                 MakeVertex(center + d0 * radius, c_out),
                 MakeVertex(center + d1 * radius, c_out));
    }
    Flush(v);
}

void DrawDisc(const float3& center, float radius, const float3& color, float alpha, int segments)
{
    if(alpha <= 0.0f || radius <= 0.0f) {
        return;
    }
    const COLOR_U8 c_mid  = ToColor(color, alpha);
    const COLOR_U8 c_edge = ToColor(color, 0.0f);

    std::vector<VERTEX3D> v;
    v.reserve(segments * 3);
    for(int i = 0; i < segments; ++i) {
        const float a0 = TAU * static_cast<float>(i) / segments;
        const float a1 = TAU * static_cast<float>(i + 1) / segments;
        v.push_back(MakeVertex(center, c_mid));
        v.push_back(MakeVertex(center + float3(cosf(a1), 0.0f, sinf(a1)) * radius, c_edge));
        v.push_back(MakeVertex(center + float3(cosf(a0), 0.0f, sinf(a0)) * radius, c_edge));
    }
    Flush(v);
}

void DrawTrail(const std::vector<float3>& roots, const std::vector<float3>& tips, const std::vector<float>& alphas, const float3& color)
{
    const size_t n = std::min({roots.size(), tips.size(), alphas.size()});
    if(n < 2) {
        return;
    }
    std::vector<VERTEX3D> v;
    v.reserve((n - 1) * 6);
    for(size_t i = 0; i + 1 < n; ++i) {
        // 根元側は暗く、先(剣の先が通った所)ほど明るくして、弧の外側が光る軌跡にする
        PushQuad(v,
                 MakeVertex(roots[i], ToColor(color, alphas[i] * 0.15f)),
                 MakeVertex(tips[i], ToColor(color, alphas[i])),
                 MakeVertex(roots[i + 1], ToColor(color, alphas[i + 1] * 0.15f)),
                 MakeVertex(tips[i + 1], ToColor(color, alphas[i + 1])));
    }
    Flush(v);
}

void DrawSlash(const std::vector<float3>& points,
               const std::vector<float3>& sides,
               const std::vector<float>&  widths,
               const std::vector<float>&  alphas,
               const float3&              color)
{
    const size_t n = std::min({points.size(), sides.size(), widths.size(), alphas.size()});
    if(n < 2) {
        return;
    }
    const COLOR_U8        none = ToColor(color, 0.0f);
    std::vector<VERTEX3D> v;
    v.reserve((n - 1) * 12);
    for(size_t i = 0; i + 1 < n; ++i) {
        const float3   a_in  = points[i] - sides[i] * widths[i];
        const float3   a_out = points[i] + sides[i] * widths[i];
        const float3   b_in  = points[i + 1] - sides[i + 1] * widths[i + 1];
        const float3   b_out = points[i + 1] + sides[i + 1] * widths[i + 1];
        const COLOR_U8 ca    = ToColor(color, alphas[i]);
        const COLOR_U8 cb    = ToColor(color, alphas[i + 1]);
        // 内側の縁 → 中心、中心 → 外側の縁 の 2 枚
        PushQuad(v, MakeVertex(a_in, none), MakeVertex(points[i], ca), MakeVertex(b_in, none), MakeVertex(points[i + 1], cb));
        PushQuad(v, MakeVertex(points[i], ca), MakeVertex(a_out, none), MakeVertex(points[i + 1], cb), MakeVertex(b_out, none));
    }
    Flush(v);
}

}    // namespace PoittersPoint::LightFx
