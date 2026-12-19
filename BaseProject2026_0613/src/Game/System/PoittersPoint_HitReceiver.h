#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_HitReceiver.h
//! @brief  攻撃を自分で処理するオブジェクトのインターフェース
//! @details キャラクター(PoittersPoint::Player)が実装する。攻撃する側は PoittersPoint_Hit.h の ApplyHit を使い、
//!          キャラクターのクラスを直接知らなくてよいようにする
//---------------------------------------------------------------------------
#include <System/Scene.h>

namespace PoittersPoint {

class IHitReceiver
{
public:
    virtual ~IHitReceiver() = default;

    //! @brief 攻撃を受ける
    //! @param damage   ダメージ(補正前)
    //! @param knock    吹き飛ばす速度(単位/秒。補正前)
    //! @param attacker 攻撃した人(いなければ nullptr)
    virtual void TakeHit(float damage, const float3& knock, Object* attacker) = 0;

    //! @brief 無敵か(無敵の間は攻撃が当たらず、掴まれもしない)
    virtual bool IsInvincible() const { return false; }
};

}    // namespace PoittersPoint
