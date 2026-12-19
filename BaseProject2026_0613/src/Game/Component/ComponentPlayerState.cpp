//---------------------------------------------------------------------------
//! @file   ComponentPlayerState.cpp
//! @brief  プレイヤー状態制御コンポーネント
//---------------------------------------------------------------------------
#include <Game/Component/ComponentPlayerState.h>
#include <Game/Component/ComponentStateControllerWalk.h>
#include <Game/Component/ComponentStateGrab.h>
#include <Game/Component/ComponentStateThrow.h>
#include <Game/Component/ComponentStatePlayerJump.h>
#include <Game/Component/ComponentStateDodge.h>
#include <Game/Component/ComponentGrabbable.h>
#include <Game/Object/PoittersPoint_Player.h>

//===========================================================================
// 初期化処理
//===========================================================================
void ComponentPlayerState::Init()
{
    __super::Init();
    auto owner                  = GetOwner();
    auto character_casted_owner = dynamic_cast<PoittersPoint::Player*>(owner);

    // オブジェクトの制御を行うコンポーネントを追加
    if(character_casted_owner) {
        owner->AddComponent<ComponentStateControllerWalk>()->SetMoveSpeed(character_casted_owner->GetMoveSpeed());
    }
}

//===========================================================================
// 更新処理
//===========================================================================
void ComponentPlayerState::Update()
{
    __super::Update();

    // ダウン中(掴まれている間も含む)は操作できない
    if(IsDown())
        return;

    auto owner = GetOwner();
    auto walk  = owner->GetComponent<ComponentStateControllerWalk>();
    auto jump  = owner->GetComponent<ComponentStatePlayerJump>();

    // Eキー：持っていれば投げる / 持っていなければ視線内の物を持ち上げる
    if(Input::IsKeyDown(KEY_INPUT_E)) {
        if(CanThrow()) {
            // 地上(ControllerWalk) または 空中(PlayerJump) のどちらでも投げを許可
            if(walk || jump)
                StartThrow(jump != nullptr);
        }
        else if(walk) {
            // 持ち上げは地上の歩き/待機中のみ
            StartGrab();
        }
    }

    // Shiftキー：回避(飛び込み)。押している移動キーの方向へ(押していなければ向いている方向へ)
    // 物を持っている時・ジャンプ中などは回避できない(CanStartDodge で判定)
    if(walk && (Input::IsKeyDown(KEY_INPUT_LSHIFT) || Input::IsKeyDown(KEY_INPUT_RSHIFT))) {
        // 移動キーの向きは歩き(ComponentStateControllerWalk)と同じ
        float3 dir{0, 0, 0};
        if(Input::IsKey(KEY_INPUT_W))
            dir += {0, 0, -1};
        if(Input::IsKey(KEY_INPUT_S))
            dir += {0, 0, 1};
        if(Input::IsKey(KEY_INPUT_D))
            dir += {-1, 0, 0};
        if(Input::IsKey(KEY_INPUT_A))
            dir += {1, 0, 0};
        if(StartDodge(dir))
            return;
    }

    // Qキー：必殺技(ゲージが満タンの時)。発動できるかは CanStartSpecial で判定する
    // (技をまだ作っていないキャラクターは ComponentSpecial が付いていないので、何も起きない。ToDo B2)
    if(Input::IsKeyDown(KEY_INPUT_Q)) {
        if(StartSpecial())
            return;
    }

    // 必殺技のモーションが終わったら歩きステートに戻る
    if(FinishSpecial()) {
        ReturnToWalk();
        return;
    }

    // 持ち上げモーションが終了したら歩きステートに戻る
    if(FinishGrab()) {
        ReturnToWalk();
        return;
    }

    // 投げモーションが終了したら歩きステートに戻る
    if(auto component_throw = owner->GetComponent<ComponentStateThrow>()) {
        if(component_throw->GetIsFinished())
            ReturnToWalk();
    }

    // 回避が終わったら歩きステートに戻る
    if(auto dodge = owner->GetComponent<ComponentStateDodge>()) {
        if(dodge->GetIsFinished())
            ReturnToWalk();
    }
}

//===========================================================================
// ダウンからの復帰
//===========================================================================
void ComponentPlayerState::OnRecover()
{
    ReturnToWalk();
}

//===========================================================================
// 歩きステートへ戻す
//===========================================================================
void ComponentPlayerState::ReturnToWalk()
{
    float speed = 0.3f;
    if(auto character = dynamic_cast<PoittersPoint::Player*>(GetOwner()))
        speed = character->GetMoveSpeed();

    ChangeState<ComponentStateControllerWalk>()->SetMoveSpeed(speed)->SetIsHolding(IsHolding());
}

//===========================================================================
// 更新後処理
//===========================================================================
void ComponentPlayerState::LateUpdate()
{
}

//===========================================================================
// GUI処理
//===========================================================================
void ComponentPlayerState::GUI()
{
    __super::GUI();

    // GUI内に出現させる
    ImGui::Begin(GetOwner()->GetName().data());
    {
        ImGui::Separator();    // 線が出てくる
        if(ImGui::TreeNode("Player State")) {
            //-------------------------------------------------------
            // 共通部分

            // 有効/無効
            bool enable = GetStatus(StatusBit::Enable);
            if(ImGui::Checkbox(u8"有効", &enable))
                SetStatus(StatusBit::Enable, enable);

            // GUI上でオーナーから自分を削除します
            if(ImGui::Button(u8"削除"))
                GetOwner()->RemoveComponent(shared_from_this());
            //-------------------------------------------------------

            ImGui::TreePop();
        }
    }
    ImGui::End();
}

CEREAL_REGISTER_TYPE(ComponentPlayerState)
CEREAL_REGISTER_POLYMORPHIC_RELATION(Component, ComponentPlayerState)
