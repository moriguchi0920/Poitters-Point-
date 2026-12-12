//---------------------------------------------------------------------------
//! @file   PoittersPoint_CharacterData.cpp
//! @brief  キャラクターごとの性能・見た目のデータ (全キャラクターの設定はここだけに書く)
//---------------------------------------------------------------------------
#include "PoittersPoint_CharacterData.h"

#include <array>

namespace PoittersPoint {

namespace {

//! @brief 仮モデル(Player.mv1)とそのアニメーションを使うデータを作る
//! @details 今は全キャラクターがこの仮モデルを使っている。
//!          本番モデルに差し替える時は、キャラクターごとに model_path_ / anims_ / local_scale_ / ボーン名 を書き換える
CharacterData MakePlaceholderData(CharacterType type, const char* name)
{
    CharacterData data;
    data.type_       = type;
    data.name_       = name;
    data.model_path_ = "data/Game/Models/Player/Player.mv1";
    data.anims_      = {
        {      "idle",        "data/Game/Models/Player/Anims/Idle.mv1", 1, 1.0f}, // 待機
        {      "walk",        "data/Game/Models/Player/Anims/Walk.mv1", 1, 1.0f}, // 歩き
        {     "throw",  "data/Game/Models/Player/Anims/HandsThrow.mv1", 1, 1.0f}, // 投げ
        {"throw_fast",   "data/Game/Models/Player/Anims/ThrowFast.mv1", 1, 1.5f}, // 空中投げ(上半身)
        {   "lift up", "data/Game/Models/Player/Anims/HandsLiftup.mv1", 1, 1.0f}, // 持ち上げ
        { "grab idle",    "data/Game/Models/Player/Anims/GrabIdle.mv1", 1, 1.0f}, // 持って待機
        { "grab walk",    "data/Game/Models/Player/Anims/GrabWalk.mv1", 1, 1.0f}, // 持って歩き
        {      "jump", "data/Game/Models/Player/Anims/Player_Jump.mv1", 1, 1.0f}, // ジャンプ
        { "grab jump", "data/Game/Models/Player/Anims/Player_Jump.mv1", 1, 1.0f}, // 持ってジャンプ
    };
    data.local_scale_ = {0.11f, 0.11f, 0.11f};
    return data;
}

//! @brief 全キャラクターのデータ表を作る
//! @details 性能はまだ全員同じ値(今までの値)にしている。仕様どおりの差をつけるのは ToDo の A9。
//!          仕様(チームで決めた方針)はキャラクターごとのコメントを参照
std::array<CharacterData, static_cast<size_t>(CharacterType::Count)> CreateTable()
{
    std::array<CharacterData, static_cast<size_t>(CharacterType::Count)> table;

    //------------------------------------------------------------------
    // 魔法使い
    //  仕様: 持ち上げ 遅い / 体力 基準より低い / 移動 普通 / スライド 長い
    //        パッシブ 必殺ゲージが溜まるのが早い / 必殺技 前方に広めの竜巻
    //------------------------------------------------------------------
    {
        auto& data    = table[static_cast<size_t>(CharacterType::Wizard)];
        data          = MakePlaceholderData(CharacterType::Wizard, u8"魔法使い");
        data.passive_ = PassiveType::FastGauge;
        data.special_ = SpecialType::Tornado;
    }

    //------------------------------------------------------------------
    // パワー系(表示名は「武闘家」)
    //  仕様: 持ち上げ 早い / 体力 基準より多い / 移動 遅い / スライド 短い
    //        パッシブ あまり吹っ飛ばない / 必殺技 一定時間、周りの移動速度が下がる
    //------------------------------------------------------------------
    {
        auto& data    = table[static_cast<size_t>(CharacterType::Power)];
        data          = MakePlaceholderData(CharacterType::Power, u8"武闘家");
        data.passive_ = PassiveType::HeavyBody;
        data.special_ = SpecialType::SlowField;
    }

    //------------------------------------------------------------------
    // 騎士 (性能の基準)
    //  仕様: 持ち上げ 普通 / 体力 基準 / 移動 やや遅い / スライド 普通
    //        パッシブ ダメージ軽減 / 必殺技 周囲に円形の斬撃
    //------------------------------------------------------------------
    {
        auto& data    = table[static_cast<size_t>(CharacterType::Knight)];
        data          = MakePlaceholderData(CharacterType::Knight, u8"騎士");
        data.passive_ = PassiveType::DamageCut;
        data.special_ = SpecialType::CircleSlash;
    }

    //------------------------------------------------------------------
    // 忍者
    //  仕様: 持ち上げ 普通 / 体力 魔法使いより低い / 移動 早い / スライド 長い
    //        パッシブ 一定確率で死亡回避(きあいのハチマキ) / 必殺技 範囲毒ダメージ(エリア)
    //------------------------------------------------------------------
    {
        auto& data    = table[static_cast<size_t>(CharacterType::Ninja)];
        data          = MakePlaceholderData(CharacterType::Ninja, u8"忍者");
        data.passive_ = PassiveType::Tenacity;
        data.special_ = SpecialType::PoisonArea;
    }

    return table;
}

}    // namespace

const CharacterData& GetCharacterData(CharacterType type)
{
    // 最初に呼ばれた時に1回だけ作る
    static const auto table = CreateTable();

    auto index = static_cast<size_t>(type);
    assert(index < table.size() && "CharacterType::Count などキャラクターではない値が指定されました");
    if(index >= table.size()) {
        index = static_cast<size_t>(CharacterType::Knight);
    }
    return table[index];
}

}    // namespace PoittersPoint
