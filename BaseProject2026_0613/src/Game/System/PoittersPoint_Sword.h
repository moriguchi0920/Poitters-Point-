#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_Sword.h
//! @brief  手に持たせる剣を三角形で描く(モデルのファイルを使わない)
//! @details 形: 柄頭・柄・つば・刃(しのぎのある菱形の断面で、先がとがる)。面ごとに光の向きで明るさを変える。
//!          刃には、溜めた力に合わせて光る溝と、外側の光(加算)を重ねる。
//!          剣の向きは SwordFrame で渡す(手のボーンの行列から MakeFrameFromHand で作れる)
//!          長さはゲームの単位(キャラクターの身長が約 20)
//---------------------------------------------------------------------------
#include <System/Scene.h>

namespace PoittersPoint::Sword {

//! @brief 剣の置き場所と向き
struct SwordFrame
{
    float3 grip  = {0.0f, 0.0f, 0.0f};    //!< 握る所(つばの手前。刃はここから blade の向きへ伸びる)
    float3 blade = {0.0f, 0.0f, 1.0f};    //!< 刃の向き(単位ベクトル)
    float3 edge  = {1.0f, 0.0f, 0.0f};    //!< 刃の幅の向き(つばが伸びる向き。blade と直交する単位ベクトル)
};

//! @brief 剣の形と色
struct SwordStyle
{
    float  blade_length = 11.0f;                    //!< 刃の長さ(つばから先まで)
    float  blade_width  = 1.15f;                    //!< 刃の根元の幅
    float  guard_width  = 3.6f;                     //!< つばの幅
    float  grip_length  = 2.3f;                     //!< 柄の長さ
    float3 steel        = {0.86f, 0.89f, 0.95f};    //!< 刃の色
    float3 gold         = {1.0f, 0.76f, 0.30f};     //!< つば・柄頭の色(光の色にも使う)
    float3 leather      = {0.32f, 0.12f, 0.08f};    //!< 柄の色
};

//! @brief 手のボーンの行列から剣の向きを作る(Mixamo の右手: X が親指側、Y が指先、-Z が手のひら)
//! @param hand        ボーンの行列(モデルの拡大が入っていてよい)
//! @param palm_offset 手首から握る所までの距離(指先の向き)
SwordFrame MakeFrameFromHand(const matrix& hand, float palm_offset = 0.75f);

//! @brief 剣を描く
//! @param reveal 現れ具合 0〜1(0 で見えない。刃が根元から伸び、白く光りながら形になる)
//! @param power  光の強さ 0〜1(刃の溝と外側の光)
void Draw(const SwordFrame& frame, const SwordStyle& style, float reveal, float power);

//! @brief 刃の根元と先の位置(軌跡を残す時に使う)
void GetBladeEnds(const SwordFrame& frame, const SwordStyle& style, float reveal, float3& root, float3& tip);

}    // namespace PoittersPoint::Sword
