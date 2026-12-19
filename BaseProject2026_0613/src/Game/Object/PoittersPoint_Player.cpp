//---------------------------------------------------------------------------
//! @file   PoittersPoint_Player.cpp
//! @brief  キャラクター(プレイヤー/CPU共通)
//---------------------------------------------------------------------------
#include "PoittersPoint_Player.h"
#include "Game/Scene/PoittersPoint_Stage.h"
#include "Game/Component/ComponentStateMachine.h"
#include "Game/Component/ComponentGrabbable.h"
#include "Game/Component/ComponentHitPoints.h"
#include "Game/Component/ComponentMagicPoint.h"
#include "Game/Component/ComponentSpecialFactory.h"
#include "Game/Component/ComponentCharacterPhysics.h"
#include "Game/Component/ComponentStateGrab.h"
#include "Game/Component/ComponentStateThrow.h"
#include "Game/Component/ComponentStateDown.h"
#include "Game/Component/ComponentStateDead.h"
#include "Game/System/PoittersPoint_PhysicsHelper.h"
#include "Game/System/PoittersPoint_Vfx.h"

#include <System/Scene.h>
#include <System/Component/ComponentModel.h>

namespace PoittersPoint {

PlayerPtr Player::Spawn(CharacterType type, std::string_view name, const float3& position)
{
    // データ(モデル・体力など)は Init で使うため、初期化を遅らせて作成し、データを渡してから初期化する
    auto character = Scene::Object::CreateDelayInitialize<Player>();
    character->SetCharacterStatus(GetCharacterData(type));

    character->Init();
    assert("継承先のInit()にて__super::Init()を入れてください." && character->GetStatus(Object::StatusBit::Initialized));

    if(!name.empty()) {
        character->SetName(std::string(name));
    }

    // 物理ボディを持つので SetTranslate ではなく Warp で位置を変える
    PhysicsHelper::Warp(character.get(), position);
    return character;
}

void Player::SetEntry(int slot, std::string_view label, bool is_human)
{
    slot_     = slot;
    label_    = label;
    is_human_ = is_human;
}

std::string Player::GetLabel() const
{
    if(!label_.empty()) {
        return label_;
    }
    return std::string(GetName());
}

bool Player::Init()
{
    Super::Init();

    SetName("Player");

    // 物理ボディは作成時の位置に置かれるため、先に位置を決めておく
    // (生成後に位置を変える時は PhysicsHelper::Warp を使う)
    SetTranslate({0, 8, 0});

    // モデル・アニメーション・スケールはキャラクターのデータから設定する
    AddComponent<ComponentModel>(data_.model_path_)->SetAnimation(data_.anims_)->SetScaleAxisXYZ(data_.local_scale_);

    // 当たり判定・重力・移動は ComponentPhysics(カプセル)に一本化
    AddComponent<ComponentCharacterPhysics>()->Setup(3.8f, 22.0f, ComponentPhysics::CollisionType::PLAYER);

    // 他者に掴まれて投げられるようにする
    AddComponent<ComponentGrabbable>()->SetLiftTime(0.5f);

    // 体力を管理するコンポーネントを追加
    AddComponent<ComponentHitPoints>()->SetMaxAndCurrentHP(data_.max_hp_);

    // 必殺ゲージ(試合開始時は 0。溜まる速さはキャラクターごと)
    auto gauge = AddComponent<ComponentMagicPoint>();
    gauge->SetMaxAndCurrentMP(SpecialGauge::MAX, 0.0f);
    gauge->SetGainRatio(data_.gauge_gain_ratio_);

    // 必殺技(最初はキャラクターのデータの技。キャラセレクトで選んだ技に SetSpecialType で変えられる)
    // まだ作っていない技は何も付かず、ゲージが溜まっても何も起きない(ToDo B2 で1種ずつ足す)
    SetSpecialType(data_.special_);

    // ステートマシン(プレイヤー入力/CPU)は生成側のStageで付与する
    return true;
}

void Player::Update()
{
    Super::Update();

    time_since_endure_ += GetDeltaTime();

    UpdateInvincible();
    UpdateGaugeAura();

    // 脱落後は何もしない(倒れた姿勢は ComponentStateDown / ComponentStateDead が保つ)
    if(is_dead_) {
        return;
    }

    // HPが尽きていれば脱落処理
    UpdateDead();
    if(is_dead_) {
        return;
    }

    // 視線・ターゲット検出処理
    OnEyeSight();
}

void Player::UpdateDead()
{
    auto hp = GetComponent<ComponentHitPoints>();
    if(!hp || !hp->IsDead()) {
        return;
    }

    //-----------------------------------------------------------
    // 脱落を待つ条件
    // (HPが0になった時点で ComponentStateMachine が持ち物を落としてダウンさせているので、
    //  ここでは「安全に物理ボディを外せるか」だけを待つ)
    //-----------------------------------------------------------
    // 誰かに持ち上げられている/持たれている間は待つ(投げられて手から離れた後に脱落)
    if(auto grabbable = GetComponent<ComponentGrabbable>()) {
        auto state = grabbable->GetState();
        if(state == ComponentGrabbable::State::Reserved || state == ComponentGrabbable::State::Held) {
            return;
        }
    }
    // 自分が持ち上げ中/投げ中なら終わるまで待つ(途中で止めると物が手に残るため)
    if(GetComponent<ComponentStateGrab>() || GetComponent<ComponentStateThrow>()) {
        return;
    }
    // 吹き飛んでいる最中は着地まで待つ(空中で物理ボディを外すとその場で止まってしまう)
    if(auto mover = GetComponent<ComponentCharacterPhysics>()) {
        if(!mover->IsGrounded()) {
            return;
        }
    }

    StartDead();
}

void Player::StartDead()
{
    is_dead_ = true;

    // 脱落の演出(魂が抜けて上っていく)
    Vfx::Play(Vfx::Id::Eliminated, GetTranslate());

    // 持っている物はその場で手放し、操作/CPUのステートマシンを外す
    if(auto state_machine = GetComponent<ComponentStateMachine>()) {
        state_machine->DropGrabbingObject();
        RemoveComponent(state_machine);
    }

    // 歩き・ジャンプなどのステートを外す(外さないと入力やAIで動き続ける)
    // 脱落でダウンしている場合は、倒れた姿勢を保つためダウンだけ残す
    bool lying = false;
    for(auto& state : GetComponents<ComponentState>()) {
        if(std::dynamic_pointer_cast<ComponentStateDown>(state)) {
            lying = true;
            continue;
        }
        RemoveComponent(state);
    }

    // 脱落したキャラクターは掴めないようにする
    if(auto grabbable = GetComponent<ComponentGrabbable>()) {
        RemoveComponent(grabbable);
    }

    if(lying) {
        // 既に倒れているので、死体が他の物の邪魔をしないよう物理ボディだけ外す
        if(GetComponent<ComponentCharacterPhysics>())
            RemoveComponent<ComponentCharacterPhysics>();
        if(GetComponent<ComponentPhysics>())
            RemoveComponent<ComponentPhysics>();
    }
    else {
        // ダウンしていない(ステートマシンが無い等)場合は、モデルを倒して演出してから物理ボディを外す
        // (Playerには"dead"アニメーションが無いため SetUseAnimation(false))
        AddComponent<ComponentStateDead>()->SetUseAnimation(false);
    }
}

bool Player::IsInvincible() const
{
    if(is_dead_) {
        return false;
    }
    if(invincible_time_ > 0.0f) {
        return true;
    }
    // 必殺技の最中(仕様)
    if(auto special = GetComponent<ComponentSpecial>(); special && special->IsInvincible()) {
        return true;
    }
    // 倒れている間(脱落で倒れている時は除く)
    if(invincible_while_down_ && GetComponent<ComponentStateDown>()) {
        auto hp = GetComponent<ComponentHitPoints>();
        return hp && !hp->IsDead();
    }
    return false;
}

void Player::SetSpecialType(SpecialType type)
{
    special_type_ = type;
    AttachSpecial(*this, type);
}

void Player::StartInvincible(float seconds)
{
    invincible_time_ = std::max(invincible_time_, seconds);
    blink_timer_     = 0.0f;
}

void Player::EndInvincible()
{
    invincible_time_ = 0.0f;
}

void Player::UpdateInvincible()
{
    auto model = GetComponent<ComponentModel>();

    if(is_dead_ || invincible_time_ <= 0.0f) {
        invincible_time_ = 0.0f;
        if(model) {
            model->SetStatus(Component::StatusBit::NoDraw, false);
        }
        return;
    }

    invincible_time_ -= GetDeltaTime();
    blink_timer_     += GetDeltaTime();

    // 0.1秒ごとに消える/出るを繰り返す。最後の 0.4秒は速く点滅して「もうすぐ切れる」を知らせる
    const float interval = (invincible_time_ < 0.4f) ? 0.05f : 0.1f;
    const bool  hide     = invincible_time_ > 0.0f && static_cast<int>(blink_timer_ / interval) % 2 == 1;
    if(model) {
        model->SetStatus(Component::StatusBit::NoDraw, hide);
    }
}

void Player::UpdateGaugeAura()
{
    auto       gauge = GetComponent<ComponentMagicPoint>();
    const bool show  = !is_dead_ && gauge && gauge->IsFull();

    if(!show) {
        if(gauge_aura_) {
            Vfx::Stop(gauge_aura_);
            gauge_aura_.reset();
        }
        return;
    }

    if(!gauge_aura_) {
        gauge_aura_ = Vfx::PlayLoop(Vfx::Id::GaugeFull, GetTranslate(), GetAuraColor());
    }
    if(gauge_aura_) {
        gauge_aura_->SetTranslate(GetTranslate());
    }
}

int4 Player::GetAuraColor() const
{
    // キャラクターごとの色(必殺技の色に合わせる)
    switch(data_.type_) {
    case CharacterType::Wizard:
        return {190, 130, 255, 255};    // 紫(竜巻の魔法)
    case CharacterType::Power:
        return {255, 160, 60, 255};    // 橙(大地を揺らす力)
    case CharacterType::Knight:
        return {120, 190, 255, 255};    // 青(剣の光)
    case CharacterType::Ninja:
        return {150, 255, 120, 255};    // 緑(毒の霧)
    default:
        return {255, 255, 255, 255};
    }
}

bool Player::IsAlive() const
{
    return !is_dead_;
}

void Player::TakeHit(float damage, const float3& knock, Object* attacker)
{
    auto hp = GetComponent<ComponentHitPoints>();

    // 既に倒れている相手には、ダメージもゲージも入らない(吹き飛びだけ)
    const bool was_standing = hp && !hp->IsDead();

    if(was_standing && damage > 0.0f) {
        // 騎士：受けるダメージを減らす(データの入力ミスで回復しないよう 0 未満にはしない)
        float final_damage = damage * std::max(data_.damage_taken_ratio_, 0.0f);

        // 忍者(きあいのハチマキ)：倒れるダメージを、確率で体力 1 で耐える
        const float current = hp->GetHitPoints();
        if(current > 1.0f && current - final_damage <= 0.0f && data_.tenacity_chance_ > 0.0f) {
            const float roll = static_cast<float>(GetRand(9999)) / 10000.0f;    // 0.0〜0.9999
            if(roll < data_.tenacity_chance_) {
                final_damage       = current - 1.0f;
                time_since_endure_ = 0.0f;
                Vfx::Play(Vfx::Id::Endure, GetTranslate() + float3(0.0f, BODY_HEIGHT, 0.0f));
            }
        }

        hp->TakeDamage(final_damage);

        // 騎士：ダメージを減らした時は、攻撃が来た方に盾の紋章が光る
        if(data_.damage_taken_ratio_ < 1.0f) {
            Vfx::Play(Vfx::Id::Guard, GetTranslate() + float3(0.0f, BODY_HEIGHT, 0.0f), Vfx::YawFromDirection(-knock), 0.8f);
        }

        // 必殺ゲージ：当てられた人と当てた人の両方に溜まる(自分の投げた物・爆発に当たった時は溜めない)
        if(auto gauge = GetComponent<ComponentMagicPoint>()) {
            gauge->AddGauge(SpecialGauge::ON_DAMAGED);
        }
        if(attacker && attacker != this) {
            if(auto gauge = attacker->GetComponent<ComponentMagicPoint>()) {
                gauge->AddGauge(SpecialGauge::ON_HIT);
            }
        }
    }

    // パワー系：吹っ飛ぶ強さを弱める
    // (データの入力ミスで逆向きに飛ばないよう 0 未満にはしない)
    const float3 final_knock = knock * std::max(data_.knockback_ratio_, 0.0f);
    // パワー系：踏ん張った足元に土煙
    if(data_.knockback_ratio_ < 1.0f && was_standing) {
        Vfx::Play(Vfx::Id::LandDust, GetTranslate(), 0.0f, 0.7f);
    }

    if(auto state_machine = GetComponent<ComponentStateMachine>()) {
        // 持ち物を落としてダウン
        state_machine->KnockDown(final_knock);
    }
    else if(auto mover = GetComponent<ComponentCharacterPhysics>()) {
        mover->Launch(final_knock);
    }
}

void Player::OnEyeSight()
{
    auto state_machine = GetComponent<ComponentStateMachine>();
    auto mover         = GetComponent<ComponentCharacterPhysics>();

    float3 front = {0.0f, 0.0f, -1.0f};
    if(auto model = GetComponent<ComponentModel>()) {
        float3 v = -model->GetWorldVectorAxisZ();
        v.y      = 0.0f;
        if((float)length(v) > 0.0001f)
            front = normalize(v);
    }

    const float  cos_limit = cosf(grab_half_angle_ * DegToRad);
    const float3 center    = GetTranslate();

    // 掴めるのは「体が触れていて」「向いている方向にある」物だけ
    // (全オブジェクトを調べる必要がなく、触れている相手だけを見ればよい)
    // 物を優先し、物が無い時だけキャラクターを対象にする
    ObjectPtr nearest_item      = nullptr;
    ObjectPtr nearest_character = nullptr;
    float     item_distance     = FLT_MAX;
    float     character_dist    = FLT_MAX;

    if(mover) {
        for(auto& touch : mover->GetTouches()) {
            auto obj = touch.object_.lock();
            if(!obj)
                continue;

            auto grabbable = obj->GetComponent<ComponentGrabbable>();
            if(!grabbable || !grabbable->CanBeGrabbed())
                continue;

            // 接触点が正面の扇形の中にあるか(丸太の端に触れている時も、触れた場所で判定できる)
            float3 to_point = touch.point_ - center;
            to_point.y      = 0.0f;
            float distance  = (float)length(to_point);
            if(distance > 0.0001f && (float)dot(front, to_point / distance) < cos_limit)
                continue;

            if(std::dynamic_pointer_cast<Player>(obj)) {
                if(distance < character_dist) {
                    character_dist    = distance;
                    nearest_character = obj;
                }
            }
            else if(distance < item_distance) {
                item_distance = distance;
                nearest_item  = obj;
            }
        }
    }

    ObjectPtr target = nearest_item ? nearest_item : nearest_character;
    eyesight_target_ = target;

    // ステートマシンに掴み候補として登録する(触れていない・正面にない時は消す)
    // 人間はEキーでStartGrab、CPUは対象に触れた時にStartGrabする
    if(state_machine) {
        if(!target || !state_machine->GrabbableHit(target))
            state_machine->ClearGrabCandidate();
    }
}

const ObjectWeakPtr& Player::GetEyeSightTarget() const
{
    return eyesight_target_;
}

void Player::SetCharacterStatus(const CharacterData& data)
{
    // Init 後に変えても、作成済みのモデルや体力には反映されない
    assert(!GetStatus(Object::StatusBit::Initialized) && "SetCharacterStatus は Init より前に呼んでください(Player::Spawn を使ってください)");
    data_ = data;
}

}    // namespace PoittersPoint
