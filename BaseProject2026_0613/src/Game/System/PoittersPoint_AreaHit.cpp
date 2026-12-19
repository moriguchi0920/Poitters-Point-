//---------------------------------------------------------------------------
//! @file   PoittersPoint_AreaHit.cpp
//! @brief  範囲に入っているキャラクターを集める共通処理
//---------------------------------------------------------------------------
#include "PoittersPoint_AreaHit.h"
#include "Game/Object/PoittersPoint_Player.h"

namespace PoittersPoint {

std::vector<PlayerPtr> FindCharactersInCircle(const float3& center, float radius, float height, const Object* exclude)
{
    // 足元より少し下にいる人(坂・着地の途中など)も含める
    constexpr float BELOW = 5.0f;

    std::vector<PlayerPtr> result;
    for(auto& character : Scene::Object::GetArray<Player>()) {
        if(!character || character.get() == exclude || !character->IsAlive()) {
            continue;
        }

        const float3 pos = character->GetTranslate();
        const float  dy  = pos.y - center.y;
        if(dy < -BELOW || height < dy) {
            continue;
        }

        const float dx = pos.x - center.x;
        const float dz = pos.z - center.z;
        if(dx * dx + dz * dz <= radius * radius) {
            result.push_back(character);
        }
    }
    return result;
}

float3 HorizontalDirection(const float3& from, const float3& to)
{
    float3 dir = {to.x - from.x, 0.0f, to.z - from.z};
    if((float)length(dir) < 0.0001f) {
        return {0.0f, 0.0f, 1.0f};
    }
    return normalize(dir);
}

}    // namespace PoittersPoint
