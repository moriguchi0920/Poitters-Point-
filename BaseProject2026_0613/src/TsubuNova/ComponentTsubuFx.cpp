//---------------------------------------------------------------------------
//! @file   ComponentTsubuFx.cpp
//! @brief  Object に TsubuNova のエフェクトを付けるコンポーネント
//---------------------------------------------------------------------------
#include "ComponentTsubuFx.h"
#include <System/Scene.h>

#include <ImGuizmo/ImGuizmo.h>    // DecomposeMatrixToComponents

#include <cmath>
#include <cstdio>

void ComponentTsubuFx::Init()
{
    __super::Init();

    // 位置は Object が動いた後(アタッチなども済んだ後)に取る
    Scene::GetCurrentScene()->SetPriority(shared_from_this(), ProcTiming::PostUpdate, static_cast<ProcPriority>(ProcPriority::LOWEST + 1));
}

f32 ComponentTsubuFx::Scale() const
{
    if(radius_ <= 0.0f)
        return TsubuFx::kDefaultScale;
    return radius_ / TsubuFx::RadiusCm(TsubuFx::Find(name_));
}

void ComponentTsubuFx::Play()
{
    TsubuFx::Stop(handle_);
    handle_  = TsubuFx::PlayMatrix(TsubuFx::Find(name_), GetWorldMatrix(), Scale());
    playing_ = true;
    TsubuFx::SetSpeed(handle_, speed_);
}

void ComponentTsubuFx::Stop()
{
    TsubuFx::Stop(handle_);
    handle_  = 0;
    playing_ = false;
}

void ComponentTsubuFx::SetEffect(std::string_view name)
{
    name_ = name;
    Play();
}

void ComponentTsubuFx::PostUpdate()
{
    __super::PostUpdate();

    if(!playing_ || name_.empty())
        return;

    if(!TsubuFx::IsPlaying(handle_)) {
        // 初めて・ループするよう頼まれた時は出し直す。ループしないエフェクトは 1 回で止める
        if(handle_ == 0 || loop_) {
            Play();
        }
        else {
            playing_ = false;
            handle_  = 0;
            return;
        }
    }

    // Object(と、このコンポーネントのずれ)に合わせる
    TsubuFx::SetMatrix(handle_, GetWorldMatrix(), Scale());
    TsubuFx::SetVisible(handle_, !GetStatus(StatusBit::NoDraw));
}

void ComponentTsubuFx::Exit()
{
    TsubuFx::Stop(handle_);
    handle_ = 0;
    __super::Exit();
}

const matrix ComponentTsubuFx::GetWorldMatrix() const
{
    return mul(GetMatrix(), GetOwner()->GetWorldMatrix());
}

const matrix ComponentTsubuFx::GetOldWorldMatrix() const
{
    return mul(GetMatrix(), GetOwner()->GetOldWorldMatrix());
}

void ComponentTsubuFx::GUI()
{
    assert(GetOwner());
    auto obj_name = GetOwner()->GetName();

    ImGui::Begin(obj_name.data());
    {
        ImGui::Separator();
        if(ImGui::TreeNode("TsubuFx")) {
            if(ImGui::Button(u8"削除"))
                GetOwner()->RemoveComponent(shared_from_this());

            // エフェクトを選ぶ
            int current = TsubuFx::Find(name_);
            if(ImGui::BeginCombo(u8"エフェクト", current >= 0 ? TsubuFx::Name(current) : u8"(なし)")) {
                for(int i = 0; i < TsubuFx::Count(); ++i) {
                    if(ImGui::Selectable(TsubuFx::Name(i), i == current))
                        SetEffect(TsubuFx::Name(i));
                }
                ImGui::EndCombo();
            }

            ImGui::DragFloat(u8"半径(0 = 作った大きさ)", &radius_, 0.01f, 0.0f, 100.0f, "%.2f");
            if(ImGui::DragFloat(u8"速さ", &speed_, 0.01f, 0.0f, 10.0f, "%.2f"))
                TsubuFx::SetSpeed(handle_, speed_);
            ImGui::Checkbox(u8"終わったら出し直す", &loop_);

            if(IsPlaying()) {
                ImGui::TextColored({0.5f, 1.0f, 0.5f, 1.0f}, u8"再生中 %.2f / %.2f 秒", TsubuFx::Time(handle_), TsubuFx::Duration(TsubuFx::Find(name_)));
                if(ImGui::Button("Stop"))
                    Stop();
            }
            else if(ImGui::Button("Play")) {
                Play();
            }

            // ずれ(Object から見た場所・回転・大きさ)
            float* mat = offset_.f32_128_0;
            float  t[3], r[3], s[3];
            ImGuizmo::DecomposeMatrixToComponents(mat, t, r, s);
            ImGui::DragFloat3(u8"座標(T)", t, 0.01f, -100000.0f, 100000.0f, "%.2f");
            ImGui::DragFloat3(u8"回転(R)", r, 0.1f, -360.0f, 360.0f, "%.2f");
            ImGui::DragFloat3(u8"サイズ(S)", s, 0.01f, 0.0f, 1000.0f, "%.2f");
            ImGuizmo::RecomposeMatrixFromComponents(t, r, s, mat);

            ImGui::TreePop();
        }
    }
    ImGui::End();
}
