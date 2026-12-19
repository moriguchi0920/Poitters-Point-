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
        // 以下は tools/AnimMaker で作ったアニメーション(ファイルの中のアニメーション番号は 0)
        {      "down",        "data/Game/Models/Player/Anims/Down.mv1", 0, 1.0f}, // 吹き飛んで仰向けに倒れる
        {     "getup",       "data/Game/Models/Player/Anims/GetUp.mv1", 0, 1.5f}, // 仰向けから起き上がる
        {     "dodge",       "data/Game/Models/Player/Anims/Dodge.mv1", 0, 1.0f}, // 飛び込み回避(0.97秒)
    };
    data.local_scale_ = {0.11f, 0.11f, 0.11f};
    return data;
}

//! @brief 仮モデルを土台に作った試作モデル(tools/ProtoModel で作る)に差し替える
//! @details 試作モデルは .x から作っているため、FBX の骨の初期回転に頼る元のアニメーションでは崩れる。
//!          そのため、骨ごとの行列に焼き直したアニメーション(Player/AnimsBaked、番号は 0)を使う。
//!          骨の名前・大きさは仮モデルと同じなので、手のボーン名やスケールはそのままでよい
void UseProtoModel(CharacterData& data, const char* model_path)
{
    data.model_path_ = model_path;
    data.anims_      = {
        {      "idle",        "data/Game/Models/Player/AnimsBaked/Idle.mv1", 0, 1.0f}, // 待機
        {      "walk",        "data/Game/Models/Player/AnimsBaked/Walk.mv1", 0, 1.0f}, // 歩き
        {     "throw",  "data/Game/Models/Player/AnimsBaked/HandsThrow.mv1", 0, 1.0f}, // 投げ
        {"throw_fast",   "data/Game/Models/Player/AnimsBaked/ThrowFast.mv1", 0, 1.5f}, // 空中投げ(上半身)
        {   "lift up", "data/Game/Models/Player/AnimsBaked/HandsLiftup.mv1", 0, 1.0f}, // 持ち上げ
        { "grab idle",    "data/Game/Models/Player/AnimsBaked/GrabIdle.mv1", 0, 1.0f}, // 持って待機
        { "grab walk",    "data/Game/Models/Player/AnimsBaked/GrabWalk.mv1", 0, 1.0f}, // 持って歩き
        {      "jump", "data/Game/Models/Player/AnimsBaked/Player_Jump.mv1", 0, 1.0f}, // ジャンプ
        { "grab jump", "data/Game/Models/Player/AnimsBaked/Player_Jump.mv1", 0, 1.0f}, // 持ってジャンプ
        // tools/AnimMaker で作ったものは、もともと骨ごとの行列なのでそのまま使える
        {      "down",             "data/Game/Models/Player/Anims/Down.mv1", 0, 1.0f}, // 吹き飛んで仰向けに倒れる
        {     "getup",            "data/Game/Models/Player/Anims/GetUp.mv1", 0, 1.5f}, // 仰向けから起き上がる
        {     "dodge",            "data/Game/Models/Player/Anims/Dodge.mv1", 0, 1.0f}, // 飛び込み回避(0.97秒)
    };
}

//! @brief 全キャラクターのデータ表を作る
//! @details 仕様(チームで決めた方針)はキャラクターごとのコメントを参照。
//!          数値は仮の値。調整は ToDo の A10 で行う(試合中に GUI の各キャラクターの欄でも確認できる)
//!
//!          基準(騎士以外の比較用)
//!           ・移動速度   普通 0.30 / やや遅い 0.27 / 遅い 0.24 / 早い 0.36
//!           ・持ち上げ   普通 1.0倍 / 遅い 1.4倍 / 早い 0.6倍 (時間の倍率なので小さいほど早い)
//!           ・回避の距離 普通 30 / 長い 40 / 短い 22 (歩き1秒で約18進む)
std::array<CharacterData, static_cast<size_t>(CharacterType::Count)> CreateTable()
{
    std::array<CharacterData, static_cast<size_t>(CharacterType::Count)> table;

    //------------------------------------------------------------------
    // 魔法使い
    //  仕様: 持ち上げ 遅い / 体力 基準より低い / 移動 普通 / スライド 長い
    //        パッシブ 必殺ゲージが溜まるのが早い / 必殺技 前方に広めの竜巻
    //------------------------------------------------------------------
    {
        auto& data = table[static_cast<size_t>(CharacterType::Wizard)];
        data       = MakePlaceholderData(CharacterType::Wizard, u8"魔法使い");
        // モデルは試作の魔女(仮モデルを紫にして、とんがり帽子とマントを付けたもの)。本番モデルが届いたら差し替える
        UseProtoModel(data, "data/Game/Models/ProtoWitch/ProtoWitch.mv1");
        data.max_hp_           = 85.0f;
        data.move_speed_       = 0.30f;
        data.lift_time_ratio_  = 1.4f;
        data.dodge_distance_   = 40.0f;
        data.gauge_gain_ratio_ = 1.5f;    // 必殺ゲージが 1.5倍の速さで溜まる
        data.passive_          = PassiveType::FastGauge;
        data.special_          = SpecialType::Tornado;
    }

    //------------------------------------------------------------------
    // パワー系
    //  仕様: 持ち上げ 早い / 体力 基準より多い / 移動 遅い / スライド 短い
    //        パッシブ あまり吹っ飛ばない / 必殺技 一定時間、周りの移動速度が下がる
    //------------------------------------------------------------------
    {
        auto& data = table[static_cast<size_t>(CharacterType::Power)];
        data       = MakePlaceholderData(CharacterType::Power, u8"パワー");
        // モデルは試作の武闘家(仮モデルを赤茶にして、はちまき・帯・リストバンドを付けたもの)。本番モデルが届いたら差し替える
        UseProtoModel(data, "data/Game/Models/ProtoPower/ProtoPower.mv1");
        data.local_scale_     = {0.12f, 0.12f, 0.12f};    // 体力が多く重いキャラクターなので、ほかより 1 割ほど大きく見せる
        data.max_hp_          = 120.0f;
        data.move_speed_      = 0.24f;
        data.lift_time_ratio_ = 0.6f;
        data.dodge_distance_  = 22.0f;
        data.knockback_ratio_ = 0.6f;    // 吹っ飛ぶ強さが 6割
        data.passive_         = PassiveType::HeavyBody;
        data.special_         = SpecialType::SlowField;
    }

    //------------------------------------------------------------------
    // 騎士 (性能の基準)
    //  仕様: 持ち上げ 普通 / 体力 基準 / 移動 やや遅い / スライド 普通
    //        パッシブ ダメージ軽減 / 必殺技 周囲に円形の斬撃
    //------------------------------------------------------------------
    {
        auto& data               = table[static_cast<size_t>(CharacterType::Knight)];
        data                     = MakePlaceholderData(CharacterType::Knight, u8"騎士");
        data.max_hp_             = 100.0f;
        data.move_speed_         = 0.27f;
        data.lift_time_ratio_    = 1.0f;
        data.dodge_distance_     = 30.0f;
        data.damage_taken_ratio_ = 0.8f;    // 受けるダメージが 8割
        data.passive_            = PassiveType::DamageCut;
        data.special_            = SpecialType::CircleSlash;
    }

    //------------------------------------------------------------------
    // 忍者
    //  仕様: 持ち上げ 普通 / 体力 魔法使いより低い / 移動 早い / スライド 長い
    //        パッシブ 一定確率で死亡回避(きあいのハチマキ) / 必殺技 範囲毒ダメージ(エリア)
    //------------------------------------------------------------------
    {
        auto& data = table[static_cast<size_t>(CharacterType::Ninja)];
        data       = MakePlaceholderData(CharacterType::Ninja, u8"忍者");
        // モデルは忍者の本番モデル。骨は Mixamo と同じなので、アニメーション・手のボーン名は仮モデルのものをそのまま使う
        // (高さは仮モデルの約 0.92 倍。スケールは仮モデルと同じにして、少し小柄に見せる)
        data.model_path_      = "data/Game/Models/Ninjya/Ninjya.mv1";
        data.max_hp_          = 75.0f;
        data.move_speed_      = 0.36f;
        data.lift_time_ratio_ = 1.0f;
        data.dodge_distance_  = 40.0f;
        data.tenacity_chance_ = 0.3f;    // 倒れるダメージを 30% の確率で体力 1 で耐える
        data.passive_         = PassiveType::Tenacity;
        data.special_         = SpecialType::PoisonArea;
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
