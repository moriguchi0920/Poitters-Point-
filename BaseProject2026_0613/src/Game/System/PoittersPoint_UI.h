#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_UI.h
//! @brief  画面表示(タイトル・オプション・ローディング)で共通に使う処理
//! @details 位置と大きさは全て 1280x720 を基準に書く。画面のピクセルへの変換はこの中で行う
//---------------------------------------------------------------------------
#include <algorithm>
#include <cstring>

namespace PoittersPoint::UI {

//! @brief 1280x720 基準の値を画面のピクセルに変換する
inline float X(float v)
{
    return v * (WINDOW_W / 1280.0f);
}
inline float Y(float v)
{
    return v * (WINDOW_H / 720.0f);
}

//! @brief フォントの大きさなど、縦横の比率を変えたくない物の変換
inline float Size(float v)
{
    return v * std::min(WINDOW_W / 1280.0f, WINDOW_H / 720.0f);
}

//! @brief 角の丸い四角形を描く
//! @param line 枠線の太さ(0 で塗りつぶし)
inline void DrawRoundBox(float x, float y, float w, float h, float round, unsigned int color, float line = 0.0f)
{
    const float r = Size(round);
    if(line > 0.0f) {
        DrawRoundRectAA(X(x), Y(y), X(x + w), Y(y + h), r, r, 16, color, FALSE, Size(line));
    }
    else {
        DrawRoundRectAA(X(x), Y(y), X(x + w), Y(y + h), r, r, 16, color, TRUE);
    }
}

//! @brief 上下の中心を合わせて文字を描く
//! @param align 横の位置合わせ(0.0f で x が左端、0.5f で中央、1.0f で右端)
//! @param font  CreateUtf8Font() で作ったフォント(文字列は u8"..." で書く)
inline void DrawLabel(float x, float y, const char* text, unsigned int color, int font, float align = 0.0f)
{
    const float w = static_cast<float>(GetDrawStringWidthToHandle(text, static_cast<int>(strlen(text)), font));
    const float h = static_cast<float>(GetFontSizeToHandle(font));
    DrawStringFToHandle(X(x) - w * align, Y(y) - h * 0.5f, text, color, font);
}

//! @brief マウスカーソルが四角形の中にあるか
//! @note  デバッグ用の画面(ImGui)の上にある時は反応しない
inline bool IsMouseIn(float x, float y, float w, float h)
{
    if(ImGui::GetIO().WantCaptureMouse)
        return false;

    const float mx = static_cast<float>(GetMouseX());
    const float my = static_cast<float>(GetMouseY());
    return X(x) <= mx && mx < X(x + w) && Y(y) <= my && my < Y(y + h);
}

}    // namespace PoittersPoint::UI
