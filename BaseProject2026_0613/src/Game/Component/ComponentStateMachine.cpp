//---------------------------------------------------------------------------
//! @file   ComponentStateMachine.cpp
//! @brief  キャラクターのステートマシン基底 (プレイヤー入力/CPU 共通)
//---------------------------------------------------------------------------
#include <Game/Component/ComponentStateMachine.h>
#include <Game/Component/ComponentGrabbable.h>
#include <Game/Component/ComponentStateGrab.h>
#include <Game/Component/ComponentStateThrow.h>
#include <Game/Component/ComponentStatePlayerJump.h>
#include <Game/Component/ComponentStateDown.h>
#include <Game/Component/ComponentStateDodge.h>
#include <Game/Component/ComponentStateWalkBase.h>
#include <Game/Component/ComponentCharacterPhysics.h>
#include <Game/Component/ComponentHitPoints.h>
#include <Game/Component/ComponentMagicPoint.h>
#include <Game/Component/ComponentSpecial.h>
#include <Game/Object/PoittersPoint_Player.h>

void ComponentStateMachine::Init()
{
    __super::Init();
}

void ComponentStateMachine::Update()
{
    __super::Update();

    // HPが0になったら脱落：持ち物を落として倒れ、起き上がらない
    // (掴まれている最中は、離されてから倒れる)
    if(IsEliminated()) {
        auto down = GetOwner()->GetComponent<ComponentStateDown>();
        if(!down) {
            DropHolding();
            grab_candidate_.reset();
            down = std::dynamic_pointer_cast<ComponentStateDown>(ChangeState<ComponentStateDown>()->shared_from_this());
        }
        down->SetEliminated();
        return;
    }

    // ダウンが終わったら派生クラスに通常ステートへ戻してもらう
    if(auto down = GetOwner()->GetComponent<ComponentStateDown>()) {
        if(down->GetIsFinished()) {
            // 起き上がった直後は少しの間だけ無敵(連続で当てられて起き上がれないのを防ぐ)
            if(auto character = dynamic_cast<PoittersPoint::Player*>(GetOwner()))
                character->StartInvincible(PoittersPoint::Player::INVINCIBLE_AFTER_RECOVER);
            OnRecover();
        }
    }

    // 回避のクールダウン(回避している間は減らさない = 回避が終わってから数える)
    if(dodge_cooldown_ > 0.0f && !GetOwner()->GetComponent<ComponentStateDodge>())
        dodge_cooldown_ = std::max(dodge_cooldown_ - GetDeltaTime(), 0.0f);
}

void ComponentStateMachine::GUI()
{
    __super::GUI();

    ImGui::Begin(GetOwner()->GetName().data());
    {
        ImGui::Separator();
        if(ImGui::TreeNode("State Machine")) {
            bool enable = GetStatus(StatusBit::Enable);
            if(ImGui::Checkbox(u8"有効", &enable))
                SetStatus(StatusBit::Enable, enable);

            if(ImGui::Button(u8"削除"))
                GetOwner()->RemoveComponent(shared_from_this());

            ImGui::Text(u8"ステート: %s", GetStateName().c_str());
            auto candidate = grab_candidate_.lock();
            auto holding   = grabbing_object_ptr_.lock();
            ImGui::Text(u8"掴み候補: %s", candidate ? candidate->GetName().data() : "-");
            ImGui::Text(u8"持っている物: %s (投げられる: %s)", holding ? holding->GetName().data() : "-", CanThrow() ? u8"〇" : u8"×");

            ImGui::TreePop();
        }
    }
    ImGui::End();
}

const std::string ComponentStateMachine::GetStateName() const
{
    if(auto state = GetOwner()->GetComponent<ComponentState>()) {
        return state->GetName().data();
    }
    return "";
}

//============================================================================
// 掴む・投げる
//============================================================================
bool ComponentStateMachine::GrabbableHit(ObjectPtr target)
{
    if(!target || IsBusy())
        return false;

    auto grabbable = target->GetComponent<ComponentGrabbable>();
    if(!grabbable || !grabbable->CanBeGrabbed())
        return false;

    grab_candidate_ = target;
    return true;
}

bool ComponentStateMachine::StartGrab()
{
    // モーション中・物を持っている時は持てない
    if(IsBusy())
        return false;

    auto target = grab_candidate_.lock();
    if(!target)
        return false;

    auto grabbable = target->GetComponent<ComponentGrabbable>();
    // 誰かが持ち上げ始めていたら Reserve が失敗する
    if(!grabbable || !grabbable->Reserve(GetOwner()->SharedThis()))
        return false;

    grabbing_object_ptr_ = target;
    grab_candidate_.reset();
    can_throw_ = false;

    ChangeState<ComponentStateGrab>()->SetLiftTime(grabbable->GetLiftTime() * GetLiftTimeRatio());
    return true;
}

bool ComponentStateMachine::CanStartGrab() const
{
    if(IsBusy())
        return false;

    auto target = grab_candidate_.lock();
    if(!target)
        return false;

    auto grabbable = target->GetComponent<ComponentGrabbable>();
    return grabbable && grabbable->CanBeGrabbed();
}

bool ComponentStateMachine::FinishGrab()
{
    auto component_grab = GetOwner()->GetComponent<ComponentStateGrab>();
    if(!component_grab || !component_grab->GetIsFinished())
        return false;

    can_throw_ = false;
    if(auto object = grabbing_object_ptr_.lock()) {
        if(auto grabbable = object->GetComponent<ComponentGrabbable>()) {
            grabbable->Hold(GetOwner()->SharedThis(), GetHandBoneName());
            can_throw_ = grabbable->IsHeld();
        }
    }
    if(!can_throw_)
        grabbing_object_ptr_.reset();

    return true;
}

ComponentStateThrow* ComponentStateMachine::StartThrow(bool in_air)
{
    if(!CanThrow())
        return nullptr;

    can_throw_ = false;
    // 無敵のまま攻撃できないよう、投げたら無敵は終わり
    if(auto character = dynamic_cast<PoittersPoint::Player*>(GetOwner()))
        character->EndInvincible();
    auto state = ChangeState<ComponentStateThrow>();
    state->SetInAir(in_air);
    return state;
}

void ComponentStateMachine::ReleaseThrow(const float3& velocity)
{
    if(auto object = grabbing_object_ptr_.lock()) {
        if(auto grabbable = object->GetComponent<ComponentGrabbable>())
            grabbable->Throw(GetOwner()->SharedThis(), velocity);
    }
    grabbing_object_ptr_.reset();
    can_throw_ = false;
}

bool ComponentStateMachine::IsBusy() const
{
    if(IsHolding())
        return true;

    auto owner = GetOwner();
    return owner->GetComponent<ComponentStateGrab>() || owner->GetComponent<ComponentStateThrow>() || owner->GetComponent<ComponentStatePlayerJump>() ||
           owner->GetComponent<ComponentStateDodge>() || owner->GetComponent<ComponentStateDown>() || IsSpecialPerforming();
}

//============================================================================
// 回避(飛び込み)
//============================================================================
bool ComponentStateMachine::CanStartDodge() const
{
    // 物を持っている時(持ち上げ中を含む)・モーション中は回避できない(仕様 Q2)
    if(IsBusy() || IsEliminated())
        return false;
    if(dodge_cooldown_ > 0.0f)
        return false;

    // 地上にいる時だけ
    if(auto mover = GetOwner()->GetComponent<ComponentCharacterPhysics>()) {
        if(!mover->IsGrounded())
            return false;
    }
    return true;
}

ComponentStateDodge* ComponentStateMachine::StartDodge(const float3& direction)
{
    if(!CanStartDodge())
        return nullptr;

    auto owner = GetOwner();

    // 歩きステートの「モデルの前方の回転」を引き継ぐ(向きの計算を歩きと合わせる)
    float front_rot = 0.0f;
    if(auto walk = owner->GetComponent<ComponentStateWalkBase>())
        front_rot = walk->GetFrontRotate();

    // 方向の指定が無ければ、今向いている方向へ飛び込む
    float3 dir = {direction.x, 0.0f, direction.z};
    if((float)length(dir) < 0.0001f) {
        dir = {0.0f, 0.0f, -1.0f};
        if(auto model = owner->GetComponent<ComponentModel>()) {
            float3 front = -model->GetWorldVectorAxisZ();
            front.y      = 0.0f;
            if((float)length(front) > 0.0001f)
                dir = normalize(front);
        }
    }

    float distance = 30.0f;
    if(auto character = dynamic_cast<const PoittersPoint::Player*>(owner))
        distance = character->GetDodgeDistance();

    grab_candidate_.reset();
    dodge_cooldown_ = DODGE_COOLDOWN;

    auto dodge = ChangeState<ComponentStateDodge>();
    dodge->Setup(dir, distance, front_rot);
    return dodge;
}

//============================================================================
// 必殺技
//============================================================================
bool ComponentStateMachine::IsSpecialReady() const
{
    auto gauge = GetOwner()->GetComponent<ComponentMagicPoint>();
    return gauge && gauge->IsFull() && !IsEliminated();
}

ComponentSpecial* ComponentStateMachine::GetSpecial() const
{
    return GetOwner()->GetComponent<ComponentSpecial>().get();
}

bool ComponentStateMachine::CanStartSpecial() const
{
    if(!IsSpecialReady() || IsDown() || IsSpecialPerforming())
        return false;

    // 技のコンポーネントが付いていなければ使えない(技の中身は ToDo B2)
    auto special = GetSpecial();
    if(!special || !special->GetStatus(StatusBit::Enable))
        return false;

    // 持ち上げ・投げ・ジャンプ・回避のモーション中は使えない
    auto owner = GetOwner();
    if(owner->GetComponent<ComponentStateGrab>() || owner->GetComponent<ComponentStateThrow>() || owner->GetComponent<ComponentStatePlayerJump>() ||
       owner->GetComponent<ComponentStateDodge>())
        return false;

    // 物を持っている時は、持ったまま使える技だけ
    if(IsHolding() && !special->CanUseWhileHolding())
        return false;

    return special->CanActivate();
}

bool ComponentStateMachine::StartSpecial()
{
    if(!CanStartSpecial())
        return false;

    if(!GetSpecial()->Activate())
        return false;

    // 発動したらゲージを 0 に戻す
    if(auto gauge = GetOwner()->GetComponent<ComponentMagicPoint>())
        gauge->UseMP(gauge->GetMaxMagicPoints());

    grab_candidate_.reset();
    special_started_ = true;
    return true;
}

bool ComponentStateMachine::IsSpecialPerforming() const
{
    auto special = GetSpecial();
    return special && special->IsPerforming();
}

bool ComponentStateMachine::FinishSpecial()
{
    if(!special_started_ || IsSpecialPerforming())
        return false;

    special_started_ = false;
    return true;
}

bool ComponentStateMachine::IsTargetInSpecialRange(const ObjectPtr& target) const
{
    auto special = GetSpecial();
    return special && special->IsTargetInRange(target);
}

void ComponentStateMachine::CancelSpecial()
{
    if(auto special = GetSpecial()) {
        if(special->IsPerforming())
            special->Cancel();
    }
    special_started_ = false;
}

void ComponentStateMachine::DropHolding()
{
    if(auto object = grabbing_object_ptr_.lock()) {
        if(auto grabbable = object->GetComponent<ComponentGrabbable>()) {
            // 持ち上げ中なら取り消し、持っていたら落とす
            grabbable->Drop();
        }
    }
    grabbing_object_ptr_.reset();
    can_throw_ = false;
}

float ComponentStateMachine::GetLiftTimeRatio() const
{
    if(auto character = dynamic_cast<const PoittersPoint::Player*>(GetOwner()))
        return character->GetLiftTimeRatio();
    return 1.0f;
}

std::string_view ComponentStateMachine::GetHandBoneName() const
{
    if(auto character = dynamic_cast<const PoittersPoint::Player*>(GetOwner()))
        return character->GetCharacterStatus().hand_bone_;
    return "mixamorig:RightHand";
}

//============================================================================
// 被弾・被掴み
//============================================================================
void ComponentStateMachine::KnockDown(const float3& velocity)
{
    CancelSpecial();
    DropHolding();
    grab_candidate_.reset();

    if(auto down = GetOwner()->GetComponent<ComponentStateDown>())
        down->Restart();
    else
        ChangeState<ComponentStateDown>();

    if(auto mover = GetOwner()->GetComponent<ComponentCharacterPhysics>())
        mover->Launch(velocity);
}

void ComponentStateMachine::OnGrabbed()
{
    CancelSpecial();
    DropHolding();
    grab_candidate_.reset();

    ComponentStateDown* down = GetOwner()->GetComponent<ComponentStateDown>().get();
    if(!down)
        down = ChangeState<ComponentStateDown>();
    down->Restart();
    down->SetHeld(true);

    if(auto mover = GetOwner()->GetComponent<ComponentCharacterPhysics>())
        mover->SetControlEnabled(false);
}

void ComponentStateMachine::OnReleased(bool thrown)
{
    if(auto down = GetOwner()->GetComponent<ComponentStateDown>()) {
        down->SetHeld(false);
        down->Restart();
        if(!thrown)
            down->RecoverSoon();
    }
}

bool ComponentStateMachine::IsEliminated() const
{
    auto hp = GetOwner()->GetComponent<ComponentHitPoints>();
    return hp && hp->IsDead();
}

bool ComponentStateMachine::IsDown() const
{
    return GetOwner()->GetComponent<ComponentStateDown>() != nullptr;
}

CEREAL_REGISTER_TYPE(ComponentStateMachine)
CEREAL_REGISTER_POLYMORPHIC_RELATION(Component, ComponentStateMachine)
