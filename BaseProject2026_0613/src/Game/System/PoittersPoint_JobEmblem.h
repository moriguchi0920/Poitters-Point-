#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_JobEmblem.h
//! @brief  職業を表す絵(魔法使い・騎士・武闘家・忍者)
//! @details 画像を使わず図形だけで描く。タイトルのロゴの後ろと、ローディングで使う。
//!          どの職業を出すかは PickRandomJob() で決める。
//!          位置と大きさは全て 1280x720 を基準に書く。
//---------------------------------------------------------------------------

namespace PoittersPoint::UI {

//! @brief 絵にする職業
enum class Job
{
    Wizard,     //!< 魔法使い(魔法陣)
    Knight,     //!< 騎士(盾と交差した剣)
    Fighter,    //!< 武闘家(拳)
    Ninja,      //!< 忍者(月と手裏剣)

    Count,
};

//! @brief 職業をランダムに1つ選ぶ (直前に選んだ職業は出ない)
Job PickRandomJob();

//! @brief 職業を表す色
unsigned int GetJobColor(Job job);

//! @brief 職業の大きな絵を描く (ロゴやゲージの後ろに置く)
//! @param x,y    中心
//! @param radius 大きさの目安(魔法陣なら半径)
//! @param time   表示してからの時間(秒)
//! @param appear 現れ具合(0.0 で見えない、1.0 で全部見える)
//! @param power  技の勢い(0.0 でふだん、1.0 で技が当たった瞬間。少し負にすると溜めの動き)
void DrawJob(Job job, float x, float y, float radius, float time, float appear = 1.0f, float power = 0.0f);

//! @brief 手裏剣を描く
//! @param size  中心から刃先までの長さ
//! @param angle 回転(ラジアン)
void DrawShuriken(float x, float y, float size, float angle);

}    // namespace PoittersPoint::UI
