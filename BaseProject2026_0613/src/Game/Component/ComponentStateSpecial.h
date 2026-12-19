#pragma once
//---------------------------------------------------------------------------
//! @file   ComponentStateSpecial.h
//! @brief  必殺技のモーション中のステート (プレイヤー/CPU共通・全部の技で共通)
//! @details ComponentSpecial::Activate() がこのステートに切り替える。
//!          ・その場から動かない(移動を受け付けない)
//!          ・モデルの動き(回転・傾き)は、付いている技の ComponentSpecial::UpdateModel に任せる
//!          ・抜ける時に、モデルの向きを技を始めた時に戻す
//!          技が終わった後に歩き・思考へ戻すのはステートマシン側(FinishSpecial)
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include <System/Component/Component.h>
#include <Game/Component/ComponentState.h>

USING_PTR(ComponentStateSpecial);

class ComponentStateSpecial : public ComponentState
{
public:
    BP_COMPONENT_DECL(ComponentStateSpecial, u8"必殺技ステート");

    void Init() override;
    void Update() override;
    void Exit() override;

private:
    bool   has_base_    = false;                 //!< 技を始めた時のモデル行列を覚えたか
    matrix base_matrix_ = matrix::identity();    //!< 技を始めた時のモデル行列

    //--------------------------------------------------------------------
    //! @name Cereal処理
    //--------------------------------------------------------------------
    //@{
    CEREAL_SAVELOAD(arc, ver) { arc(cereal::make_nvp("Component", cereal::base_class<Component>(this))); }
    //@}
};

CEREAL_CLASS_VERSION(ComponentStateSpecial, 1);
