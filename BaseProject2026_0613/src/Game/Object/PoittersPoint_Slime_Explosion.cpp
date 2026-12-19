//---------------------------------------------------------------------------
//! @file   PoittersPoint_Slime_Explosion.cpp
//! @brief  PoittersPoint_Slime_Explosion
//---------------------------------------------------------------------------
#include "PoittersPoint_Slime_Explosion.h"
#include "Game/Object/PoittersPoint_Camera.h"
#include "Game/System/PoittersPoint_Vfx.h"

#include <System/Scene.h>
#include <System/Component/ComponentModel.h>

namespace PoittersPoint {

bool SlimeExplosion::Init()
{
    if(!Super::Init())
        return false;

    SetName("SlimeExplosion");

    // 見た目は Effekseer のエフェクト(VFX_PP_SlimeBurst)。位置は生成後に SetTranslate で決まるので、最初の Update で再生する
    // (以前の爆発モデル data/Game/Models/Explosion/Explosion.mv1 は使わなくなった)

    // ★ 爆発SEの再生処理
    // DxLib標準関数の場合:
    PlaySoundFile("data/Game/Models/Explosion/SE/Explosion08-2(Short).mp3", DX_PLAYTYPE_BACK);

    // 爆発時にカメラシェイクを開始
    Camera::Shake(1.28f, 4.0f);

    return true;
}

void SlimeExplosion::Update()
{
    Super::Update();

    if(!played_) {
        played_ = true;
        Vfx::Play(Vfx::Id::SlimeBurst, GetTranslate(), 0.0f, effect_scale_);
    }

    // 一定時間経過したらオブジェクトを削除(エフェクトは別のオブジェクトなので最後まで再生される)
    lifetime_ -= GetDeltaTime();
    if(lifetime_ <= 0.0f) {
        Scene::Object::Release(SharedThis());
    }
}

}    // namespace PoittersPoint
