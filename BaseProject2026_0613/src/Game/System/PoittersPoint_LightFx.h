#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_LightFx.h
//! @brief  光の演出を描く共通処理(必殺技の光の剣・軌跡・地面の輪など)
//! @details 加算合成で、Z バッファは参照するが書き込まない(キャラクターに隠れ、後ろの物を消さない)。
//!          画像を使わず三角形で描くので、色・太さ・長さを自由に変えられる。
//!          使い方: Begin() → Draw〇〇 を何回か → End()(Begin〜End の間で描画の設定を切り替えている)
//!          色は 0〜1。alpha は明るさの倍率(加算なので 0 で見えない)
//---------------------------------------------------------------------------
#include <System/Scene.h>

#include <vector>

namespace PoittersPoint::LightFx {

//! @brief 光を描く前の設定(加算合成・Z を書かない・ライト無し・両面)
void Begin();

//! @brief 描画の設定を元に戻す
void End();

//! @brief 光の帯(カメラの方を向く)。根元から先へ太さが変わる
void DrawBeam(const float3& root, const float3& tip, float width_root, float width_tip, const float3& color, float alpha);

//! @brief 光の剣(白い芯と、色付きの光の層を重ねる)
//! @param width 一番外側の光の太さ
void DrawBlade(const float3& root, const float3& tip, float width, const float3& color, float alpha);

//! @brief 地面に置く光の輪(水平)
//! @param inner_alpha 内側の縁の明るさの倍率(1 で一様。0 で外側だけ光る)
void DrawRing(const float3& center, float radius, float width, const float3& color, float alpha, float inner_alpha = 1.0f, int segments = 64);

//! @brief 地面に置く光の円(水平。中心が明るく縁が暗い)
void DrawDisc(const float3& center, float radius, const float3& color, float alpha, int segments = 48);

//! @brief 剣の軌跡(根元と先の点の列でできた帯)
//! @param roots  根元の点(古い順)
//! @param tips   先の点(roots と同じ数)
//! @param alphas 点ごとの明るさの倍率(古いほど小さくする)
void DrawTrail(const std::vector<float3>& roots, const std::vector<float3>& tips, const std::vector<float>& alphas, const float3& color);

//! @brief 斬撃の弧(中心の線に沿った帯。帯の真ん中が明るく、両側の縁へ向かって消える)
//! @param points 弧の中心の線の点
//! @param sides  点ごとの帯の横の向き(単位ベクトル)
//! @param widths 点ごとの帯の半分の幅(両端を 0 にすると、先のとがった三日月になる)
//! @param alphas 点ごとの明るさの倍率
void DrawSlash(const std::vector<float3>& points,
               const std::vector<float3>& sides,
               const std::vector<float>&  widths,
               const std::vector<float>&  alphas,
               const float3&              color);

}    // namespace PoittersPoint::LightFx
