#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_Player.h
//! @brief  PoittersPoint_Player
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include "Game/System/PoittersPoint_CharacterData.h"
#include "Game/System/PoittersPoint_HitReceiver.h"

class ComponentGrabbable;
namespace PoittersPoint {
// namespace PoittersPoint

USING_PTR(Player);
class Player : public Object, public IHitReceiver
{
public:
    BP_OBJECT_DECL(Player, "PoittersPoint::Player");

    //! @brief キャラクターを作成する(プレイヤーとCPUの両方で使用する)
    //! @details キャラクターのデータ(モデル・性能)を Init より前に渡してから初期化する。
    //!          キャラクターは必ずこの関数で作ること(Scene::Object::Create<Player>() だと騎士のデータで作られる)
    //! @param type     キャラクターの種類
    //! @param name     オブジェクト名(空なら "Player")
    //! @param position 出現位置
    //! @return 作成したキャラクター。操作(ComponentPlayerState)/CPU(ComponentCPUState)のステートマシンは呼び出し側で付ける
    static PlayerPtr Spawn(CharacterType type, std::string_view name, const float3& position);

    //! @brief 初期化
    //! @return 初期化終了
    bool Init() override;

    //! @brief 更新
    //! 視界内の掴み可能対象を検知する
    void Update() override;

    //! @brief 掴み対象の判定(プレイヤーとCPU共通)
    //! 体が触れていて、向いている方向(正面 grab_half_angle_ 度以内)にある「今掴める」物を探す
    //! 物を優先し、物が無い時だけキャラクターを対象にする
    void OnEyeSight();

    //! @brief 視線判定で捕らえた一番近い掴み可能対象を取得する
    const ObjectWeakPtr& GetEyeSightTarget() const;

    //! @brief キャラクターのデータを設定する
    //! @attention Init より前にしか設定できない(モデルや体力は Init で作るため)。通常は Spawn を使う
    void SetCharacterStatus(const CharacterData& data);

    //! @brief キャラクターのデータを取得する
    const CharacterData& GetCharacterStatus() const { return data_; }

    //! @brief キャラクターの種類を取得する
    CharacterType GetCharacterType() const { return data_.type_; }

    //! @brief 移動スピードを取得する
    float GetMoveSpeed() const { return data_.move_speed_; }

    //! @brief 投げる力の倍率を取得する
    float GetThrowPower() const { return data_.throw_power_; }

    //! @brief 持ち上げ時間の倍率を取得する
    float GetLiftTimeRatio() const { return data_.lift_time_ratio_; }

    //! @brief 回避(飛び込み)1回で進む距離を取得する
    float GetDodgeDistance() const { return data_.dodge_distance_; }

    //! @brief 必殺技を変える(付いていた技は外れる。キャラセレクトで選んだ技を付ける時に使う)
    //! @details Init の後(Spawn の後)でも呼べる。まだ作っていない技なら技は無しになる
    void SetSpecialType(SpecialType type);

    //! @brief 今の必殺技の種類
    SpecialType GetSpecialType() const { return special_type_; }

    //------------------------------------------------------------------
    //! @name 被弾 (IHitReceiver。攻撃する側は PoittersPoint_Hit.h の ApplyHit を使う)
    //------------------------------------------------------------------
    //@{
    //! @brief 攻撃を受ける
    //! @details キャラクターごとのパッシブをここでまとめて反映する
    //!          ・受けるダメージの倍率(騎士)   ・吹っ飛ぶ強さの倍率(パワー系)
    //!          ・倒れるダメージを確率で体力 1 で耐える(忍者)
    //!          ・必殺ゲージ：当てた人と当てられた人の両方に溜まる
    //! @param damage   ダメージ(パッシブを反映する前)
    //! @param knock    吹き飛ばす速度(単位/秒。パッシブを反映する前)
    //! @param attacker 攻撃した人(投げた人。いなければ nullptr)
    void TakeHit(float damage, const float3& knock, Object* attacker) override;

    //! @brief 最後に「きあいのハチマキ」で耐えてからの時間(秒。耐えたことが無ければ大きい値)
    //! HUD の「こらえた!」の表示に使う
    float GetTimeSinceEndure() const { return time_since_endure_; }

    //! @brief 無敵か
    //! @details 起き上がった後の一定時間(StartInvincible)と、倒れている間(脱落していない時)は無敵。
    //!          無敵の間は攻撃が当たらず(ApplyHit が TakeHit を呼ばない)、掴まれもしない
    bool IsInvincible() const override;

    //! @brief 無敵時間を始める(残りの方が長ければそのまま)
    //! @param seconds 無敵の秒数
    void StartInvincible(float seconds);

    //! @brief 無敵時間をすぐに終わらせる(無敵の間に物を投げた時など)
    void EndInvincible();

    //! @brief 起き上がった後の無敵時間の残り(秒)
    float GetInvincibleTime() const { return invincible_time_; }

    //! @brief 起き上がった後の無敵時間(秒)
    static constexpr float INVINCIBLE_AFTER_RECOVER = 1.5f;
    //@}

    //! @brief 生存しているか(脱落処理が始まったらfalse)
    //! カメラの生存者判定やステージの勝敗判定で使う
    bool IsAlive() const;

    //------------------------------------------------------------------
    //! @name 参加枠 (HUD の並び順・色、頭上の 1P / CPU 表示に使う)
    //------------------------------------------------------------------
    //@{
    //! @brief 参加枠を設定する
    //! @param slot     枠の番号(0 から。HUD の並び順と色を決める)
    //! @param label    表示名("1P" / "CPU1" など)
    //! @param is_human 人間が操作しているか
    void SetEntry(int slot, std::string_view label, bool is_human);

    //! @brief 枠の番号(設定されていなければ -1)
    int GetSlot() const { return slot_; }

    //! @brief 表示名(設定されていなければオブジェクト名)
    std::string GetLabel() const;

    //! @brief 人間が操作しているか
    bool IsHuman() const { return is_human_; }
    //@}

private:
    //! @brief 脱落できる状態になっていれば脱落処理を始める
    //! HPが0になった瞬間に脱落させると、持ち上げ・投げの途中で物が手に残ったり、
    //! 掴んでいる相手の処理が壊れたりするため、安全なタイミングまで待つ
    //! (HPが0になった時点で ComponentStateMachine がダウンさせ、操作は効かなくなっている)
    void UpdateDead();

    //! @brief 必殺ゲージが満タンの間、足元にキャラクターの色のオーラを出す
    void UpdateGaugeAura();

    //! @brief キャラクターごとのオーラの色(0〜255)
    int4 GetAuraColor() const;

    // 必殺ゲージ満タンのオーラ(出ていなければ nullptr)
    ObjectPtr gauge_aura_;

    // 体の中心の高さ(足元から。エフェクトを出す位置)
    static constexpr float BODY_HEIGHT = 11.0f;

    //! @brief 脱落処理を始める
    //! 操作/CPUのステートマシンとステートを外し、持ち物を手放してComponentStateDeadを付ける
    void StartDead();

    // 脱落処理を始めたか
    bool is_dead_ = false;

    // 最後に「きあいのハチマキ」で耐えてからの時間(秒)
    float time_since_endure_ = 999.0f;

    //! @brief 無敵時間を減らし、無敵の間はモデルを点滅させる
    void UpdateInvincible();

    // 起き上がった後の無敵時間の残り(秒)
    float invincible_time_ = 0.0f;
    // 点滅用の経過時間(秒)
    float blink_timer_ = 0.0f;
    // 倒れている間も無敵にするか(GUI で切り替えて確認できる)
    bool invincible_while_down_ = true;

    // 参加枠(SetEntry で設定する)
    int         slot_ = -1;
    std::string label_;
    bool        is_human_ = false;

    // 視線判定で捕らえた一番近い掴み可能対象
    ObjectWeakPtr eyesight_target_;

    // 掴める方向(正面からの角度・度)。距離は「体が触れていること」で判定する
    float grab_half_angle_ = 60.0f;

    // キャラクターのデータ(モデル・アニメーション・性能)。中身は PoittersPoint_CharacterData.cpp で決める
    // Spawn を使わずに作られた時(GUIからの生成など)は騎士のデータになる
    CharacterData data_ = GetCharacterData(CharacterType::Knight);

    // 今の必殺技(SetSpecialType で変える)
    SpecialType special_type_ = SpecialType::None;
};

}    // namespace PoittersPoint

CEREAL_REGISTER_TYPE(PoittersPoint::Player);
CEREAL_REGISTER_POLYMORPHIC_RELATION(Object, PoittersPoint::Player);
