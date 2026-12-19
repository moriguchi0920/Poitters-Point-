//---------------------------------------------------------------------------
//! @file   PoittersPoint_Rock.cpp
//! @brief  PoittersPoint_Rock (投げ物：岩)
//---------------------------------------------------------------------------
#include "PoittersPoint_Rock.h"
#include "Game/Component/ComponentGrabbable.h"
#include "Game/System/PoittersPoint_PhysicsHelper.h"

#include <System/Scene.h>
#include <System/Component/ComponentModel.h>
#include <System/Component/ComponentPhysics.h>

namespace PoittersPoint {

namespace {

//! 大きさごとの性能
struct RockParam
{
    const char* name;           //!< オブジェクト名
    float       model_scale;    //!< モデルの大きさの倍率(当たり判定も合わせて変わる)
    float       lift_time;      //!< 持ち上げ時間(秒)
    float       damage;         //!< ダメージ
    float       knockback;      //!< 吹き飛ばす強さ
    float       throw_speed;    //!< 投げる速さの倍率
    float       hold_lift;      //!< 持つ時に手の位置から上へずらす量(頭がめり込まないように)
};

constexpr RockParam ROCK_SMALL = {"Rock", 1.0f, 1.0f, 20.0f, 120.0f, 1.0f, 0.0f};
constexpr RockParam ROCK_LARGE = {"RockLarge", 1.6f, 1.6f, 35.0f, 170.0f, 0.75f, 6.0f};

const RockParam& GetRockParam(ItemSize size)
{
    return size == ItemSize::Large ? ROCK_LARGE : ROCK_SMALL;
}

}    // namespace

RockPtr Rock::Spawn(ItemSize size)
{
    auto rock   = Scene::Object::CreateDelayInitialize<Rock>();
    rock->size_ = size;
    rock->Init();
    return rock;
}

bool Rock::Init()
{
    // 親(継承元の基底クラス)のInit関数を呼ぶ
    // これがなければabort()が呼ばれる
    Super::Init();

    const RockParam& param = GetRockParam(size_);
    SetName(param.name);

    // 物理ボディは作成時の位置に置かれるため、先に位置を決めておく
    SetTranslate({10, 10, 10});
    SetScaleAxisXYZ({1.0f});

    // 物理ボディはスケールを持てないため、大きさはモデル側に掛ける(当たり判定はモデルの大きさから作られる)
    auto model = AddComponent<ComponentModel>("data/Game/Models/Rock/rock.mv1");
    model->SetScaleAxisXYZ(model->GetScaleAxisXYZ() * param.model_scale);

    // 重力・慣性・摩擦・跳ね・転がり・当たり判定は全て ComponentPhysics(Jolt) が解く
    auto physics = AddComponent<ComponentPhysics>();
    radius_      = PhysicsHelper::CreateSphereFitModel(physics, model, 5.0f, density_);
    physics->SetPhysicsStatus(ComponentPhysics::PhysicsBit::Actived, true);    // 重力有効
    physics->SetPhysicsReal(1.0f);                                             // 物理 100%
    physics->SetCollisionType(ComponentPhysics::CollisionType::ITEM);
    physics->SetFriction(0.5f);        //!< 摩擦（滑りの調整は GUI の「摩擦力」でも可）
    physics->SetRestitution(0.05f);    //!< 跳ね返り係数（石なのでほぼ跳ねない。大きすぎると静止接触でもマイクロ跳ね→上下カクツキの原因）

    // 速度減衰（指数的減衰。0で無効）。Jolt の転がり摩擦は弱く放置だとほぼ永久に転がるため掛ける。
    // 直線減衰は GROUND 接地中のみ適用＝空中の飛距離は殺さず、着地後は素早く止まる。
    physics->SetLinearDamping(2.0f);     //!< 着地後の並進減衰（接地時のみ）
    physics->SetAngularDamping(1.5f);    //!< 転がりそのものへの抵抗（転がりすぎはここを上げる）

    auto grabbable = AddComponent<ComponentGrabbable>();
    grabbable->SetLiftTime(param.lift_time);
    grabbable->SetDamage(param.damage);
    grabbable->SetKnockbackPower(param.knockback);
    grabbable->SetThrowSpeedScale(param.throw_speed);
    grabbable->SetHoldLift(param.hold_lift);
    grabbable->SetRollSpin(0.5f, radius_);    // 少しだけ前転させて投げる

    return true;
}

void Rock::Update()
{
    __super::Update();
}

void Rock::GUI()
{
    __super::GUI();
}

}    // namespace PoittersPoint
