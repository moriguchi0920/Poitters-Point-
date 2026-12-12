//---------------------------------------------------------------------------
//! @file   PoittersPoint_UITheme.cpp
//! @brief  画面の見た目(色・背景・魔法陣・帯・枠)
//---------------------------------------------------------------------------
#include "PoittersPoint_UITheme.h"
#include "PoittersPoint_UI.h"

#include <cmath>

namespace PoittersPoint::UI {

//---------------------------------------------------------------------------
// 背景
//---------------------------------------------------------------------------
void DrawBackground(int image, float time, float shake_x, float shake_y, int dark)
{
    // 画面より大きめに描き、ゆっくり動かす(端が見えないように、揺れの分も余裕を持たせる)
    int image_w = 1;
    int image_h = 1;
    GetGraphSize(image, &image_w, &image_h);

    const float w = 1280.0f * (1.10f + 0.03f * sinf(time * 0.25f));
    const float h = w * static_cast<float>(image_h) / static_cast<float>(image_w);
    const float x = (1280.0f - w) * 0.5f + sinf(time * 0.18f) * 18.0f + shake_x;
    const float y = (720.0f - h) * 0.18f + shake_y;    // 上の方(城)が見えるように寄せる
    DrawExtendGraphF(X(x), Y(y), X(x + w), Y(y + h), image, TRUE);

    // 手前の文字が目立つように、夜のような色を重ねて暗くする
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, dark);
    DrawBoxAA(0.0f, 0.0f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H), GetColor(30, 15, 70), TRUE);

    // 下から昇る光の粒(位置は番号と時間から決めるので、覚えておく物は無い)
    for(int i = 0; i < 46; ++i) {
        const float        n     = static_cast<float>(i);
        const float        speed = 26.0f + fmodf(n * 17.3f, 38.0f);
        const float        py    = 740.0f - fmodf(time * speed + n * 97.0f, 780.0f);
        const float        px    = fmodf(n * 211.7f, 1280.0f) + sinf(time * 0.9f + n) * 22.0f;
        const float        size  = 1.5f + fmodf(n * 1.3f, 3.0f);
        const float        blink = 0.55f + 0.45f * sinf(time * 2.6f + n * 1.7f);
        const unsigned int color = i % 3 == 0 ? GetColor(140, 200, 255) : GetColor(255, 215, 120);

        SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(190.0f * blink));
        DrawCircleAA(X(px), Y(py), Size(size), 12, color, TRUE);
    }
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

//---------------------------------------------------------------------------
// 魔法陣
//---------------------------------------------------------------------------
void DrawMagicCircle(float x, float y, float radius, float time, float alpha)
{
    const float        cx     = X(x);
    const float        cy     = Y(y);
    const float        r      = Size(radius);
    const float        line   = Size(3.0f);
    const unsigned int blue   = Theme::Blue();
    const unsigned int purple = Theme::Purple();

    // 中心から見た「半径と角度」2点を結ぶ線
    auto draw = [&](float r1, float a1, float r2, float a2, unsigned int color) {
        DrawLineAA(cx + cosf(a1) * r1, cy + sinf(a1) * r1, cx + cosf(a2) * r2, cy + sinf(a2) * r2, color, line);
    };

    SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(255.0f * alpha));

    DrawCircleAA(cx, cy, r, 96, blue, FALSE, line);
    DrawCircleAA(cx, cy, r * 0.93f, 96, blue, FALSE, line);
    DrawCircleAA(cx, cy, r * 0.62f, 96, purple, FALSE, line);

    // 外側の目盛り
    for(int i = 0; i < 36; ++i) {
        const float angle = DX_TWO_PI_F * static_cast<float>(i) / 36.0f + time * 0.15f;
        draw(r * 0.93f, angle, r * (i % 3 == 0 ? 0.84f : 0.89f), angle, blue);
    }
    // 六芒星(三角形2つ)。内側と外側を逆向きに回す
    const float step = DX_TWO_PI_F / 6.0f;
    for(int i = 0; i < 6; ++i) {
        const float outside = step * static_cast<float>(i) - time * 0.25f;
        const float inside  = step * static_cast<float>(i) + time * 0.4f;
        draw(r * 0.93f, outside, r * 0.93f, outside + step * 2.0f, purple);
        draw(r * 0.62f, inside, r * 0.62f, inside + step * 2.0f, blue);
    }
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

//---------------------------------------------------------------------------
// 帯
//---------------------------------------------------------------------------
void DrawRibbon(float x, float y, float half_w, float half_h, float open)
{
    if(open <= 0.0f)
        return;

    half_w           *= open;
    const float tail  = 62.0f * open;

    auto quad = [](float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, unsigned int color) {
        DrawQuadrangleAA(X(x1), Y(y1), X(x2), Y(y2), X(x3), Y(y3), X(x4), Y(y4), color, TRUE);
    };

    // 両端(後ろ側。先を切れ込みの形にする)
    for(float side : {-1.0f, 1.0f}) {
        const float in   = x + side * (half_w - 18.0f * open);
        const float out  = x + side * (half_w + tail);
        const float cut  = x + side * (half_w + tail - 24.0f * open);
        const float top  = y - half_h + 14.0f;
        const float mid  = y + 14.0f;
        const float down = y + half_h + 14.0f;
        quad(in, top, out, top, cut, mid, in, mid, Theme::RedDark());
        quad(in, mid, cut, mid, out, down, in, down, Theme::RedDark());
    }

    // 本体
    quad(x - half_w, y - half_h, x + half_w, y - half_h, x + half_w, y + half_h, x - half_w, y + half_h, Theme::Red());
    for(float side : {-1.0f, 1.0f}) {
        const float line_y = Y(y + side * (half_h - 7.0f));
        DrawLineAA(X(x - half_w), line_y, X(x + half_w), line_y, Theme::Gold(), Size(2.5f));
    }
}

//---------------------------------------------------------------------------
// 枠・ボタン
//---------------------------------------------------------------------------
void DrawPanel(float x, float y, float w, float h)
{
    // 影
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 120);
    DrawRoundBox(x + 8.0f, y + 12.0f, w, h, 18.0f, GetColor(0, 0, 0));
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

    DrawRoundBox(x, y, w, h, 18.0f, Theme::Panel());
    DrawRoundBox(x, y, w, h, 18.0f, Theme::Gold(), 4.0f);
    DrawRoundBox(x + 11.0f, y + 11.0f, w - 22.0f, h - 22.0f, 10.0f, Theme::GoldDark(), 2.0f);

    // 左右の飾り
    for(float side_x : {x, x + w}) {
        DrawDiamond(side_x, y + h * 0.5f, 17.0f, Theme::Gold());
        DrawDiamond(side_x, y + h * 0.5f, 10.0f, Theme::Red());
    }
}

void DrawButton(float x, float y, float w, float h, bool selected)
{
    DrawRoundBox(x, y, w, h, 14.0f, selected ? Theme::Red() : Theme::Panel());
    DrawRoundBox(x, y, w, h, 14.0f, selected ? Theme::Gold() : Theme::GoldDark(), 3.0f);
}

void DrawDiamond(float x, float y, float size, unsigned int color)
{
    const float cx = X(x);
    const float cy = Y(y);
    const float r  = Size(size);
    DrawQuadrangleAA(cx, cy - r, cx + r, cy, cx, cy + r, cx - r, cy, color, TRUE);
}

}    // namespace PoittersPoint::UI
