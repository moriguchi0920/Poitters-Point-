//---------------------------------------------------------------------------
//! @file   PoittersPoint_Vfx.h
//! @brief  ゲームで使うエフェクト(Effekseer)を名前で再生する
//! @details エフェクトのファイルは data/Game/Effects/ に置く。
//!          作り方(Python のレシピから Effekseer 1.8 のファイルを作る)は tools/EffekseerVfx/README.md を参照
//---------------------------------------------------------------------------
#pragma once
#include <System/Scene.h>

namespace PoittersPoint::Vfx {

//! @brief エフェクトの種類
enum class Id
{
    HitRock,       //!< 岩・軽い物が当たった(当たった場所)
    HitLog,        //!< 丸太など重い物が当たった(当たった場所)
    SlimeBurst,    //!< スライムの爆発(地面)
    LandDust,      //!< 吹き飛ばされて地面に落ちた(地面)
    DodgeDust,     //!< 回避の踏み切り(地面。向きは飛び込む方向)
    Recover,       //!< 起き上がった・無敵の始まり(足元)
    Eliminated,    //!< 脱落(地面)
    GaugeFull,     //!< 必殺ゲージ満タンのオーラ(足元。ループ)
    Endure,        //!< 忍者のパッシブ「きあいのハチマキ」で耐えた(体の中心)
    Guard,         //!< 騎士のパッシブでダメージを減らした(体の中心。向きは攻撃が来た方向)

    Count,
};

//! @brief エフェクト(1メートル)をゲームの大きさに合わせる倍率
//! @details エフェクトは身長 1.8m のキャラクターを基準に作っている。ゲームのキャラクターは身長 約22
constexpr float WORLD_SCALE = 11.0f;

//! @brief エフェクトを1回再生する(終わると自動で消える)
//! @param id      エフェクトの種類
//! @param pos     再生する位置
//! @param yaw     Y軸の回転(度。エフェクトの +Z をどちらへ向けるか)
//! @param scale   大きさの倍率(1 で基準の大きさ)
//! @return 再生しているオブジェクト(読み込みに失敗した時は nullptr)
ObjectPtr Play(Id id, const float3& pos, float yaw = 0.0f, float scale = 1.0f);

//! @brief エフェクトをループ再生する(Stop か Release するまで続く)
//! @details 位置を動かす時は戻り値の SetTranslate を呼ぶ
//! @param color 掛ける色(0〜255。白で元の色)
ObjectPtr PlayLoop(Id id, const float3& pos, const int4& color = {255, 255, 255, 255}, float scale = 1.0f);

//! @brief 再生中のエフェクトに色を掛ける
void SetColor(const ObjectPtr& effect, const int4& color);

//! @brief エフェクトを止めて消す
void Stop(const ObjectPtr& effect);

//! @brief 向きのベクトル(XZ)から yaw(度)を求める(エフェクトの +Z をその向きへ向ける)
float YawFromDirection(const float3& dir);

//! @brief 試合の最初に全部読み込んでおく(初めて再生した時に止まらないように)
void Preload();

}    // namespace PoittersPoint::Vfx
