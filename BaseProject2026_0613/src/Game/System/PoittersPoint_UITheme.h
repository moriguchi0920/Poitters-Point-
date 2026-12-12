#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_UITheme.h
//! @brief  画面の見た目(色・背景・魔法陣・帯・枠)
//! @details タイトル・ローディング・オプションの見た目をそろえるための部品。
//!          色を変えたい時は、ここの色を書き換えれば全部の画面に反映される。
//!          位置と大きさは全て 1280x720 を基準に書く。
//---------------------------------------------------------------------------

namespace PoittersPoint::UI {

//! @brief 色
namespace Theme {
inline unsigned int Gold()
{
    return GetColor(255, 205, 90);    // 枠・選んでいる物
}
inline unsigned int GoldDark()
{
    return GetColor(140, 100, 50);    // 選んでいない物の枠
}
inline unsigned int Red()
{
    return GetColor(190, 24, 56);    // 帯・選んでいるボタン
}
inline unsigned int RedDark()
{
    return GetColor(110, 12, 34);
}
inline unsigned int Panel()
{
    return GetColor(32, 22, 64);    // 枠の中(夜の紫)
}
inline unsigned int PanelLight()
{
    return GetColor(64, 46, 112);    // 枠の中で目立たせる所
}
inline unsigned int Groove()
{
    return GetColor(14, 8, 32);    // ゲージの溝
}
inline unsigned int Text()
{
    return GetColor(255, 245, 220);
}
inline unsigned int Blue()
{
    return GetColor(90, 190, 255);    // 魔法陣
}
inline unsigned int Purple()
{
    return GetColor(190, 120, 255);    // 魔法陣
}
}    // namespace Theme

//! @brief 街の背景と、昇っていく光の粒を描く
//! @param image   背景の画像
//! @param time    表示してからの時間(秒)
//! @param shake_x 画面の揺れ
//! @param shake_y 画面の揺れ
//! @param dark    暗くする強さ(0〜255)
void DrawBackground(int image, float time, float shake_x, float shake_y, int dark);

//! @brief 回る魔法陣を描く
//! @param x,y    中心
//! @param radius 半径
//! @param time   表示してからの時間(秒)
//! @param alpha  明るさ(0.0〜1.0)
void DrawMagicCircle(float x, float y, float radius, float time, float alpha);

//! @brief 赤い帯を描く(文字は描かない)
//! @param x,y    中心
//! @param half_w 本体の幅の半分
//! @param half_h 高さの半分
//! @param open   開き具合(0.0 で閉じている、1.0 で開ききっている)
void DrawRibbon(float x, float y, float half_w, float half_h, float open = 1.0f);

//! @brief 金色の枠が付いた板を描く
void DrawPanel(float x, float y, float w, float h);

//! @brief ボタンの板を描く(文字は描かない)
void DrawButton(float x, float y, float w, float h, bool selected);

//! @brief ひし形を描く
void DrawDiamond(float x, float y, float size, unsigned int color);

}    // namespace PoittersPoint::UI
