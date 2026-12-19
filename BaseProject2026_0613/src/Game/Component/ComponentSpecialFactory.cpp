//---------------------------------------------------------------------------
//! @file   ComponentSpecialFactory.cpp
//! @brief  必殺技の種類(SpecialType)から、技のコンポーネントを付ける
//---------------------------------------------------------------------------
#include <Game/Component/ComponentSpecialFactory.h>
#include <Game/Component/ComponentSpecialCircleSlash.h>

namespace PoittersPoint {

ComponentSpecialPtr AttachSpecial(Object& owner, SpecialType type)
{
    // 技は1つだけ。前の技を外す
    for(auto& special : owner.GetComponents<ComponentSpecial>()) {
        owner.RemoveComponent(special);
    }

    switch(type) {
    case SpecialType::CircleSlash:
        return owner.AddComponent<ComponentSpecialCircleSlash>();
    // @todo 残りの技(Tornado / SlowField / PoisonArea)は ToDo B2 で1種ずつ足す
    default:
        return nullptr;
    }
}

bool IsSpecialAvailable(SpecialType type)
{
    switch(type) {
    case SpecialType::CircleSlash:
        return true;
    default:
        return false;
    }
}

}    // namespace PoittersPoint
