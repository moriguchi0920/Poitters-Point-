//---------------------------------------------------------------------------
//! @file   ComponentStateSpecial.cpp
//! @brief  必殺技のモーション中のステート
//---------------------------------------------------------------------------
#include <Game/Component/ComponentStateSpecial.h>
#include <Game/Component/ComponentSpecial.h>

void ComponentStateSpecial::Init()
{
    __super::Init();
    SetName<Component>("State Special");
}

void ComponentStateSpecial::Update()
{
    __super::Update();

    auto owner = GetOwner();
    auto model = owner->GetComponent<ComponentModel>();
    if(!model) {
        return;
    }

    // AddComponent直後は Init が翌フレームになるため、初回 Update で技を始めた時の姿勢を覚える
    if(!has_base_) {
        // 技のアニメーションを始めから流す(そのキャラクターに無ければ待機)
        auto special = owner->GetComponent<ComponentSpecial>();
        if(special && model->HasAnimation(special->GetAnimationName())) {
            model->PlayAnimation(special->GetAnimationName(), false, 0.1f);
        }
        else {
            model->PlayAnimationNoSame("idle", true);
        }
        base_matrix_ = model->GetMatrix();
        has_base_    = true;
    }

    // 移動はしない(ComponentCharacterPhysics::Move を呼ばないので、その場に止まる)
    if(auto special = owner->GetComponent<ComponentSpecial>()) {
        special->UpdateModel(*model, base_matrix_);
    }
}

void ComponentStateSpecial::Exit()
{
    // モデルの向きを技を始めた時に戻す(途中で止まった時も)
    if(has_base_) {
        if(auto model = GetOwner()->GetComponent<ComponentModel>()) {
            model->SetMatrix(base_matrix_);
        }
    }
    __super::Exit();
}

CEREAL_REGISTER_TYPE(ComponentStateSpecial)
CEREAL_REGISTER_POLYMORPHIC_RELATION(Component, ComponentStateSpecial)
