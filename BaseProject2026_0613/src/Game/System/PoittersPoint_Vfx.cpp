//---------------------------------------------------------------------------
//! @file   PoittersPoint_Vfx.cpp
//! @brief  ゲームで使うエフェクト(Effekseer)を名前で再生する
//---------------------------------------------------------------------------
#include "PoittersPoint_Vfx.h"

#include <System/Component/ComponentEffect.h>

#include <array>

namespace PoittersPoint::Vfx {

namespace {

//! @brief エフェクトのファイル(Id の順)
constexpr std::array<const char*, static_cast<size_t>(Id::Count)> PATHS = {
    "data/Game/Effects/VFX_PP_HitRock.efkefc",
    "data/Game/Effects/VFX_PP_HitLog.efkefc",
    "data/Game/Effects/VFX_PP_SlimeBurst.efkefc",
    "data/Game/Effects/VFX_PP_LandDust.efkefc",
    "data/Game/Effects/VFX_PP_DodgeDust.efkefc",
    "data/Game/Effects/VFX_PP_Recover.efkefc",
    "data/Game/Effects/VFX_PP_Eliminated.efkefc",
    "data/Game/Effects/VFX_PP_GaugeFull.efkefc",
    "data/Game/Effects/VFX_PP_Endure.efkefc",
    "data/Game/Effects/VFX_PP_Guard.efkefc",
};

const char* PathOf(Id id)
{
    auto index = static_cast<size_t>(id);
    return index < PATHS.size() ? PATHS[index] : "";
}

}    // namespace

ObjectPtr Play(Id id, const float3& pos, float yaw, float scale)
{
    const float s = WORLD_SCALE * scale;
    return ComponentEffect::Object::Create(PathOf(id), pos, {0.0f, yaw, 0.0f}, {s, s, s});
}

ObjectPtr PlayLoop(Id id, const float3& pos, const int4& color, float scale)
{
    auto obj = Scene::Object::Create<Object>("vfx_loop");
    if(!obj) {
        return nullptr;
    }
    const float s = WORLD_SCALE * scale;
    obj->SetTranslate(pos);
    obj->SetScaleAxisXYZ({s, s, s});
    auto effect = obj->AddComponent<ComponentEffect>(PathOf(id));
    effect->SetColor(color.x, color.y, color.z, color.w);
    effect->Play(true);
    return obj;
}

void SetColor(const ObjectPtr& effect, const int4& color)
{
    if(!effect) {
        return;
    }
    if(auto component = effect->GetComponent<ComponentEffect>()) {
        component->SetColor(color.x, color.y, color.z, color.w);
    }
}

void Stop(const ObjectPtr& effect)
{
    if(!effect) {
        return;
    }
    if(auto component = effect->GetComponent<ComponentEffect>()) {
        component->Stop();
    }
    Scene::Object::Release(effect);
}

float YawFromDirection(const float3& dir)
{
    if(fabsf(dir.x) < 0.0001f && fabsf(dir.z) < 0.0001f) {
        return 0.0f;
    }
    return atan2f(dir.x, dir.z) * RadToDeg;
}

void Preload()
{
    // ComponentEffect はファイルごとに1回だけ読み込んで使い回す。読み込みだけしたいので、見えない所で再生してすぐ消す
    for(auto path : PATHS) {
        auto obj = Scene::Object::Create<Object>("vfx_preload");
        if(!obj) {
            continue;
        }
        obj->AddComponent<ComponentEffect>(path);
        Scene::Object::Release(obj);
    }
}

}    // namespace PoittersPoint::Vfx
