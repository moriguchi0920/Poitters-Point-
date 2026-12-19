//---------------------------------------------------------------------------
//! @file   PoittersPoint_Slime.cpp
//! @brief  PoittersPoint_Slime (投げ物：スライム。投げて何かに当たると爆発する)
//---------------------------------------------------------------------------
#include "PoittersPoint_Slime.h"
#include "PoittersPoint_Slime_Explosion.h"    // SlimeExplosionの型定義を読み込む
#include "Game/Component/ComponentGrabbable.h"
#include "Game/Component/ComponentHitPoints.h"
#include "Game/Component/ComponentStateMachine.h"
#include "Game/Component/ComponentCharacterPhysics.h"
#include "Game/System/PoittersPoint_Hit.h"
#include "Game/System/PoittersPoint_PhysicsHelper.h"

#include <System/Scene.h>
#include <System/Component/ComponentModel.h>
#include <System/Component/ComponentPhysics.h>

namespace PoittersPoint {

namespace {

//! 大きさごとの性能
struct SlimeParam
{
    const char* name;                //!< オブジェクト名
    float       model_scale;         //!< モデルの大きさの倍率(当たり判定も合わせて変わる)
    float       lift_time;           //!< 持ち上げ時間(秒)
    float       damage;              //!< ダメージ(直撃と爆発で共通。直撃で倒れた相手は無敵になり、爆発は重ねて当たらないため)
    float       throw_speed;         //!< 投げる速さの倍率
    float       hold_lift;           //!< 持つ時に手の位置から上へずらす量(頭がめり込まないように)
    float       explosion_radius;    //!< 爆発範囲
    float       explosion_power;     //!< 爆風で吹き飛ばす強さ
    float       effect_scale;        //!< 爆発エフェクトの大きさの倍率
};

constexpr SlimeParam SLIME_SMALL = {"Slime", 1.0f, 1.0f, 40.0f, 1.0f, 0.0f, 30.0f, 180.0f, 1.0f};
constexpr SlimeParam SLIME_LARGE = {"SlimeLarge", 1.5f, 1.4f, 50.0f, 0.85f, 5.0f, 45.0f, 220.0f, 1.5f};

const SlimeParam& GetSlimeParam(ItemSize size)
{
    return size == ItemSize::Large ? SLIME_LARGE : SLIME_SMALL;
}

}    // namespace

SlimePtr Slime::Spawn(ItemSize size)
{
    auto slime   = Scene::Object::CreateDelayInitialize<Slime>();
    slime->size_ = size;
    slime->Init();
    return slime;
}

bool Slime::Init()
{
    if(!Super::Init())
        return false;

    const SlimeParam& param = GetSlimeParam(size_);
    SetName(param.name);
    explosion_radius_ = param.explosion_radius;
    explosion_damage_ = param.damage;
    explosion_power_  = param.explosion_power;
    effect_scale_     = param.effect_scale;

    // 物理ボディは作成時の位置に置かれるため、先に位置を決めておく
    SetTranslate({0.0f, 6.0f, 12.0f});

    // 3Dモデルの設定
    // 物理ボディの行列にはスケールが無く、PostPhysics でオブジェクトの行列が上書きされるため
    // 大きさはオブジェクトではなくモデル側に持たせる
    // (ComponentModel の既定スケールは 0.1。以前はオブジェクトに 0.2 を掛けていたので合計 0.02 倍)
    auto model = AddComponent<ComponentModel>("data/Game/Models/Slime/Slime.mv1");
    model->SetScaleAxisXYZ(model->GetScaleAxisXYZ() * 0.2f * param.model_scale);

    // 柔らかく弾む球(モデルの大きさに合わせる)
    auto physics = AddComponent<ComponentPhysics>();
    radius_      = PhysicsHelper::CreateSphereFitModel(physics, model, radius_, density_);
    physics->SetPhysicsStatus(ComponentPhysics::PhysicsBit::Actived, true);
    physics->SetPhysicsReal(1.0f);
    physics->SetCollisionType(ComponentPhysics::CollisionType::ITEM);
    physics->SetFriction(0.6f);
    physics->SetRestitution(0.25f);    //!< 少し弾む(大きすぎると静止中も細かく跳ね続ける)
    physics->SetLinearDamping(2.0f);
    physics->SetAngularDamping(2.0f);

    // 持ち上げ機能（Grabbable）
    auto grabbable = AddComponent<ComponentGrabbable>();
    grabbable->SetLiftTime(param.lift_time);
    grabbable->SetDamage(param.damage);
    grabbable->SetThrowSpeedScale(param.throw_speed);
    grabbable->SetHoldLift(param.hold_lift);

    // 投げられて何かに当たったら爆発する(物理コールバック中にオブジェクトを消さないよう、次の Update で爆発させる)
    grabbable->OnImpactFunc = [this](Object*) { explode_requested_ = true; };

    return true;
}

void Slime::Update()
{
    Super::Update();

    if(explode_requested_) {
        explode_requested_ = false;
        Explode();
    }
}

void Slime::GUI()
{
    Super::GUI();

    ImGui::Begin(GetName().data());
    {
        ImGui::Separator();
        if(ImGui::TreeNode("Slime")) {
            ImGui::DragFloat(u8"爆発範囲", &explosion_radius_, 1.0f, 0.0f, 500.0f);
            ImGui::DragFloat(u8"爆発ダメージ", &explosion_damage_, 1.0f, 0.0f, 999.0f);
            ImGui::DragFloat(u8"爆風の強さ", &explosion_power_, 1.0f, 0.0f, 1000.0f);
            ImGui::TreePop();
        }
    }
    ImGui::End();
}

//===========================================================================
//! @brief 爆発処理：範囲内のHPを持つ相手にダメージ + 外向きに吹き飛ばす
//===========================================================================
void Slime::Explode()
{
    const float3 my_pos = GetTranslate();

    // 投げた人(当てた人の必殺ゲージを溜める)
    ObjectPtr thrower;
    if(auto grabbable = GetComponent<ComponentGrabbable>())
        thrower = grabbable->GetThrower();

    for(auto& obj : Scene::Object::GetArray<Object>()) {
        if(!obj || obj.get() == this)
            continue;

        auto hp = obj->GetComponent<ComponentHitPoints>();
        if(!hp)
            continue;

        float3 vec      = obj->GetTranslate() - my_pos;
        float  distance = (float)length(vec);
        if(distance > explosion_radius_)
            continue;

        // 爆心から外向き + 上向きに吹き飛ばす(近いほど強い)
        float3 dir      = {vec.x, 0.0f, vec.z};
        dir             = (float)length(dir) > 0.0001f ? normalize(dir) : float3(0.0f, 0.0f, 1.0f);
        float  strength = explosion_power_ * (1.0f - 0.5f * distance / std::max(explosion_radius_, 0.001f));
        float3 knock    = dir * strength + float3(0.0f, strength * 0.6f, 0.0f);

        // ダメージと吹き飛び(キャラクターならパッシブ・必殺ゲージも)は共通の処理に任せる
        ApplyHit(*obj, explosion_damage_, knock, thrower.get());
    }

    // 爆発エフェクトの生成
    if(auto explosion = Scene::Object::Create<SlimeExplosion>()) {
        explosion->SetTranslate(my_pos);
        explosion->SetEffectScale(effect_scale_);
    }

    // スライム自身の削除
    Scene::Object::Release(SharedThis());
}

}    // namespace PoittersPoint
