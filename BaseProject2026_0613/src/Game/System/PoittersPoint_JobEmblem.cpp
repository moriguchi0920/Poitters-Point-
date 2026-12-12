//---------------------------------------------------------------------------
//! @file   PoittersPoint_JobEmblem.cpp
//! @brief  職業を表す絵(魔法使い・騎士・武闘家・忍者)
//---------------------------------------------------------------------------
#include "PoittersPoint_JobEmblem.h"
#include "PoittersPoint_UI.h"
#include "PoittersPoint_UITheme.h"

#include <algorithm>
#include <cmath>

namespace PoittersPoint::UI {

namespace {
//! 縁取りの色
unsigned int ColorEdge()
{
    return GetColor(22, 14, 44);
}

//! @brief 回転・拡大した座標で図形を描く
class Pen
{
public:
    //! @param scale 1.0 を何ピクセル(1280x720 基準)にするか
    //! @param angle 回転(ラジアン)
    Pen(float x, float y, float scale, float angle)
        : x_(UI::X(x))
        , y_(UI::Y(y))
        , cos_(cosf(angle) * Size(scale))
        , sin_(sinf(angle) * Size(scale))
    {
    }

    void Quad(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, unsigned int color) const
    {
        DrawQuadrangleAA(px(x1, y1), py(x1, y1), px(x2, y2), py(x2, y2), px(x3, y3), py(x3, y3), px(x4, y4), py(x4, y4), color, TRUE);
    }
    void Triangle(float x1, float y1, float x2, float y2, float x3, float y3, unsigned int color) const
    {
        DrawTriangleAA(px(x1, y1), py(x1, y1), px(x2, y2), py(x2, y2), px(x3, y3), py(x3, y3), color, TRUE);
    }
    void Circle(float x, float y, float radius, unsigned int color) const
    {
        DrawCircleAA(px(x, y), py(x, y), radius * sqrtf(cos_ * cos_ + sin_ * sin_), 32, color, TRUE);
    }

private:
    float px(float x, float y) const { return x_ + x * cos_ - y * sin_; }
    float py(float x, float y) const { return y_ + x * sin_ + y * cos_; }

    float x_, y_;
    float cos_, sin_;
};

//---------------------------------------------------------------------------
// 騎士
//---------------------------------------------------------------------------
//! @brief 剣を描く
//! @param x,y    剣の中心
//! @param length 柄から刃先までの長さ
//! @param angle  刃先の向き(ラジアン。0 で右、-π/2 で上)
void DrawSword(float x, float y, float length, float angle)
{
    // 横向きの剣(左端が柄 -0.5、右端が刃先 0.5)を、angle だけ回して描く
    const Pen          pen(x, y, length, angle);
    const unsigned int edge = ColorEdge();

    // 刃(縁 → 明るい面 → 暗い面)
    pen.Quad(-0.28f, -0.042f, 0.40f, -0.042f, 0.40f, 0.042f, -0.28f, 0.042f, edge);
    pen.Triangle(0.40f, -0.042f, 0.52f, 0.0f, 0.40f, 0.042f, edge);
    pen.Quad(-0.28f, -0.032f, 0.40f, -0.032f, 0.50f, 0.0f, -0.28f, 0.0f, GetColor(196, 206, 232));
    pen.Quad(-0.28f, 0.0f, 0.50f, 0.0f, 0.40f, 0.032f, -0.28f, 0.032f, GetColor(112, 126, 166));

    // 握り
    pen.Quad(-0.46f, -0.024f, -0.28f, -0.024f, -0.28f, 0.024f, -0.46f, 0.024f, edge);
    pen.Quad(-0.46f, -0.015f, -0.28f, -0.015f, -0.28f, 0.015f, -0.46f, 0.015f, GetColor(120, 40, 48));

    // つば
    pen.Quad(-0.315f, -0.115f, -0.255f, -0.125f, -0.255f, 0.125f, -0.315f, 0.115f, edge);
    pen.Quad(-0.305f, -0.104f, -0.265f, -0.112f, -0.265f, 0.112f, -0.305f, 0.104f, Theme::Gold());

    // 柄の先
    pen.Circle(-0.47f, 0.0f, 0.040f, edge);
    pen.Circle(-0.47f, 0.0f, 0.031f, Theme::Gold());
    pen.Circle(-0.47f, 0.0f, 0.016f, Theme::Red());
}

//! @brief 盾を描く
//! @param size 高さの半分
void DrawShield(float x, float y, float size)
{
    // 外側から、縁 → 金の枠 → 青い面の順に、少しずつ小さく重ねる
    auto draw = [&](float scale, unsigned int left, unsigned int right) {
        const Pen pen(x, y, size * scale, 0.0f);
        for(float side : {-1.0f, 1.0f}) {
            const unsigned int color = side < 0.0f ? left : right;
            pen.Quad(0.0f, -0.82f, side * 0.78f, -0.70f, side * 0.78f, 0.10f, 0.0f, 0.10f, color);
            pen.Quad(0.0f, 0.10f, side * 0.78f, 0.10f, side * 0.48f, 0.62f, 0.0f, 0.95f, color);
        }
    };
    draw(1.14f, ColorEdge(), ColorEdge());
    draw(1.0f, Theme::Gold(), GetColor(205, 150, 55));
    draw(0.86f, GetColor(62, 104, 206), GetColor(36, 62, 146));
    draw(0.62f, GetColor(84, 130, 228), GetColor(50, 82, 176));
}

//---------------------------------------------------------------------------
// 武闘家
//---------------------------------------------------------------------------
//! @brief 上に突き上げた拳を描く
//! @param size 高さの半分
void DrawFist(float x, float y, float size)
{
    const unsigned int edge = ColorEdge();
    const float        line = 0.07f;    // 縁の太さ

    // 大きさ 1.0 を基準にした角丸の四角形を、縁を付けて描く
    auto box = [&](float left, float top, float w, float h, float round, unsigned int color) {
        DrawRoundBox(x + (left - line) * size, y + (top - line) * size, (w + line * 2.0f) * size, (h + line * 2.0f) * size, (round + line) * size, edge);
        DrawRoundBox(x + left * size, y + top * size, w * size, h * size, round * size, color);
    };

    // 手首(赤い布に金の線)
    box(-0.42f, 0.40f, 0.84f, 0.58f, 0.08f, Theme::Red());
    DrawRoundBox(x - 0.42f * size, y + 0.74f * size, 0.84f * size, 0.09f * size, 0.0f, Theme::Gold());

    // 手の甲
    box(-0.62f, -0.50f, 1.24f, 1.02f, 0.22f, GetColor(170, 104, 70));

    // 指4本(外側ほど少し下げて、丸みを出す)
    for(int i = 0; i < 4; ++i) {
        const float left = -0.70f + 0.35f * static_cast<float>(i);
        const float top  = (i == 0 || i == 3) ? -0.72f : -0.80f;
        box(left, top, 0.35f, 0.80f, 0.15f, GetColor(216, 150, 106));
        DrawRoundBox(x + (left + 0.08f) * size, y + (top + 0.08f) * size, 0.19f * size, 0.13f * size, 0.06f * size, GetColor(240, 188, 146));
    }

    // 親指
    box(-0.66f, 0.06f, 0.98f, 0.30f, 0.15f, GetColor(200, 132, 90));
}

//! @brief ギザギザの衝撃の形を描く
//! @param radius とがった所までの長さ
void DrawBurst(float x, float y, float radius, float angle, unsigned int color)
{
    constexpr int POINTS = 14;
    const Pen     pen(x, y, radius, angle);
    const float   step = DX_TWO_PI_F / static_cast<float>(POINTS);
    for(int i = 0; i < POINTS; ++i) {
        // とがった所は、長い物と短い物を交互に並べる
        const float a   = step * static_cast<float>(i);
        const float tip = i % 2 == 0 ? 1.0f : 0.84f;
        const float l   = a - step * 0.5f;
        const float r   = a + step * 0.5f;
        pen.Quad(0.0f, 0.0f, cosf(l) * 0.66f, sinf(l) * 0.66f, cosf(a) * tip, sinf(a) * tip, cosf(r) * 0.66f, sinf(r) * 0.66f, color);
    }
}
}    // namespace

//---------------------------------------------------------------------------
// 忍者
//---------------------------------------------------------------------------
void DrawShuriken(float x, float y, float size, float angle)
{
    const float WAIST = 0.23f;    // 刃と刃の間のくびれ

    for(int i = 0; i < 4; ++i) {
        const Pen pen(x, y, size, angle + DX_PI_F * 0.5f * static_cast<float>(i));
        pen.Quad(0.0f, 0.0f, WAIST + 0.05f, -WAIST - 0.09f, 1.16f, 0.0f, WAIST + 0.05f, WAIST + 0.09f, ColorEdge());
    }
    for(int i = 0; i < 4; ++i) {
        const Pen pen(x, y, size, angle + DX_PI_F * 0.5f * static_cast<float>(i));
        pen.Triangle(0.0f, 0.0f, WAIST, -WAIST, 1.0f, 0.0f, GetColor(220, 230, 248));
        pen.Triangle(0.0f, 0.0f, 1.0f, 0.0f, WAIST, WAIST, GetColor(112, 124, 164));
    }

    const Pen pen(x, y, size, 0.0f);
    pen.Circle(0.0f, 0.0f, 0.20f, ColorEdge());
    pen.Circle(0.0f, 0.0f, 0.13f, GetColor(92, 60, 150));
}

//---------------------------------------------------------------------------
// 職業の選択
//---------------------------------------------------------------------------
Job PickRandomJob()
{
    static int last = -1;    // 直前に選んだ職業

    constexpr int COUNT = static_cast<int>(Job::Count);

    // 2回目からは、直前の職業を除いた残りから選ぶ
    last = last < 0 ? GetRand(COUNT - 1) : (last + 1 + GetRand(COUNT - 2)) % COUNT;
    return static_cast<Job>(last);
}

unsigned int GetJobColor(Job job)
{
    switch(job) {
    case Job::Knight:
        return GetColor(130, 190, 255);
    case Job::Fighter:
        return GetColor(255, 150, 60);
    case Job::Ninja:
        return GetColor(200, 140, 255);
    default:
        return Theme::Blue();
    }
}

//---------------------------------------------------------------------------
// 職業の大きな絵
//---------------------------------------------------------------------------
void DrawJob(Job job, float x, float y, float radius, float time, float appear, float power)
{
    if(appear <= 0.0f)
        return;

    const float r    = radius * appear;
    const float glow = std::max(power, 0.0f);

    // 後ろの淡い光(外側ほど薄くなるように、円を重ねる)
    if(job != Job::Wizard) {
        SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(16.0f + 20.0f * glow));
        for(int i = 0; i < 6; ++i) {
            DrawCircleAA(X(x), Y(y), Size(r * (1.35f - 0.11f * static_cast<float>(i))), 64, GetJobColor(job), TRUE);
        }
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    }

    switch(job) {
    case Job::Wizard:
        DrawMagicCircle(x, y, r * (1.0f + 0.06f * power), time, std::min((0.64f + 0.11f * sinf(time * 2.0f)) * appear + 0.3f * glow, 1.0f));
        break;

    case Job::Knight:
        // 剣は左右の上から差し込まれて、盾の後ろで交差する。技の時は刃先の方へ伸びる
        for(float side : {-1.0f, 1.0f}) {
            const float angle = side < 0.0f ? -DX_PI_F + 0.56f : -0.56f;
            const float slide = radius * ((1.0f - appear) * 1.8f - 0.05f + 0.14f * power);
            DrawSword(x + cosf(angle) * slide, y + radius * 0.05f + sinf(angle) * slide, radius * 3.1f, angle);
        }
        DrawShield(x, y + radius * (0.06f + 0.015f * sinf(time * 1.8f)), r * (0.86f + 0.05f * power));
        break;

    case Job::Fighter:
        // 衝撃の形は、ゆっくり回りながら脈打つ
        DrawBurst(x, y, r * (1.12f + 0.03f * sinf(time * 5.0f) + 0.14f * power), time * 0.15f, ColorEdge());
        DrawBurst(x, y, r * (1.06f + 0.03f * sinf(time * 5.0f) + 0.14f * power), time * 0.15f, GetColor(214, 70, 34));
        DrawBurst(x, y, r * (0.82f + 0.03f * sinf(time * 5.0f + 1.0f) + 0.14f * power), -time * 0.2f, GetColor(128, 22, 46));
        DrawFist(x, y + radius * (0.08f + 0.015f * sinf(time * 2.4f) - 0.24f * power), r * 0.78f);
        break;

    case Job::Ninja:
        // 月と、その前で回る手裏剣
        DrawCircleAA(X(x), Y(y), Size(r * 0.97f), 96, ColorEdge(), TRUE);
        DrawCircleAA(X(x), Y(y), Size(r * 0.94f), 96, GetColor(132, 108, 190), TRUE);
        DrawCircleAA(X(x - r * 0.05f), Y(y - r * 0.05f), Size(r * 0.85f), 96, GetColor(160, 136, 214), TRUE);
        DrawCircleAA(X(x - r * 0.42f), Y(y - r * 0.50f), Size(r * 0.13f), 32, GetColor(132, 108, 190), TRUE);
        DrawCircleAA(X(x + r * 0.36f), Y(y - r * 0.58f), Size(r * 0.08f), 32, GetColor(132, 108, 190), TRUE);
        DrawCircleAA(X(x + r * 0.30f), Y(y + r * 0.55f), Size(r * 0.16f), 32, GetColor(132, 108, 190), TRUE);
        DrawShuriken(x, y, r * (1.06f + 0.10f * power), time * 0.9f + (1.0f - appear) * 8.0f);
        break;

    default:
        break;
    }
}

}    // namespace PoittersPoint::UI
