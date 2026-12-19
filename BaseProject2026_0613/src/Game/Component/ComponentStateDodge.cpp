//---------------------------------------------------------------------------
//! @file   ComponentStateDodge.cpp
//! @brief  回避(飛び込み)ステート (プレイヤー/CPU共通)
//---------------------------------------------------------------------------
#include <Game/Component/ComponentStateDodge.h>
#include <Game/Component/ComponentCharacterPhysics.h>
#include <Game/System/PoittersPoint_Vfx.h>

#include <algorithm>

void ComponentStateDodge::Init()
{
    __super::Init();
    SetName<Component>("State Dodge");
}

void ComponentStateDodge::Setup(const float3& direction, float distance, float front_rot)
{
    float3 dir = {direction.x, 0.0f, direction.z};
    if((float)length(dir) > 0.0001f) {
        direction_ = normalize(dir);
    }
    distance_  = std::max(distance, 0.0f);
    front_rot_ = front_rot;
}

void ComponentStateDodge::Update()
{
    __super::Update();

    auto owner = GetOwner();
    auto mover = owner->GetComponent<ComponentCharacterPhysics>();
    auto model = owner->GetComponent<ComponentModel>();

    // AddComponent直後は Init が翌フレームになるため、初回 Update で向きを決めて小さく跳ねる
    if(!has_base_) {
        if(model) {
            // 進む方向へすぐに向ける(歩きと同じ向きの決め方)
            auto rot = quaternion::rotation_axis({0, 1, 0}, front_rot_ * DegToRad);
            model->SetRotationToVectorWithLimit(mul(direction_, rot), 360.0f);
            // 飛び込み〜伏せ〜起き上がりを1本のアニメーションで(DIVE_TIME + LIE_TIME + RECOVER_TIME に合わせてある)
            use_animation_ = model->HasAnimation("dodge");
            if(use_animation_) {
                model->PlayAnimation("dodge", false, 0.05f);
            }
            else {
                model->PlayAnimationNoSame("idle", true);
            }
            base_matrix_ = model->GetMatrix();
        }
        has_base_ = true;
        if(mover) {
            mover->Jump(hop_speed_);
        }
        // 踏み切りの土煙(エフェクトの +Z を飛び込む方向へ)
        PoittersPoint::Vfx::Play(PoittersPoint::Vfx::Id::DodgeDust, owner->GetTranslate(), PoittersPoint::Vfx::YawFromDirection(direction_));
    }

    const float dt  = GetDeltaTime();
    timer_         += dt;

    float target_tilt = 0.0f;
    if(timer_ < DIVE_TIME) {
        // 飛び込み中：決まった時間で回避の距離を進む
        // (Move は 1/60秒あたりの移動量で受け取るため、秒速を 60 で割る)
        if(mover) {
            mover->Move(direction_ * (distance_ / DIVE_TIME / 60.0f));
        }
        target_tilt = dive_tilt_;
    }
    else if(timer_ < DIVE_TIME + LIE_TIME) {
        // 伏せたまま動けない(隙)
        target_tilt = dive_tilt_;
    }
    else if(timer_ >= DIVE_TIME + LIE_TIME + RECOVER_TIME) {
        finished_ = true;
    }

    if(use_animation_) {
        return;    // 体の動きはアニメーションに任せる
    }

    // 傾きを目標へ近づける(飛び込む時は素早く、起き上がる時は起き上がり時間で戻す)
    const float speed = (target_tilt < 0.0f) ? 900.0f : (-dive_tilt_ / RECOVER_TIME);
    const float step  = speed * dt;
    if(tilt_ < target_tilt) {
        tilt_ = std::min(tilt_ + step, target_tilt);
    }
    else {
        tilt_ = std::max(tilt_ - step, target_tilt);
    }
    ApplyTilt(tilt_);
}

void ComponentStateDodge::Exit()
{
    // モデルの傾きを元に戻す(途中で被弾してダウンに切り替わった時も)
    if(!use_animation_) {
        ApplyTilt(0.0f);
    }
    __super::Exit();
}

void ComponentStateDodge::ApplyTilt(float degree)
{
    if(!has_base_) {
        return;
    }
    if(auto model = GetOwner()->GetComponent<ComponentModel>()) {
        // 足元(モデル原点)を支点にモデルのローカルX軸で回す。マイナスの角度で頭が前(進む方向)へ倒れる
        matrix tilt = cast(MGetRotX(degree * DegToRad));
        model->SetMatrix(mul(tilt, base_matrix_));
    }
}

void ComponentStateDodge::GUI()
{
    __super::GUI();

    ImGui::Begin(GetOwner()->GetName().data());
    {
        ImGui::Separator();
        if(ImGui::TreeNode("State Dodge")) {
            ImGui::Text(u8"経過時間: %.2f / 距離: %.1f", timer_, distance_);
            ImGui::DragFloat(u8"飛び込みの傾き(度)", &dive_tilt_, 1.0f, -90.0f, 0.0f);
            ImGui::DragFloat(u8"飛び込みの跳ね", &hop_speed_, 1.0f, 0.0f, 200.0f);
            ImGui::TreePop();
        }
    }
    ImGui::End();
}

CEREAL_REGISTER_TYPE(ComponentStateDodge)
CEREAL_REGISTER_POLYMORPHIC_RELATION(Component, ComponentStateDodge)
