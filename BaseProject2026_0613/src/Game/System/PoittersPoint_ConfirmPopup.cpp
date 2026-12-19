//---------------------------------------------------------------------------
//! @file   PoittersPoint_ConfirmPopup.cpp
//! @brief  「〇〇しますか？」の確認ポップアップ(はい / いいえ)
//! @details 見た目はキャラクターセレクトの枠に合わせる
//!          (縦グラデーションの板・色付きの帯・ふちの四隅の星・弾む三角のカーソル)。
//!          位置・大きさは 1280x720 を基準に書き、画面サイズに合わせて拡大縮小する。
//---------------------------------------------------------------------------
#include "PoittersPoint_ConfirmPopup.h"

#include <System/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace PoittersPoint {

namespace {
constexpr float BASE_W = 1280.0f;
constexpr float BASE_H = 720.0f;

// 板の大きさ(基準解像度)
constexpr float PANEL_W  = 600.0f;
constexpr float PANEL_H  = 300.0f;
constexpr float HEADER_H = 34.0f;

// ボタン
constexpr float BUTTON_W   = 190.0f;
constexpr float BUTTON_H   = 56.0f;
constexpr float BUTTON_GAP = 40.0f;

constexpr float OPEN_TIME  = 0.22f;    //!< 開く演出の長さ(秒)
constexpr float CLOSE_TIME = 0.16f;    //!< 閉じる演出の長さ(秒)

// 効果音はキャラクターセレクトと同じもの。
// 「はい」でシーンが切り替わっても決定音が途切れないように、1度だけ読み込んで解放しない
int g_se_cursor = -1;
int g_se_decide = -1;

void PlaySE(int handle, bool restart)
{
    if(handle == -1)
        return;
    if(restart)
        StopSoundMem(handle);
    PlaySoundMem(handle, DX_PLAYTYPE_BACK);
}

unsigned int LerpColor(unsigned int a, unsigned int b, float t)
{
    int ar, ag, ab, br, bg, bb;
    GetColor2(a, &ar, &ag, &ab);
    GetColor2(b, &br, &bg, &bb);
    auto mix = [t](int x, int y) { return static_cast<int>(x + (y - x) * t); };
    return GetColor(mix(ar, br), mix(ag, bg), mix(ab, bb));
}

void SetAlpha(float alpha)
{
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, std::clamp(static_cast<int>(alpha * 255.0f), 0, 255));
}

void SetAdd(float alpha)
{
    SetDrawBlendMode(DX_BLENDMODE_ADD, std::clamp(static_cast<int>(alpha * 255.0f), 0, 255));
}

void ResetBlend()
{
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

//! 0→1 を少し行き過ぎてから戻す(ポンと開く動き)
float EaseOutBack(float t)
{
    t                 = std::clamp(t, 0.0f, 1.0f);
    constexpr float c = 1.70158f;
    const float     u = t - 1.0f;
    return 1.0f + (c + 1.0f) * u * u * u + c * u * u;
}

//! 縦のグラデーションで四角を塗る(alpha は全体の不透明度)
void FillGradient(float x1, float y1, float x2, float y2, unsigned int top, unsigned int bottom, float alpha)
{
    constexpr int STEPS = 32;
    const float   h     = (y2 - y1) / STEPS;
    SetAlpha(alpha);
    for(int i = 0; i < STEPS; ++i) {
        const float t = static_cast<float>(i) / (STEPS - 1);
        DrawBoxAA(x1, y1 + h * i, x2, y1 + h * (i + 1) + 1.0f, LerpColor(top, bottom, t), TRUE);
    }
    ResetBlend();
}

//! 4つのとがりの星(枠の四隅の飾り)
void FillStar(float cx, float cy, float r_out, float r_in, float rot, unsigned int color)
{
    constexpr int points = 4;
    const float   step   = DX_TWO_PI_F / points;
    for(int k = 0; k < points; ++k) {
        const float a  = rot + step * k - DX_PI_F * 0.5f;
        const float ox = cx + cosf(a) * r_out, oy = cy + sinf(a) * r_out;
        const float l = a - step * 0.5f, r = a + step * 0.5f;
        DrawTriangleAA(cx, cy, cx + cosf(l) * r_in, cy + sinf(l) * r_in, ox, oy, color, TRUE);
        DrawTriangleAA(cx, cy, ox, oy, cx + cosf(r) * r_in, cy + sinf(r) * r_in, color, TRUE);
    }
}

float TextWidth(const char* text, int font)
{
    return static_cast<float>(GetDrawStringWidthToHandle(text, static_cast<int>(strlen(text)), font));
}

//! 文字列を (cx, cy) が真ん中になるように描く
void DrawStringCenter(float cx, float cy, const char* text, unsigned int color, int font, unsigned int edge = 0)
{
    const float w = TextWidth(text, font);
    const float h = static_cast<float>(GetFontSizeToHandle(font));
    DrawStringFToHandle(cx - w * 0.5f, cy - h * 0.5f, text, color, font, edge);
}

int CreateUtf8Font(int size, int thick, int edge)
{
    int font = CreateFontToHandle("Meiryo UI", std::max(size, 8), thick, DX_FONTTYPE_ANTIALIASING_EDGE_8X8, -1, edge);
    if(font != -1) {
        SetFontCharCodeFormatToHandle(DX_CHARCODEFORMAT_UTF8, font);
    }
    return font;
}

void DeleteFont(int& font)
{
    if(font != -1) {
        DeleteFontToHandle(font);
        font = -1;
    }
}

float LayoutScale()
{
    return std::min(WINDOW_W / BASE_W, WINDOW_H / BASE_H);
}

//! 文字のふち・影の色(キャラクターセレクトと同じ)。DxLib の初期化後に呼ぶ
unsigned int Dark()
{
    return GetColor(20, 14, 30);
}
}    // namespace

void ConfirmPopup::Init()
{
    state_  = State::Closed;
    result_ = Result::None;

    if(g_se_cursor == -1)
        g_se_cursor = LoadSoundMem("data/Game/SE/CharacterSelect/Cursor.mp3");
    if(g_se_decide == -1)
        g_se_decide = LoadSoundMem("data/Game/SE/CharacterSelect/Decision.mp3");

    // 操作案内のキーの画像(矢印キーと Space。試合中の HUD と同じ形の画像)
    auto load = [](KeyImage& key, const char* name) {
        const std::string base = std::string("data/Game/Image/Key/Key_") + name;
        key.up_                = LoadGraph((base + ".png").c_str());
        key.down_              = LoadGraph((base + "_Down.png").c_str());
    };
    load(key_left_, "Left");
    load(key_right_, "Right");
    load(key_space_, "Space");

    const float s    = LayoutScale();
    auto        size = [s](float v) { return static_cast<int>(v * s); };
    font_title_      = CreateUtf8Font(size(34), 9, 3);
    font_message_    = CreateUtf8Font(size(18), 6, 2);
    font_button_     = CreateUtf8Font(size(26), 9, 2);
    font_guide_      = CreateUtf8Font(size(16), 7, 2);
    font_key_        = CreateUtf8Font(size(12), 7, 0);
    font_hint_       = CreateUtf8Font(size(21), 9, 3);    // 右上の「[BackSpace] 〇〇」の文字
}

void ConfirmPopup::Exit()
{
    for(KeyImage* key : {&key_left_, &key_right_, &key_space_}) {
        for(int* handle : {&key->up_, &key->down_}) {
            if(*handle != -1) {
                DeleteGraph(*handle);
                *handle = -1;
            }
        }
    }
    DeleteFont(font_title_);
    DeleteFont(font_message_);
    DeleteFont(font_button_);
    DeleteFont(font_guide_);
    DeleteFont(font_key_);
    DeleteFont(font_hint_);
    state_ = State::Closed;
}

void ConfirmPopup::Open(const std::string& title, const std::string& message, unsigned int accent)
{
    title_   = title;
    message_ = message;
    accent_  = accent;
    state_   = State::Opening;
    result_  = Result::None;
    yes_     = false;    // 間違えて押しても戻らないよう、最初は「いいえ」
    time_    = 0.0f;
    close_   = 0.0f;
    pressed_ = 0.0f;
    PlaySE(g_se_cursor, true);
}

ConfirmPopup::Result ConfirmPopup::Update(float delta_time)
{
    if(state_ == State::Closed)
        return Result::None;

    time_    += delta_time;
    pressed_  = std::max(pressed_ - delta_time / 0.15f, 0.0f);

    if(state_ == State::Closing) {
        close_ += delta_time;
        if(close_ >= CLOSE_TIME) {
            state_ = State::Closed;
            return result_;
        }
        return Result::None;
    }

    // 開いた瞬間に押されていたキー(開くのに使った BackSpace など)を拾わないよう、少し待つ
    if(time_ < 0.08f)
        return Result::None;

    // 選ぶ(左が「はい」、右が「いいえ」)
    if(Input::IsKeyDown(KEY_INPUT_LEFT) || Input::IsKeyDown(KEY_INPUT_A)) {
        if(!yes_) {
            yes_ = true;
            PlaySE(g_se_cursor, true);
        }
    }
    if(Input::IsKeyDown(KEY_INPUT_RIGHT) || Input::IsKeyDown(KEY_INPUT_D)) {
        if(yes_) {
            yes_ = false;
            PlaySE(g_se_cursor, true);
        }
    }

    // 決定 / やめる
    if(Input::IsKeyDown(KEY_INPUT_SPACE) || Input::IsKeyDown(KEY_INPUT_RETURN)) {
        result_  = yes_ ? Result::Yes : Result::No;
        state_   = State::Closing;
        close_   = 0.0f;
        pressed_ = 1.0f;
        PlaySE(yes_ ? g_se_decide : g_se_cursor, true);
    }
    else if(Input::IsKeyDown(KEY_INPUT_BACK)) {
        yes_     = false;
        result_  = Result::No;
        state_   = State::Closing;
        close_   = 0.0f;
        pressed_ = 1.0f;
        PlaySE(g_se_cursor, true);
    }
    return Result::None;
}

void ConfirmPopup::Draw()
{
    if(state_ == State::Closed)
        return;

    const float s  = LayoutScale();
    const float cx = WINDOW_W * 0.5f;
    const float cy = WINDOW_H * 0.5f;

    // 開く: ポンと大きくなる / 閉じる: 少し縮みながら消える
    float appear = 1.0f;    // 不透明度
    float scale  = 1.0f;    // 板の大きさ
    if(state_ == State::Closing) {
        const float t = std::clamp(close_ / CLOSE_TIME, 0.0f, 1.0f);
        appear        = 1.0f - t;
        scale         = 1.0f - 0.08f * t;
    }
    else {
        const float t = std::clamp(time_ / OPEN_TIME, 0.0f, 1.0f);
        appear        = t;
        scale         = 0.8f + 0.2f * EaseOutBack(t);
    }
    const float k = s * scale;    // 基準の 1 が画面で何ピクセルか

    // ---- 画面全体を暗くする ----
    SetAlpha(0.6f * appear);
    DrawBoxAA(0.0f, 0.0f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H), GetColor(4, 4, 12), TRUE);
    ResetBlend();

    const float pw = PANEL_W * k;
    const float ph = PANEL_H * k;
    const float x1 = cx - pw * 0.5f;
    const float y1 = cy - ph * 0.5f;
    const float x2 = cx + pw * 0.5f;
    const float y2 = cy + ph * 0.5f;

    // ---- 板の後ろに、色の光をにじませる ----
    const float pulse = 0.6f + 0.4f * sinf(time_ * 4.0f);
    for(int i = 1; i <= 4; ++i) {
        const float g = 5.0f * k * i;
        SetAdd(0.09f * pulse * appear);
        DrawRoundRectAA(x1 - g, y1 - g, x2 + g, y2 + g, g, g, 12, accent_, TRUE);
    }
    ResetBlend();

    // ---- 影と板 ----
    SetAlpha(0.5f * appear);
    DrawBoxAA(x1 + 8.0f * k, y1 + 10.0f * k, x2 + 8.0f * k, y2 + 10.0f * k, GetColor(0, 0, 0), TRUE);
    ResetBlend();
    FillGradient(x1, y1, x2, y2, LerpColor(accent_, GetColor(18, 20, 44), 0.75f), GetColor(8, 8, 20), 0.96f * appear);

    // 板の中を斜めに流れる細い光(キャラクターセレクトの飾りと同じく、ゆっくり動かす)
    SetDrawArea(static_cast<int>(x1), static_cast<int>(y1), static_cast<int>(ceilf(x2)), static_cast<int>(ceilf(y2)));
    SetAdd(0.06f * appear);
    for(int i = 0; i < 7; ++i) {
        const float span = pw + ph;
        const float pos  = fmodf(time_ * 40.0f * k + span * i / 7.0f, span);
        const float bx   = x1 + pos;
        DrawQuadrangleAA(bx, y1, bx + 26.0f * k, y1, bx + 26.0f * k - ph * 0.6f, y2, bx - ph * 0.6f, y2, accent_, TRUE);
    }
    ResetBlend();
    SetDrawArea(0, 0, WINDOW_W, WINDOW_H);

    // ---- 上の帯 ----
    const float head_b = y1 + HEADER_H * k;
    FillGradient(x1, y1, x2, head_b, LerpColor(accent_, GetColor(255, 255, 255), 0.15f), LerpColor(accent_, GetColor(0, 0, 0), 0.4f), appear);
    SetAlpha(appear);
    DrawBoxAA(x1, head_b - 3.0f * k, x2, head_b, LerpColor(accent_, GetColor(0, 0, 0), 0.6f), TRUE);
    {
        // 帯の左に「！」のマーク、右に英字
        const float mx = x1 + 22.0f * k;
        const float my = (y1 + head_b) * 0.5f - 1.0f * k;
        DrawCircleAA(mx, my, 11.0f * k, 24, Dark(), TRUE);
        DrawCircleAA(mx, my, 9.0f * k, 24, GetColor(255, 255, 255), TRUE);
        DrawStringCenter(mx, my, "!", accent_, font_guide_);
        const char* tag = "CONFIRM";
        DrawStringFToHandle(x2 - 14.0f * k - TextWidth(tag, font_guide_) * scale,
                            my - GetFontSizeToHandle(font_guide_) * 0.5f,
                            tag,
                            GetColor(255, 255, 255),
                            font_guide_,
                            Dark());
    }

    // ---- ふち(四隅に星) ----
    const float line = 3.0f * k;
    DrawBoxAA(x1 + line * 0.5f, y1 + line * 0.5f, x2 - line * 0.5f, y2 - line * 0.5f, accent_, FALSE, line);
    const float star = 9.0f * k;
    const float rot  = time_ * 1.2f;
    for(float sx : {x1, x2}) {
        for(float sy : {y1, y2}) {
            FillStar(sx, sy, star + 2.0f * k, star * 0.3f + 1.5f * k, rot, Dark());
            FillStar(sx, sy, star, star * 0.3f, rot, LerpColor(accent_, GetColor(255, 255, 255), 0.5f));
        }
    }

    // ---- 問いかけと説明 ----
    const float title_cy = head_b + 52.0f * k;
    DrawExtendStringFToHandle(cx - TextWidth(title_.c_str(), font_title_) * scale * 0.5f,
                              title_cy - GetFontSizeToHandle(font_title_) * scale * 0.5f,
                              scale,
                              scale,
                              title_.c_str(),
                              GetColor(255, 255, 255),
                              font_title_,
                              Dark());
    if(!message_.empty()) {
        // '\n' で区切って1行ずつ真ん中に
        float       my    = title_cy + 42.0f * k;
        size_t      begin = 0;
        const float lh    = 24.0f * k;
        while(begin <= message_.size()) {
            size_t            end = message_.find('\n', begin);
            const std::string row = message_.substr(begin, end == std::string::npos ? std::string::npos : end - begin);
            DrawExtendStringFToHandle(cx - TextWidth(row.c_str(), font_message_) * scale * 0.5f,
                                      my - GetFontSizeToHandle(font_message_) * scale * 0.5f,
                                      scale,
                                      scale,
                                      row.c_str(),
                                      GetColor(215, 215, 230),
                                      font_message_,
                                      Dark());
            my += lh;
            if(end == std::string::npos)
                break;
            begin = end + 1;
        }
    }

    // ---- ボタン(左「はい」・右「いいえ」) ----
    const float btn_cy = y2 - 82.0f * k;
    const float off    = (BUTTON_W + BUTTON_GAP) * 0.5f * k;
    drawButton(cx - off, btn_cy, BUTTON_W * k, BUTTON_H * k, u8"は い", yes_, scale);
    drawButton(cx + off, btn_cy, BUTTON_W * k, BUTTON_H * k, u8"いいえ", !yes_, scale);

    // ---- 操作案内 ----
    drawGuide(cx, y2 - 24.0f * k, scale);

    ResetBlend();
}

void ConfirmPopup::drawButton(float cx, float cy, float w, float h, const char* text, bool focused, float scale) const
{
    const float s      = LayoutScale() * scale;
    const float appear = state_ == State::Closing ? 1.0f - std::clamp(close_ / CLOSE_TIME, 0.0f, 1.0f) : std::clamp(time_ / OPEN_TIME, 0.0f, 1.0f);

    // 決定した直後は少し縮める
    const float press  = focused ? 1.0f - 0.06f * pressed_ : 1.0f;
    w                 *= press;
    h                 *= press;
    const float x1     = cx - w * 0.5f;
    const float y1     = cy - h * 0.5f;
    const float x2     = cx + w * 0.5f;
    const float y2     = cy + h * 0.5f;

    unsigned int top    = GetColor(70, 70, 82);
    unsigned int bottom = GetColor(36, 36, 46);
    unsigned int border = GetColor(120, 120, 135);
    if(focused) {
        const float pulse = 0.5f + 0.5f * sinf(time_ * 6.0f);
        top               = LerpColor(accent_, GetColor(255, 255, 255), 0.25f + 0.15f * pulse);
        bottom            = LerpColor(accent_, GetColor(0, 0, 0), 0.35f);
        border            = GetColor(255, 255, 255);
        for(int i = 1; i <= 3; ++i) {
            const float g = 4.0f * s * i;
            SetAdd(0.14f * (0.5f + 0.5f * pulse) * appear);
            DrawRoundRectAA(x1 - g, y1 - g, x2 + g, y2 + g, g, g, 12, accent_, TRUE);
        }
        ResetBlend();
    }

    FillGradient(x1, y1, x2, y2, top, bottom, appear);
    SetAlpha(appear);
    const float line = 2.0f * s;
    DrawBoxAA(x1 + line * 0.5f, y1 + line * 0.5f, x2 - line * 0.5f, y2 - line * 0.5f, border, FALSE, line);

    const unsigned int text_color = focused ? GetColor(255, 255, 255) : GetColor(170, 170, 185);
    const float        ts         = scale * press;
    DrawExtendStringFToHandle(
        cx - TextWidth(text, font_button_) * ts * 0.5f, cy - GetFontSizeToHandle(font_button_) * ts * 0.5f, ts, ts, text, text_color, font_button_, Dark());

    // 選んでいるボタンの上に、弾む三角のカーソル(キャラクターセレクトと同じ形)
    if(focused) {
        const float bounce = fabsf(sinf(time_ * 5.0f)) * 5.0f * s;
        const float ty     = y1 - 6.0f * s - bounce;
        const float hw     = 10.0f * s;
        DrawTriangleAA(cx - hw - 2.0f, ty - 12.0f * s - 2.0f, cx + hw + 2.0f, ty - 12.0f * s - 2.0f, cx, ty + 2.0f, Dark(), TRUE);
        DrawTriangleAA(cx - hw, ty - 12.0f * s, cx + hw, ty - 12.0f * s, cx, ty, accent_, TRUE);
    }
    ResetBlend();
}

void ConfirmPopup::drawGuide(float cx, float cy, float scale) const
{
    const float s      = LayoutScale() * scale;
    const float key_h  = 24.0f * s;
    const float gap    = 4.0f * s;
    const float sep    = 22.0f * s;
    const float ts     = scale;
    const float appear = state_ == State::Closing ? 1.0f - std::clamp(close_ / CLOSE_TIME, 0.0f, 1.0f) : std::clamp(time_ / OPEN_TIME, 0.0f, 1.0f);

    auto key_w = [&](const KeyImage& key) {
        int w = 0, h = 0;
        if(key.up_ != -1)
            GetGraphSize(key.up_, &w, &h);
        return h > 0 ? key_h * static_cast<float>(w) / static_cast<float>(h) : key_h;
    };
    auto text_w = [&](const char* text) { return TextWidth(text, font_guide_) * ts; };
    // BackSpace のキーの幅(drawBackSpaceKey と同じ計算)
    const float bs_w = TextWidth("BackSpace", font_key_) * ts + 14.0f * s;

    const char* t_select = u8"選ぶ";
    const char* t_decide = u8"決定";
    const char* t_cancel = u8"やめる";

    const float total = key_w(key_left_) + gap + key_w(key_right_) + gap + text_w(t_select) + sep + key_w(key_space_) + gap + text_w(t_decide) + sep + bs_w +
                        gap + text_w(t_cancel);
    float x = cx - total * 0.5f;

    SetAlpha(0.85f * appear);
    auto draw_key = [&](const KeyImage& key, bool held) {
        const float w     = key_w(key);
        const int   image = (held && key.down_ != -1) ? key.down_ : key.up_;
        if(image != -1)
            DrawExtendGraphF(x, cy - key_h * 0.5f, x + w, cy + key_h * 0.5f, image, TRUE);
        x += w + gap;
    };
    auto draw_text = [&](const char* text) {
        DrawExtendStringFToHandle(x, cy - GetFontSizeToHandle(font_guide_) * ts * 0.5f, ts, ts, text, GetColor(225, 225, 235), font_guide_, Dark());
        x += text_w(text);
    };

    draw_key(key_left_, Input::IsKey(KEY_INPUT_A) || Input::IsKey(KEY_INPUT_LEFT));
    draw_key(key_right_, Input::IsKey(KEY_INPUT_D) || Input::IsKey(KEY_INPUT_RIGHT));
    draw_text(t_select);
    x += sep;
    draw_key(key_space_, Input::IsKey(KEY_INPUT_SPACE) || Input::IsKey(KEY_INPUT_RETURN));
    draw_text(t_decide);
    x += sep;
    x += drawBackSpaceKey(x, cy, key_h, scale, 0.85f * appear) + gap;
    SetAlpha(0.85f * appear);
    draw_text(t_cancel);
    ResetBlend();
}

float ConfirmPopup::drawBackSpaceKey(float x, float cy, float key_h, float scale, float alpha) const
{
    // BackSpace は画像が無いので、HUD のキー画像に似せてキーの形を描き、文字を入れる
    const float s    = LayoutScale() * scale;
    const char* text = "BackSpace";
    const float w    = TextWidth(text, font_key_) * scale + 14.0f * s;
    const bool  held = Input::IsKey(KEY_INPUT_BACK);
    const float dy   = held ? 2.0f * s : 0.0f;    // 押している間は沈める
    const float r    = 5.0f * s;

    SetAlpha(alpha);
    if(!held)
        DrawRoundRectAA(x, cy - key_h * 0.5f + 3.0f * s, x + w, cy + key_h * 0.5f + 3.0f * s, r, r, 8, GetColor(110, 110, 120), TRUE);
    DrawRoundRectAA(x, cy - key_h * 0.5f + dy, x + w, cy + key_h * 0.5f + dy, r, r, 8, GetColor(245, 245, 245), TRUE);
    DrawExtendStringFToHandle(x + w * 0.5f - TextWidth(text, font_key_) * scale * 0.5f,
                              cy + dy - GetFontSizeToHandle(font_key_) * scale * 0.5f,
                              scale,
                              scale,
                              text,
                              GetColor(40, 40, 50),
                              font_key_);
    ResetBlend();
    return w;
}

void ConfirmPopup::DrawBackHint(const char* text, float right_base, float cy_base) const
{
    if(IsOpen())
        return;

    // 基準解像度(1280x720)の座標 → 画面の座標(縦横比が違う時は中央に寄せる)
    const float s        = LayoutScale();
    const float offset_x = (WINDOW_W - BASE_W * s) * 0.5f;
    const float offset_y = (WINDOW_H - BASE_H * s) * 0.5f;

    // 画面の端に小さく貼り付けたように見えないよう、ゆとりのある大きさにする(帯の高さ 48)
    constexpr float KEY_SCALE = 1.3f;    // BackSpace のキーの大きさ(ポップアップの中の案内に対して)
    const float     key_h     = 30.0f * s;
    const float     pad       = 24.0f * s;    // 斜めの帯なので、左右は広めに空ける
    const float     gap       = 10.0f * s;
    const float     bs_w      = TextWidth("BackSpace", font_key_) * KEY_SCALE + 14.0f * s * KEY_SCALE;
    const float     tw        = TextWidth(text, font_hint_);
    const float     w         = pad + bs_w + gap + tw + pad;
    const float     right     = offset_x + right_base * s;
    const float     cy        = offset_y + cy_base * s;
    const float     top       = cy - 24.0f * s;
    const float     bot       = cy + 24.0f * s;
    const float     slant     = 14.0f * s;

    // 後ろの帯(キャラクターセレクトの操作案内と同じ: 斜めの濃い帯に、上下に金色の細い線)
    SetAlpha(0.82f);
    DrawQuadrangleAA(right - w + slant, top, right + slant, top, right - slant, bot, right - w - slant, bot, Dark(), TRUE);
    ResetBlend();
    SetAlpha(0.9f);
    DrawLineAA(right - w + slant, top, right + slant, top, GetColor(255, 240, 120), 2.0f * s);
    DrawLineAA(right - w - slant, bot, right - slant, bot, GetColor(255, 240, 120), 2.0f * s);
    ResetBlend();

    const float x = right - w + pad;
    drawBackSpaceKey(x, cy, key_h, KEY_SCALE, 1.0f);
    DrawStringFToHandle(x + bs_w + gap, cy - GetFontSizeToHandle(font_hint_) * 0.5f, text, GetColor(255, 255, 255), font_hint_, Dark());
}

}    // namespace PoittersPoint
