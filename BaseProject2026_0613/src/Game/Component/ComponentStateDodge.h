#pragma once
//---------------------------------------------------------------------------
//! @file   ComponentStateDodge.h
//! @brief  回避(飛び込み)ステート (プレイヤー/CPU共通)
//! @details 決まったこと(仕様 Q2)
//!           ・回避中に無敵は無い(移動して避けるだけ)
//!           ・短いクールダウンがある(ComponentStateMachine::DODGE_COOLDOWN)
//!           ・物を持っている時は回避できない
//!          流れ: 指定した方向へ前のめりに飛び込み、決まった時間で「1回の回避の距離」を進む
//!                → 伏せたまま少し動けない → 起き上がる → 終了(GetIsFinished)。歩きへ戻すのはステートマシン側
//!          移動の代わりに使えないよう、飛び込んだ後の隙(合計 約0.65秒)とクールダウンで「緊急の回避」にしている
//!          距離はキャラクターごと(CharacterData::dodge_distance_)。
//!          移動は物理(ComponentCharacterPhysics::Move)に速度を渡して行うので、壁や他のキャラクターで止まる。
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include <System/Component/Component.h>
#include <Game/Component/ComponentState.h>

USING_PTR(ComponentStateDodge);

class ComponentStateDodge : public ComponentState
{
public:
    BP_COMPONENT_DECL(ComponentStateDodge, u8"回避(飛び込み)ステート");

    void Init() override;
    void Update() override;
    void Exit() override;
    void GUI() override;

    //! @brief 回避の設定 (AddComponent / ChangeState の直後に呼ぶ)
    //! @param direction 進む方向(ワールド。水平だけを使う)
    //! @param distance  進む距離
    //! @param front_rot モデルの前方の回転(歩きステートと同じ値)
    void Setup(const float3& direction, float distance, float front_rot);

    //! @brief 起き上がり終わったか
    bool GetIsFinished() const { return finished_; }

    //! @brief 歩きステートに戻す時に引き継ぐ前方の回転
    float GetFrontRotate() const { return front_rot_; }

    //! @brief 飛び込みにかかる時間(秒)。距離をこの時間で進む
    static constexpr float DIVE_TIME = 0.32f;
    //! @brief 飛び込んだ後、伏せたまま動けない時間(秒)
    //! 回避は「緊急の回避」なので、移動の代わりに連続で使えないよう隙を作る
    static constexpr float LIE_TIME = 0.35f;
    //! @brief 起き上がりにかかる時間(秒。この間も動けない)
    static constexpr float RECOVER_TIME = 0.3f;

private:
    //! @brief モデルを前に倒す角度(度)を設定する
    void ApplyTilt(float degree);

    float3 direction_ = {0.0f, 0.0f, -1.0f};    //!< 進む方向
    float  distance_  = 30.0f;                  //!< 進む距離
    float  front_rot_ = 0.0f;                   //!< モデルの前方の回転(度)

    float  timer_         = 0.0f;                  //!< 回避を始めてからの時間
    float  tilt_          = 0.0f;                  //!< 今のモデルの傾き(度。マイナスで前に倒れる)
    bool   finished_      = false;                 //!< 起き上がり終わった
    bool   has_base_      = false;                 //!< 倒す前のモデル行列を覚えたか
    bool   use_animation_ = false;                 //!< dodge アニメーションで飛び込む(無ければ傾けるだけ)
    matrix base_matrix_   = matrix::identity();    //!< 倒す前のモデル行列

    float dive_tilt_ = -65.0f;    //!< 飛び込んでいる時の傾き(度)
    float hop_speed_ = 45.0f;     //!< 飛び込む時の小さな跳ね(上向きの初速。単位/秒)

    //--------------------------------------------------------------------
    //! @name Cereal処理
    //--------------------------------------------------------------------
    //@{
    CEREAL_SAVELOAD(arc, ver) { arc(cereal::make_nvp("Component", cereal::base_class<Component>(this))); }
    //@}
};

CEREAL_CLASS_VERSION(ComponentStateDodge, 1);
