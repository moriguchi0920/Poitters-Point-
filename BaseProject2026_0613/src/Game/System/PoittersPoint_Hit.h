#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_Hit.h
//! @brief  攻撃(投げ物・爆発・今後の必殺技)を相手に当てる共通処理
//! @details 攻撃する側は ApplyHit を呼ぶだけでよく、相手が誰か(キャラクターか物か)を知らなくてよい
//!          ・相手が IHitReceiver を持っている(キャラクター) → 相手の TakeHit に任せる(パッシブ・必殺ゲージ)
//!          ・それ以外 → 体力を減らして吹き飛ばす(今までと同じ処理)
//!          新しい攻撃を作る時もここを通すと、パッシブや必殺ゲージが自動で効く
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include <Game/Component/ComponentHitPoints.h>
#include <Game/Component/ComponentStateMachine.h>
#include <Game/Component/ComponentCharacterPhysics.h>
#include <Game/System/PoittersPoint_HitReceiver.h>

namespace PoittersPoint {

//! @brief 相手に攻撃を当てる
//! @param target   当てる相手
//! @param damage   ダメージ
//! @param knock    吹き飛ばす速度(単位/秒)
//! @param attacker 攻撃した人(投げた人など。いなければ nullptr)
//! @return 攻撃が当たったか(当たった時だけエフェクトを出すために使う)
inline bool ApplyHit(Object& target, float damage, const float3& knock, Object* attacker)
{
    if(auto receiver = dynamic_cast<IHitReceiver*>(&target)) {
        // 無敵の相手には何も起きない(ダメージ・吹き飛び・必殺ゲージのすべて)
        if(receiver->IsInvincible()) {
            return false;
        }
        receiver->TakeHit(damage, knock, attacker);
        return true;
    }

    if(auto hp = target.GetComponent<ComponentHitPoints>()) {
        hp->TakeDamage(damage);
    }
    if(auto state_machine = target.GetComponent<ComponentStateMachine>()) {
        // 持ち物を落としてダウン
        state_machine->KnockDown(knock);
    }
    else if(auto mover = target.GetComponent<ComponentCharacterPhysics>()) {
        mover->Launch(knock);
    }
    return true;
}

}    // namespace PoittersPoint
