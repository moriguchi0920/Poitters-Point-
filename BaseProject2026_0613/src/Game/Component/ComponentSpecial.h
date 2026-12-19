#pragma once
//---------------------------------------------------------------------------
//! @file   ComponentSpecial.h
//! @brief  必殺技の基底コンポーネント
//! @details 必殺技はこのクラスを継承したコンポーネントとして作り、キャラクターに1つだけ付ける。
//!          付けるのは PoittersPoint::AttachSpecial(ComponentSpecialFactory.h)。技はキャラクターの種類と切り離してあり、
//!          Player::SetSpecialType で好きな技に付け替えられる(キャラセレクトで技を選ぶ時に使う)
//!
//!   ■ 発動までの流れ (プレイヤー・CPU 共通。ComponentStateMachine が行う)
//!     1. ComponentStateMachine::CanStartSpecial()
//!          共通の条件(ゲージ満タン・ダウン中でない・他のモーション中でない など)を見た後、
//!          この技の CanActivate() / CanUseWhileHolding() を聞く
//!     2. ComponentStateMachine::StartSpecial()
//!          この技の Activate() を呼び、true が返ったらゲージを 0 に戻す
//!     3. 技のモーション中(IsPerforming() が true の間)は、
//!          ・キャラクターは ComponentStateSpecial になり、その場から動かず他の行動(掴む・投げる・回避)をしない
//!          ・無敵になる(仕様。Player::IsInvincible が IsInvincible() を見る)
//!     4. GetMotionDuration() の時間が過ぎると IsPerforming() が false になり、
//!          ComponentStateMachine::FinishSpecial() が1回だけ true を返す(プレイヤーは歩きに戻り、CPU は次の行動を考える)
//!     ※ 技の途中で止める必要がある時(脱落など)は Cancel() が呼ばれる
//!
//!   ■ 派生クラスで作るもの
//!     必須   : GetMotionDuration()(技のモーションの長さ)
//!     必要なら: OnActivate() / OnUpdateMotion()(時間に合わせて当たり判定を出す)/ OnCancel()
//!              UpdateModel()(モデルの向き・傾きを時間で変える。ComponentStateSpecial が毎フレーム呼ぶ)
//!              GetAnimationName()(技のアニメーション。tools/AnimMaker で作って CharacterData に足す)
//!              CanActivate() / CanUseWhileHolding() / GetAIRange() / IsTargetInRange()
//!     エフェクトのように技のモーションが終わっても残るものは、派生クラスの Update / Draw で扱う
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include <System/Component/Component.h>

USING_PTR(ComponentSpecial);

class ComponentStateMachine;
class ComponentModel;

class ComponentSpecial : public Component
{
public:
    BP_COMPONENT_DECL(ComponentSpecial, u8"必殺技基底");

    void Update() override;
    void GUI() override;

    //------------------------------------------------------------------
    //! @name 発動の流れ(ComponentStateMachine が呼ぶ)
    //------------------------------------------------------------------
    //@{
    //! @brief 必殺技を発動する(キャラクターを ComponentStateSpecial にして、技の時間を進め始める)
    //! @return 発動できたら true (ゲージを消費する)。false ならゲージは減らない
    bool Activate();

    //! @brief 技のモーション中か(この間キャラクターは他の行動をせず、無敵になる)
    bool IsPerforming() const { return performing_; }

    //! @brief 技を途中でやめる
    void Cancel();

    //! @brief 技ごとの追加の発動条件(共通の条件はステートマシン側で見る)
    virtual bool CanActivate() const { return true; }

    //! @brief 物を持ったまま発動できるか
    virtual bool CanUseWhileHolding() const { return false; }
    //@}

    //! @brief 技の最中で無敵か(仕様: 必殺技の最中は無敵)
    bool IsInvincible() const { return performing_; }

    //! @brief 技を始めてからの時間(秒)
    float GetTime() const { return time_; }

    //! @brief モデルを技の動きに合わせる(ComponentStateSpecial が毎フレーム呼ぶ)
    //! @param model       キャラクターのモデル
    //! @param base_matrix 技を始めた時のモデル行列(ここからの回転・傾きを掛ける)
    virtual void UpdateModel([[maybe_unused]] ComponentModel& model, [[maybe_unused]] const matrix& base_matrix) {}

    //! @brief 技のアニメーションの名前(CharacterData の anims_ の名前。ComponentStateSpecial が技の始めに1回流す)
    //! @details そのキャラクターに無い名前なら待機のままになる
    virtual const char* GetAnimationName() const { return "idle"; }

    //------------------------------------------------------------------
    //! @name CPU が使うかを決めるための情報
    //------------------------------------------------------------------
    //@{
    //! @brief 相手がこの距離以内にいたら使う目安(XZ 平面の距離)
    virtual float GetAIRange() const { return ai_range_; }

    //! @brief 相手が技の範囲内か。前方の扇形など、距離以外の条件がある技は派生クラスで作り直す
    virtual bool IsTargetInRange(const ObjectPtr& target) const;
    //@}

protected:
    //------------------------------------------------------------------
    //! @name 派生クラスで作る
    //------------------------------------------------------------------
    //@{
    //! @brief 技のモーションの長さ(秒)。この時間が過ぎると IsPerforming() が false になる
    virtual float GetMotionDuration() const { return 0.0f; }

    //! @brief 発動した時に1回呼ばれる。false を返すと発動をやめる(ゲージも減らない)
    virtual bool OnActivate() { return true; }

    //! @brief 技のモーション中に毎フレーム呼ばれる(time は技を始めてからの時間)
    virtual void OnUpdateMotion([[maybe_unused]] float time, [[maybe_unused]] float delta_time) {}

    //! @brief 技を途中でやめた時に呼ばれる
    virtual void OnCancel() {}
    //@}

    //! @brief キャラクターのステートマシン(無ければ nullptr)
    ComponentStateMachine* GetStateMachine() const;

    float ai_range_ = 30.0f;    //!< CPU が使う目安の距離

private:
    bool  performing_ = false;    //!< 技のモーション中
    float time_       = 0.0f;     //!< 技を始めてからの時間(秒)

    //--------------------------------------------------------------------
    //! @name Cereal処理
    //--------------------------------------------------------------------
    //@{
    CEREAL_SAVELOAD(arc, ver) { arc(cereal::make_nvp("Component", cereal::base_class<Component>(this))); }
    //@}
};

CEREAL_CLASS_VERSION(ComponentSpecial, 1);
