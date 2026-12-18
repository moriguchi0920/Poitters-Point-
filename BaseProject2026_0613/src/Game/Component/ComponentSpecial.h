#pragma once
//---------------------------------------------------------------------------
//! @file   ComponentSpecial.h
//! @brief  必殺技の基底コンポーネント
//! @details 必殺技はこのクラスを継承したコンポーネントとして作り、キャラクターに1つだけ付ける。
//!          (付ける処理は ToDo B2 で作る。CharacterData::special_ の種類に合わせて付ける想定)
//!
//!   ■ 発動までの流れ (プレイヤー・CPU 共通。ComponentStateMachine が行う)
//!     1. ComponentStateMachine::CanStartSpecial()
//!          共通の条件(ゲージ満タン・ダウン中でない・他のモーション中でない など)を見た後、
//!          この技の CanActivate() / CanUseWhileHolding() を聞く
//!     2. ComponentStateMachine::StartSpecial()
//!          この技の Activate() を呼び、true が返ったらゲージを 0 に戻す
//!     3. IsPerforming() が true の間は、キャラクターは他の行動(掴む・投げる・回避)をしない
//!     4. IsPerforming() が false になったら、ComponentStateMachine::FinishSpecial() が1回だけ true を返す
//!          プレイヤーは歩きに戻り、CPU は次の行動を考える
//!     ※ 技の途中で攻撃を受けてダウンした時は Cancel() が呼ばれる
//!
//!   ■ 派生クラスで作るもの
//!     必須   : Activate() / IsPerforming()
//!     必要なら: CanActivate() / CanUseWhileHolding() / Cancel() / GetAIRange() / IsTargetInRange()
//!     技のモーション中に専用のステートを使う場合は、Activate() の中で
//!     GetStateMachine()->ChangeState<専用ステート>() してよい(終わったらステートマシンが歩き・思考へ戻す)
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include <System/Component/Component.h>

USING_PTR(ComponentSpecial);

class ComponentStateMachine;

class ComponentSpecial : public Component
{
public:
    BP_COMPONENT_DECL(ComponentSpecial, u8"必殺技基底");

    //------------------------------------------------------------------
    //! @name 派生クラスで作る
    //------------------------------------------------------------------
    //@{
    //! @brief 必殺技を発動する
    //! @return 発動できたら true (ゲージを消費する)。false ならゲージは減らない
    virtual bool Activate() { return false; }

    //! @brief 技のモーション中か(この間キャラクターは他の行動をしない)
    //! @note  エリアが残る技など、効果だけが残る場合はキャラクターが動けるようになった時点で false にする
    virtual bool IsPerforming() const { return false; }

    //! @brief 技を途中でやめる(被弾してダウンした時などに呼ばれる)
    virtual void Cancel() {}

    //! @brief 技ごとの追加の発動条件(共通の条件はステートマシン側で見る)
    virtual bool CanActivate() const { return true; }

    //! @brief 物を持ったまま発動できるか
    virtual bool CanUseWhileHolding() const { return false; }
    //@}

    //------------------------------------------------------------------
    //! @name CPU が使うかを決めるための情報
    //------------------------------------------------------------------
    //@{
    //! @brief 相手がこの距離以内にいたら使う目安(XZ 平面の距離)
    virtual float GetAIRange() const { return ai_range_; }

    //! @brief 相手が技の範囲内か。前方の扇形など、距離以外の条件がある技は派生クラスで作り直す
    virtual bool IsTargetInRange(const ObjectPtr& target) const;
    //@}

    void GUI() override;

protected:
    //! @brief キャラクターのステートマシン(無ければ nullptr)
    ComponentStateMachine* GetStateMachine() const;

    float ai_range_ = 30.0f;    //!< CPU が使う目安の距離

private:
    //--------------------------------------------------------------------
    //! @name Cereal処理
    //--------------------------------------------------------------------
    //@{
    CEREAL_SAVELOAD(arc, ver) { arc(cereal::make_nvp("Component", cereal::base_class<Component>(this))); }
    //@}
};

CEREAL_CLASS_VERSION(ComponentSpecial, 1);
