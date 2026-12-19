#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_CharacterData.h
//! @brief  キャラクターごとの性能・見た目のデータ
//! @details 全キャラクターのデータは PoittersPoint_CharacterData.cpp の1か所にまとめる。
//!          キャラクターを作る時は Player::Spawn(キャラクターの種類, ...) を使い、
//!          モデルのパスやアニメーション、性能をシーン側に直接書かないこと。
//---------------------------------------------------------------------------
#include <System/Component/ComponentModel.h>

#include <string>
#include <vector>

namespace PoittersPoint {

//! @brief キャラクターの種類 (キャラクターセレクトの並び順)
enum class CharacterType
{
    Wizard,    //!< 魔法使い
    Power,     //!< パワー系
    Knight,    //!< 騎士
    Ninja,     //!< 忍者

    Count,    //!< 種類の数(キャラクターではない)
};

//! @brief パッシブ(常に効いている特性)の種類
enum class PassiveType
{
    None,         //!< なし
    FastGauge,    //!< 必殺ゲージが早く溜まる(魔法使い)
    HeavyBody,    //!< あまり吹っ飛ばない(パワー系)
    DamageCut,    //!< ダメージ軽減(騎士)
    Tenacity,     //!< 一定確率で死亡回避 きあいのハチマキ(忍者)
};

//! @brief 必殺技の種類
enum class SpecialType
{
    None,           //!< なし
    Tornado,        //!< 前方に広めの竜巻(魔法使い)
    SlowField,      //!< 一定時間、周りの移動速度が下がる(パワー系)
    CircleSlash,    //!< 周囲に円形の斬撃(騎士)
    PoisonArea,     //!< 範囲毒ダメージのエリア(忍者)
};

//! @brief キャラクター1体分のデータ
//! @note  「未使用」と書いた項目は、データとして先に用意しているだけで、まだゲームに反映していない。
//!        必殺技は ToDo の B2 で1種ずつ作っている(騎士の CircleSlash は作成済み)。
struct CharacterData
{
    CharacterType type_ = CharacterType::Knight;    //!< 種類
    const char*   name_ = u8"騎士";                 //!< 表示名

    //------------------------------------------------------------------
    //! @name 見た目 (モデルは仮。差し替える時はデータだけを変える)
    //------------------------------------------------------------------
    //@{
    std::string                  model_path_;                                 //!< モデルのファイルパス
    std::vector<Animation::Desc> anims_;                                      //!< アニメーション {名前、ファイルパス、ファイル内番号、再生速度}
    float3                       local_scale_     = {0.11f, 0.11f, 0.11f};    //!< モデルの大きさを合わせるスケール
    std::string                  hand_bone_       = "mixamorig:RightHand";    //!< 物を持つ手のボーン名
    std::string                  upper_body_bone_ = "mixamorig:Spine";        //!< 上半身だけのアニメーション(空中投げ)を再生する起点のボーン名
    //@}

    //------------------------------------------------------------------
    //! @name 基本性能
    //------------------------------------------------------------------
    //@{
    float max_hp_          = 100.0f;    //!< 最大体力 (基準 100)
    float move_speed_      = 0.3f;      //!< 移動速度 (1/60秒あたりの移動量)
    float throw_power_     = 1.0f;      //!< 投げた物の速さの倍率
    float lift_time_ratio_ = 1.0f;      //!< 持ち上げにかかる時間の倍率(小さいほど早く持ち上げる)
    float dodge_distance_  = 30.0f;     //!< 回避(飛び込み)1回で進む距離
    //@}

    //------------------------------------------------------------------
    //! @name パッシブ・必殺技 (倍率は 1.0 で補正なし)
    //------------------------------------------------------------------
    //@{
    float       damage_taken_ratio_ = 1.0f;                 //!< 受けるダメージの倍率 (騎士のダメージ軽減)
    float       knockback_ratio_    = 1.0f;                 //!< 吹っ飛ぶ強さの倍率 (パワー系のあまり吹っ飛ばない)
    float       gauge_gain_ratio_   = 1.0f;                 //!< 必殺ゲージが溜まる速さの倍率 (魔法使いの溜まるのが早い)
    float       tenacity_chance_    = 0.0f;                 //!< 倒れるダメージを受けた時に体力 1 で耐える確率 0.0〜1.0 (忍者のきあいのハチマキ)
    PassiveType passive_            = PassiveType::None;    //!< パッシブの種類(表示用。効果は上の倍率・確率で決まる)
    SpecialType special_ = SpecialType::None;    //!< 最初に付く必殺技 (Player::SetSpecialType で別の技に変えられる。キャラセレクトで技を選ぶ時に使う)
    //@}
};

//! @brief キャラクターのデータを取得する
//! @param type キャラクターの種類
//! @return データ(全キャラクター共通の表の中身。書き換えずにコピーして使う)
const CharacterData& GetCharacterData(CharacterType type);

//! @brief 必殺技の名前(画面に出す用。UTF-8)
const char* GetSpecialName(SpecialType type);

}    // namespace PoittersPoint
