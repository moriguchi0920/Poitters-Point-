//---------------------------------------------------------------------------
//! @file   ComponentTsubuFx.h
//! @brief  Object に TsubuNova のエフェクトを付けるコンポーネント(Object を動かすとついて来る)
//! @details obj->AddComponent<ComponentTsubuFx>("AstralBloom");
//!          obj->AddComponent<ComponentTsubuFx>(TsubuFx::Clip::AstralBloom, 1.5f);    // 半径 1.5m にする
//!          向き: Object の Y(上)がエフェクトの上、Z(前)がエフェクトの前。Object の Scale も大きさに掛かる。
//!          ずらしたい時は SetMatrix(Object から見た行列)。
//!          ループしないエフェクトは終わったら止まる(SetLoop(true) で出し直し続ける。Play() でもう一度出す)。
//---------------------------------------------------------------------------
#pragma once

#include <System/Component/Component.h>
#include <System/Component/ComponentTransform.h>
#include <System/Object.h>

#include "TsubuFx.h"

#include <string>

USING_PTR(ComponentTsubuFx);

class ComponentTsubuFx final : public Component, public IMatrix<ComponentTsubuFx>
{
public:
    BP_COMPONENT_DECL(ComponentTsubuFx, u8"TsubuNova エフェクト");

    ComponentTsubuFx() {}

    void Construct(ObjectPtr owner) { __super::Construct(owner); }

    //! @param radius 大きさ(エフェクトの広がりの半径、ワールドの長さ)。0 以下ならエディタで作った大きさ(cm → m)
    void Construct(ObjectPtr owner, std::string_view name, f32 radius = 0.0f)
    {
        __super::Construct(owner);
        name_   = name;
        radius_ = radius;
    }

    void Construct(ObjectPtr owner, TsubuFx::Clip clip, f32 radius = 0.0f) { Construct(owner, TsubuFx::Name(static_cast<int>(clip)), radius); }

    void Init() override;
    void PostUpdate() override;
    void Exit() override;
    void GUI() override;

    //------------------------------------------------------------------------
    //! @name エフェクト操作
    //------------------------------------------------------------------------
    //@{

    //! @brief エフェクトを変える(すぐ出し直す)
    void SetEffect(std::string_view name);

    //! @brief 大きさ(広がりの半径、ワールドの長さ。0 以下ならエディタで作った大きさ)
    void SetRadius(f32 radius) { radius_ = radius; }

    //! @brief ループしないエフェクトを、終わったら出し直すか
    void SetLoop(bool loop) { loop_ = loop; }

    //! @brief 最初から出す
    void Play();

    //! @brief 止める(消す)
    void Stop();

    //! @brief 出ているか
    bool IsPlaying() const { return TsubuFx::IsPlaying(handle_); }

    //! @brief 再生の速さ
    void SetSpeed(f32 speed)
    {
        speed_ = speed;
        TsubuFx::SetSpeed(handle_, speed);
    }

    const std::string& GetEffectName() const { return name_; }

    //@}

    //---------------------------------------------------------------------------
    //! @name IMatrixインターフェースの利用するための定義(Object から見たずれ)
    //---------------------------------------------------------------------------
    //@{
    matrix&       Matrix() override { return offset_; }
    const matrix& GetMatrix() const override { return offset_; }

    ComponentTsubuFxPtr SharedThis() { return std::dynamic_pointer_cast<ComponentTsubuFx>(shared_from_this()); }

    const matrix GetWorldMatrix() const override;
    const matrix GetOldWorldMatrix() const override;
    //@}

private:
    f32 Scale() const;

    matrix      offset_ = matrix::identity();
    std::string name_;
    f32         radius_  = 0.0f;
    f32         speed_   = 1.0f;
    bool        loop_    = false;
    bool        playing_ = true;    //!< Stop を呼ぶまで出す
    u32         handle_  = 0;

    CEREAL_SAVELOAD(arc, ver)
    {
        arc(cereal::make_nvp("owner", owner_),
            cereal::make_nvp("offset", offset_),
            cereal::make_nvp("name", name_),
            cereal::make_nvp("radius", radius_),
            cereal::make_nvp("loop", loop_));
        arc(cereal::make_nvp("Component", cereal::base_class<Component>(this)));
        handle_ = 0;    // 出し直す
    }
};

CEREAL_REGISTER_TYPE(ComponentTsubuFx)
CEREAL_REGISTER_POLYMORPHIC_RELATION(Component, ComponentTsubuFx)
