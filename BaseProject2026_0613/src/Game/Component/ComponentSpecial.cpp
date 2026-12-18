//---------------------------------------------------------------------------
//! @file   ComponentSpecial.cpp
//! @brief  必殺技の基底コンポーネント
//---------------------------------------------------------------------------
#include <Game/Component/ComponentSpecial.h>
#include <Game/Component/ComponentStateMachine.h>

bool ComponentSpecial::IsTargetInRange(const ObjectPtr& target) const
{
    if(!target)
        return false;

    float3 diff = target->GetTranslate() - GetOwner()->GetTranslate();
    diff.y      = 0.0f;
    return (float)length(diff) <= GetAIRange();
}

ComponentStateMachine* ComponentSpecial::GetStateMachine() const
{
    return GetOwner()->GetComponent<ComponentStateMachine>().get();
}

void ComponentSpecial::GUI()
{
    __super::GUI();

    ImGui::Begin(GetOwner()->GetName().data());
    {
        ImGui::Separator();
        if(ImGui::TreeNode(GetName().data())) {
            bool enable = GetStatus(StatusBit::Enable);
            if(ImGui::Checkbox(u8"有効", &enable))
                SetStatus(StatusBit::Enable, enable);

            if(ImGui::Button(u8"削除"))
                GetOwner()->RemoveComponent(shared_from_this());

            ImGui::Text(u8"技のモーション中: %s", IsPerforming() ? u8"〇" : u8"×");
            ImGui::DragFloat(u8"CPUが使う距離", &ai_range_, 0.5f, 0.0f, 200.0f);

            ImGui::TreePop();
        }
    }
    ImGui::End();
}

CEREAL_REGISTER_TYPE(ComponentSpecial)
CEREAL_REGISTER_POLYMORPHIC_RELATION(Component, ComponentSpecial)
