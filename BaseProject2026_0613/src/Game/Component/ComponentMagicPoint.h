#pragma once
//---------------------------------------------------------------------------
//! @file   ComponentMagicPoint.h
//! @brief  必殺ゲージ(MP)コンポーネント
//! @details 決まったこと(仕様 Q3)
//!           ・当てた時・当てられた時・時間経過 のすべてで溜まる
//!           ・試合開始時は 0。満タンでボタンを押して発動し、使うと 0 に戻る
//!          溜まる量は下の SpecialGauge にまとめている。キャラクターごとの溜まる速さの倍率は SetGainRatio で設定する
//!          (魔法使いのパッシブ「必殺ゲージが溜まるのが早い」)
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include <System/Component/Component.h>

USING_PTR(ComponentMagicPoint);

//! @brief 必殺ゲージの溜まる量 (仮の値。調整は ToDo の A10)
namespace SpecialGauge {
constexpr float MAX        = 100.0f;    //!< 満タンの量
constexpr float PER_SECOND = 60.0f;     //!< 試合中、1秒ごとに溜まる量。注意: 必殺技の確認用に 60(約2秒で満タン)にしている。本番は 2.0f(50秒で満タン)
constexpr float ON_HIT     = 12.0f;     //!< 投げた物・爆発を相手に当てた時に溜まる量
constexpr float ON_DAMAGED = 8.0f;      //!< 当てられた時に溜まる量
}    // namespace SpecialGauge

class ComponentMagicPoint : public Component
{
public:
    BP_COMPONENT_DECL(ComponentMagicPoint, u8"必殺ゲージ(MP)コンポーネント");

    void Init() override;

    //! @brief ゲージの量を取得する
    float GetMagicPoints() const;

    //! @brief ゲージの最大量を取得する
    float GetMaxMagicPoints() const { return max_magic_points_; }

    //! @brief ゲージの割合 0.0〜1.0
    float GetRatio() const;

    //! @brief 満タンか(必殺技を使える量が溜まっているか)
    bool IsFull() const;

    //! @brief ゲージを溜める (溜まる速さの倍率が掛かる。最大量で止まる)
    //! @param amount 溜める量(倍率を掛ける前)
    void AddGauge(float amount);

    //! @brief 溜まる速さの倍率を設定する(キャラクターのデータから設定する)
    //! (0 未満はゲージが減ってしまうので 0 にする)
    void SetGainRatio(float ratio) { gain_ratio_ = ratio > 0.0f ? ratio : 0.0f; }

    //! @brief 溜まる速さの倍率
    float GetGainRatio() const { return gain_ratio_; }

    //! @brief 引数の消費量でゲージを減らす (必殺技を使った時は GetMaxMagicPoints() を渡して 0 に戻す)
    //! @param cost
    void UseMP(float cost);

    //! @brief 最大量を設定
    //! @param new_max_mp
    void SetMaxMP(float new_max_mp);

    //! @brief 最大量と現在の量を設定
    //! @param new_mp
    void SetMaxAndCurrentMP(float new_mp);

    //! @brief 最大量と現在の量をそれぞれ設定
    //! @param new_max_mp
    //! @param new_mp
    void SetMaxAndCurrentMP(float new_max_mp, float new_mp);

    //! @brief GUI
    //! GUIでのゲージの確認や変更に使用
    void GUI() override;

private:
    // ゲージの量(試合開始時は 0)
    float magic_points_ = 0.0f;

    // 最大量
    // ※以前はstaticだったため全キャラクターで共有されていた。コンポーネントごとに持つようにした
    float max_magic_points_ = SpecialGauge::MAX;

    // 溜まる速さの倍率(1.0 で補正なし)
    float gain_ratio_ = 1.0f;

    // SetMax～で値が設定済みか(設定済みならInitで現在の量を上書きしない)
    bool is_mp_set_ = false;

    //--------------------------------------------------------------------
    //! @name Cereal処理
    //--------------------------------------------------------------------
    //@{

    //! @brief セーブ
    // @param arc アーカイバ
    // @param ver バージョン
    CEREAL_SAVELOAD(arc, ver) { arc(cereal::make_nvp("Component", cereal::base_class<Component>(this))); }
};

CEREAL_CLASS_VERSION(ComponentMagicPoint, 1);
