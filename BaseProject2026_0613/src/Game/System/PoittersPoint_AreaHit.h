#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_AreaHit.h
//! @brief  範囲に入っているキャラクターを集める共通処理(必殺技で使う)
//! @details 範囲の形ごとに関数を用意する。見つけたキャラクターへのダメージは PoittersPoint::ApplyHit で当てる
//!          (パッシブ・必殺ゲージ・無敵が自動で効く)
//!          ・円形 : FindCharactersInCircle(騎士の斬撃。今後はパワーの減速・忍者の毒エリアでも使う)
//!          ・扇形 : 魔法使いの竜巻を作る時に足す
//---------------------------------------------------------------------------
#include <System/Scene.h>

#include <vector>

namespace PoittersPoint {

USING_PTR(Player);

//! @brief 円の中にいるキャラクター(脱落していない人)を集める
//! @param center  円の中心(高さは足元)
//! @param radius  半径(XZ 平面の距離)
//! @param height  中心から上に、この高さまでを範囲にする(高く跳んでいる人には当たらない)
//! @param exclude 含めない人(技を使った本人など。いなければ nullptr)
std::vector<PlayerPtr> FindCharactersInCircle(const float3& center, float radius, float height, const Object* exclude);

//! @brief 中心から相手への水平の向き(重なっている時は z+ を返す)
float3 HorizontalDirection(const float3& from, const float3& to);

}    // namespace PoittersPoint
