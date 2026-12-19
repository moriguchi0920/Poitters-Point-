#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_Slime_Explosion.h
//! @brief  PoittersPoint_Slime_Explosion
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include <System/Object.h>

namespace PoittersPoint {

class SlimeExplosion;
USING_PTR(SlimeExplosion);

class SlimeExplosion : public Object
{
public:
    BP_OBJECT_DECL(SlimeExplosion, u8"スライム爆発エフェクト");

    //! @brief 初期化
    bool Init() override;

    //! @brief 更新
    void Update() override;

    //! @brief エフェクトの大きさの倍率(生成した直後、最初の Update より前に設定する)
    void SetEffectScale(float scale) { effect_scale_ = scale; }

private:
    float lifetime_     = 0.5f;     // オブジェクトを残す時間（秒）
    float effect_scale_ = 1.0f;     // エフェクトの大きさの倍率
    bool  played_       = false;    // エフェクトを再生したか
};

}    // namespace PoittersPoint

CEREAL_REGISTER_TYPE(PoittersPoint::SlimeExplosion);
CEREAL_REGISTER_POLYMORPHIC_RELATION(Object, PoittersPoint::SlimeExplosion);
