//---------------------------------------------------------------------------
//! @file   TsubuFx.h
//! @brief  TsubuNova(ブラウザのエフェクトエディタ、MIT)で作ったエフェクトを再生する(BaseProject 用)
//! @details TsubuNovaTool の kit/make_kit.cmd が作る src/TsubuNova/ と data/TsubuNova/ をプロジェクトにコピーして使う。
//!          再生は TsubuNova の UE 用ランタイム(TsubuNovaCore.h など)をそのまま使い、毎フレーム CPU で
//!          四角の頂点を作って data/TsubuNova/Shader/vs_tsubunova・ps_tsubunova で描く。
//!          体積の焼き込み(Volume<i>.bytes)と、horizon の層の画面の歪みにも対応する。
//!
//!          使い方(詳しくは TsubuNovaTool の kit/README.md):
//!            シーンの Init で  TsubuFx::Preload();          // 最初に出した時に止まらないよう
//!            その場に出す(火花・着弾・マズルフラッシュ。終われば消える)
//!              TsubuFx::PlayRadius(TsubuFx::Clip::AstralBloom, pos, 0.5f, normal);     // 半径 0.5m、normal の向きへ
//!            動くものに付ける(弾など。動かす・消すのは自分で)
//!              u32 h = TsubuFx::PlayRadius(TsubuFx::Clip::AstralBloom, pos, 0.2f, dir);
//!              毎フレーム TsubuFx::Move(h, pos, dir);   消す時 TsubuFx::Stop(h);
//!            Object に付ける(Object を動かすとついて来る。エディタで Position を動かしても動く)
//!              obj->AddComponent<ComponentTsubuFx>("AstralBloom");                    // ComponentTsubuFx.h
//!
//!          向き: エフェクトの Z(TsubuNova の上)を axis へ向ける。火花・弾なら飛ぶ向き、地面なら法線。
//!          大きさ: PlayRadius はエフェクトの広がり(全体の半径)を radius(ワールドの長さ)にする。
//!                  Play はエフェクトの cm に scale を掛ける(既定 0.01 = TsubuNova の 1cm を 0.01 = 1cm にする)。
//---------------------------------------------------------------------------
#pragma once

#include <System/Scene.h>
#include <memory>
#include <string_view>
#include <vector>

#include "TsubuNovaNames.h"    // TsubuNova::ClipId(make_kit.cmd に渡したエフェクトの名前)

namespace TsubuNovaDx {
class Builder;
class VolumeCache;
}    // namespace TsubuNovaDx

namespace TsubuFx {

using Clip = TsubuNova::ClipId;    //!< TsubuFx::Clip::名前 で書ける

//! @brief cm(TsubuNova)→ ワールドの倍率の既定(BaseProject は 1 = 1m)
inline constexpr f32 kDefaultScale = 0.01f;

//! @brief 向き(axis の周りの回り方)を毎回でたらめにする時に roll へ渡す値
inline constexpr f32 kRandomRoll = -1.0f;

//! @brief シェーダーを読み、エフェクトの広がりを測っておく。シーンの Init で呼ぶ
void Preload();

//! @brief エフェクトの番号を名前から探す(無ければ -1)
int Find(std::string_view name);

//! @brief エフェクトの数
int Count();

//! @brief エフェクトの名前
const char* Name(int clip);

//! @brief エフェクトの広がり(全体の半径、cm)。PlayRadius が使う
f32 RadiusCm(int clip);

//! @brief エフェクトの長さ(秒)と、ループするか
f32  Duration(int clip);
bool IsLoop(int clip);

//---------------------------------------------------------------------------
//! @name 出す
//! @return 動かす・止める時の番号(0 = 出せなかった)。ループしないエフェクトは終われば消える(番号は使えなくなる)
//!         ループするエフェクトは Stop を呼ぶまで出続ける
//---------------------------------------------------------------------------
//@{

//! @brief 半径 radius(ワールドの長さ)の大きさで出す。ゲームではこれを使うとよい
//! @param axis エフェクトの Z(上)を向ける向き(長さは何でもよい)
//! @param roll axis の周りに回す角度(ラジアン)。kRandomRoll なら毎回でたらめ
u32 PlayRadius(int clip, const float3& pos, f32 radius, const float3& axis = float3(0.0f, 1.0f, 0.0f), f32 roll = kRandomRoll);
u32 PlayRadius(Clip clip, const float3& pos, f32 radius, const float3& axis = float3(0.0f, 1.0f, 0.0f), f32 roll = kRandomRoll);
u32 PlayRadius(std::string_view name, const float3& pos, f32 radius, const float3& axis = float3(0.0f, 1.0f, 0.0f), f32 roll = kRandomRoll);

//! @brief エフェクトの cm に scale を掛けた大きさで出す(エディタで作った大きさのまま出す時)
u32 Play(int clip, const float3& pos, const float3& axis = float3(0.0f, 1.0f, 0.0f), f32 scale = kDefaultScale, f32 roll = 0.0f);
u32 Play(Clip clip, const float3& pos, const float3& axis = float3(0.0f, 1.0f, 0.0f), f32 scale = kDefaultScale, f32 roll = 0.0f);
u32 Play(std::string_view name, const float3& pos, const float3& axis = float3(0.0f, 1.0f, 0.0f), f32 scale = kDefaultScale, f32 roll = 0.0f);

//! @brief 行列(Object の GetWorldMatrix など)の場所・向き・大きさで出す
//! 行列の Y(上)がエフェクトの Z(上)、行列の Z(前)がエフェクトの X(前)。行の長さ(Scale)も scale に掛かる
u32 PlayMatrix(int clip, const matrix& world, f32 scale = kDefaultScale);

//@}

//---------------------------------------------------------------------------
//! @name 出ているものを操作する(番号が 0 や終わったものなら何もしない)
//---------------------------------------------------------------------------
//@{

//! @brief 動かす。axis に Z(上)を向ける(axis の周りの回り方は今のまま近いものにする)
void Move(u32 handle, const float3& pos, const float3& axis);

//! @brief 動かす(向きは変えない)
void Move(u32 handle, const float3& pos);

//! @brief 行列の場所・向き・大きさにする(ComponentTsubuFx が毎フレーム呼ぶ)
void SetMatrix(u32 handle, const matrix& world, f32 scale = kDefaultScale);

//! @brief 再生の速さ(1 = そのまま、0 = 止める)
void SetSpeed(u32 handle, f32 speed);

//! @brief 見せる・隠す(隠しても時間は進む)
void SetVisible(u32 handle, bool visible);

//! @brief 最初から出し直す
void Restart(u32 handle);

//! @brief 消す
void Stop(u32 handle);

//! @brief 全部消す
void StopAll();

//! @brief まだ出ているか
bool IsPlaying(u32 handle);

//! @brief 出てからの時間(秒。ループするものは 1 周で 0 に戻る)
f32 Time(u32 handle);

//@}

//! @brief 体積の焼き込みを使うか(false にすると煙を生の粒で描く。見比べる用。既定 true)
void SetUseVolume(bool use);

//! @brief 画面の歪みを出すか(既定 true)
void SetUseDistortion(bool use);

//! @brief 出すたびに粒の散り方を変えるか(既定 true。false ならエディタで見たのと毎回同じ形)
void SetVariation(bool use);

//! @brief 出ている数
int ActiveCount();

}    // namespace TsubuFx

USING_PTR(TsubuFxObject);

//! @brief TsubuFx のエフェクトを持って描くオブジェクト(TsubuFx::Play か Preload が最初に呼ばれた時に 1 つだけ作る。シーンと一緒に消える)
//! 直接触らなくてよい
class TsubuFxObject : public Object
{
public:
    BP_OBJECT_DECL(TsubuFxObject, u8"TsubuFxObject");

    TsubuFxObject();
    ~TsubuFxObject() override;

    bool Init() override;
    void Update() override;
    void LateDraw() override;
    void Exit() override;

    //! @brief 出ている 1 つのエフェクト
    struct Instance
    {
        u32                                       id   = 0;
        int                                       clip = 0;
        float3                                    pos;            //!< 置いた所
        float3                                    ax, ay, az;     //!< TsubuNova の X・Y・Z がワールドで向く向き(長さ 1)
        float3                                    scale{1.0f};    //!< cm → ワールドの倍率(TsubuNova の X・Y・Z ごと)
        f32                                       time    = 0.0f;
        f32                                       speed   = 1.0f;
        bool                                      visible = true;
        std::unique_ptr<TsubuNovaDx::Builder>     builder;    //!< 岩・煙の層の状態
        std::unique_ptr<TsubuNovaDx::VolumeCache> volume;     //!< 体積の焼き込み(体積の層を持つエフェクトだけ)
    };

    std::vector<Instance> instances_;
    u32                   next_id_ = 1;
};
