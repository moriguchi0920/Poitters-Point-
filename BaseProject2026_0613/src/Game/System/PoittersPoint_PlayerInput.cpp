//---------------------------------------------------------------------------
//! @file   PoittersPoint_PlayerInput.cpp
//! @brief  枠(1P〜4P)ごとの操作の入力
//---------------------------------------------------------------------------
#include "PoittersPoint_PlayerInput.h"

#include <Game/Object/PoittersPoint_Player.h>
#include <Game/System/PoittersPoint_HUD.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>

namespace PoittersPoint {
namespace PlayerInput {

namespace {
constexpr int   PAD_COUNT      = 4;                            //!< 読むパッドの数
constexpr float STICK_DEADZONE = 0.3f;                         //!< これより小さいスティックの傾きは無視する(0〜1)
constexpr int   PAD_JUMP       = PAD_INPUT_1;                  //!< A ボタン
constexpr int   PAD_ACTION     = PAD_INPUT_2 | PAD_INPUT_3;    //!< B / X ボタン

//! キーボードの片側の操作
struct KeyboardLayout
{
    int up_, down_, left_, right_;
    int jump_[2];      //!< ジャンプのキー(2つまで。使わなければ -1)
    int action_[2];    //!< 持つ・投げるのキー(2つまで。使わなければ -1)
};

const KeyboardLayout KEYBOARD_LEFT = {
    KEY_INPUT_W, KEY_INPUT_S, KEY_INPUT_A, KEY_INPUT_D, {KEY_INPUT_SPACE, -1},
        {    KEY_INPUT_E, -1}
};
const KeyboardLayout KEYBOARD_RIGHT = {
    KEY_INPUT_UP, KEY_INPUT_DOWN, KEY_INPUT_LEFT, KEY_INPUT_RIGHT, {KEY_INPUT_RSHIFT,                    -1},
        {KEY_INPUT_RETURN, KEY_INPUT_NUMPADENTER}
};

//! 枠ごとの入力元(キーボードの片側は無い枠もある)
struct SlotDevice
{
    const KeyboardLayout* keyboard_;    //!< 使うキーボードの片側(nullptr なら使わない)
    int                   pad_;         //!< 使うパッドの番号(0〜3)
    const char*           text_;        //!< 説明
};
const SlotDevice SLOT_DEVICES[SLOT_COUNT] = {
    { &KEYBOARD_LEFT, 0, u8"キーボード左 + パッド1"},
    {&KEYBOARD_RIGHT, 1, u8"キーボード右 + パッド2"},
    {        nullptr, 2,                u8"パッド3"},
    {        nullptr, 3,                u8"パッド4"},
};

//! 枠1つ分の、このフレームの入力
struct SlotState
{
    float move_x_      = 0.0f;     //!< 右が +
    float move_y_      = 0.0f;     //!< 上が +
    bool  jump_down_   = false;    //!< 押した瞬間
    bool  action_down_ = false;
    bool  jump_held_   = false;    //!< 押している(デバッグ表示用)
    bool  action_held_ = false;
};
std::array<SlotState, SLOT_COUNT> g_states;

//! パッドのボタンの前のフレームの状態(押した瞬間を出すため)
std::array<int, PAD_COUNT> g_pad_prev = {};
std::array<int, PAD_COUNT> g_pad_now  = {};

bool AnyKey(const int (&keys)[2], bool down)
{
    for(int key : keys) {
        if(key < 0)
            continue;
        if(down ? Input::IsKeyDown(key) : Input::IsKey(key))
            return true;
    }
    return false;
}

bool IsValidSlot(int slot)
{
    return slot >= 0 && slot < SLOT_COUNT;
}

int ConnectedPadCount()
{
    return GetJoypadNum();
}
}    // namespace

void Update()
{
    // パッドのボタン(押した瞬間を出すため、前のフレームと比べる)
    for(int i = 0; i < PAD_COUNT; ++i) {
        g_pad_prev[i] = g_pad_now[i];
        g_pad_now[i]  = (i < ConnectedPadCount()) ? GetJoypadInputState(DX_INPUT_PAD1 + i) : 0;
    }

    for(int slot = 0; slot < SLOT_COUNT; ++slot) {
        const SlotDevice& dev = SLOT_DEVICES[slot];
        SlotState         s;

        // キーボード
        if(const KeyboardLayout* kb = dev.keyboard_) {
            if(Input::IsKey(kb->up_))
                s.move_y_ += 1.0f;
            if(Input::IsKey(kb->down_))
                s.move_y_ -= 1.0f;
            if(Input::IsKey(kb->right_))
                s.move_x_ += 1.0f;
            if(Input::IsKey(kb->left_))
                s.move_x_ -= 1.0f;
            s.jump_down_   = AnyKey(kb->jump_, true);
            s.action_down_ = AnyKey(kb->action_, true);
            s.jump_held_   = AnyKey(kb->jump_, false);
            s.action_held_ = AnyKey(kb->action_, false);
        }

        // パッド(左スティック。傾きが小さい時は十字キー)
        const int pad = dev.pad_;
        if(pad < ConnectedPadCount()) {
            int ax = 0, ay = 0;
            GetJoypadAnalogInput(&ax, &ay, DX_INPUT_PAD1 + pad);    // -1000〜1000(下が +)
            float px = ax / 1000.0f;
            float py = -ay / 1000.0f;
            if(std::sqrt(px * px + py * py) < STICK_DEADZONE) {
                const int now = g_pad_now[pad];
                px            = ((now & PAD_INPUT_RIGHT) ? 1.0f : 0.0f) - ((now & PAD_INPUT_LEFT) ? 1.0f : 0.0f);
                py            = ((now & PAD_INPUT_UP) ? 1.0f : 0.0f) - ((now & PAD_INPUT_DOWN) ? 1.0f : 0.0f);
            }
            s.move_x_ += px;
            s.move_y_ += py;

            const int now  = g_pad_now[pad];
            const int prev = g_pad_prev[pad];
            s.jump_down_   = s.jump_down_ || ((now & PAD_JUMP) && !(prev & PAD_JUMP));
            s.action_down_ = s.action_down_ || ((now & PAD_ACTION) && !(prev & PAD_ACTION));
            s.jump_held_   = s.jump_held_ || (now & PAD_JUMP);
            s.action_held_ = s.action_held_ || (now & PAD_ACTION);
        }

        g_states[slot] = s;
    }
}

float3 GetMoveDir(int slot)
{
    if(!IsValidSlot(slot))
        return {0, 0, 0};
    const SlotState& s = g_states[slot];
    // 上(+y)が奥(-Z)、右(+x)が -X (今までの歩きのキーの向きと同じ)
    float3 dir = {-s.move_x_, 0.0f, -s.move_y_};
    if((float)length(dir) < STICK_DEADZONE)
        return {0, 0, 0};
    return normalize(dir);
}

bool IsJumpDown(int slot)
{
    return IsValidSlot(slot) && g_states[slot].jump_down_;
}

bool IsActionDown(int slot)
{
    return IsValidSlot(slot) && g_states[slot].action_down_;
}

int GetSlotOf(const Object* owner)
{
    const auto* player = dynamic_cast<const Player*>(owner);
    if(!player || !player->IsHuman() || !IsValidSlot(player->GetSlot()))
        return -1;
    return player->GetSlot();
}

const char* GetDeviceText(int slot)
{
    return IsValidSlot(slot) ? SLOT_DEVICES[slot].text_ : "";
}

void DrawDebug(int font, const bool (&is_human)[SLOT_COUNT])
{
    if(font == -1)
        return;

    const float scale  = std::min(WINDOW_W / 1280.0f, WINDOW_H / 720.0f);
    const float line_h = 22.0f * scale;
    const float pad    = 10.0f * scale;
    const float width  = 500.0f * scale;
    const float x0     = WINDOW_W - width - 16.0f * scale;
    const float y0     = 76.0f * scale;    // 右上の BackSpace の案内(下端 62)の下

    int rows = 0;
    for(bool h : is_human) {
        if(h)
            ++rows;
    }
    const float height = pad * 2.0f + line_h * (rows + 1);

    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 150);
    DrawBoxAA(x0, y0, x0 + width, y0 + height, GetColor(0, 0, 0), TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

    const float h_font = static_cast<float>(GetFontSizeToHandle(font));
    char        title[128];
    snprintf(title, sizeof(title), u8"[DEBUG] 枠ごとの入力  パッド接続: %d台  (F11 で表示切替)", std::max(ConnectedPadCount(), 0));
    DrawStringFToHandle(x0 + pad, y0 + pad, title, GetColor(255, 230, 120), font);

    float y = y0 + pad + line_h;
    for(int slot = 0; slot < SLOT_COUNT; ++slot) {
        if(!is_human[slot])
            continue;
        const SlotState& s     = g_states[slot];
        const unsigned   color = HUD::GetSlotColor(slot);

        // 枠の名前と、今の入力(移動の向き・ジャンプ・持つ投げる)
        std::string label = std::to_string(slot + 1) + "P";
        DrawStringFToHandle(x0 + pad, y, label.c_str(), color, font);

        // 移動の向き: 丸の中に、傾けた向きへ点
        const float cx = x0 + pad + 46.0f * scale;
        const float cy = y + h_font * 0.5f;
        const float r  = 8.0f * scale;
        DrawCircleAA(cx, cy, r, 16, GetColor(90, 90, 100), FALSE, 1.5f);
        float       mx = s.move_x_, my = s.move_y_;
        const float len = std::sqrt(mx * mx + my * my);
        if(len > 1.0f) {
            mx /= len;
            my /= len;
        }
        DrawCircleAA(cx + mx * r, cy - my * r, 3.0f * scale, 12, len > STICK_DEADZONE ? color : GetColor(90, 90, 100), TRUE);

        // ジャンプ・持つ投げる(押している間だけ光る)
        auto badge = [&](float x, const char* text, bool on) {
            const float w = static_cast<float>(GetDrawStringWidthToHandle(text, static_cast<int>(strlen(text)), font));
            DrawBoxAA(x - 3.0f, y - 1.0f, x + w + 3.0f, y + h_font + 1.0f, on ? color : GetColor(50, 50, 60), TRUE);
            DrawStringFToHandle(x, y, text, on ? GetColor(20, 20, 20) : GetColor(150, 150, 160), font);
            return w + 10.0f * scale;
        };
        float bx  = cx + r + 10.0f * scale;
        bx       += badge(bx, "JUMP", s.jump_held_);
        bx       += badge(bx, "ACT", s.action_held_);

        // 入力元(パッドがつながっていなければ「未接続」)
        std::string device = SLOT_DEVICES[slot].text_;
        if(SLOT_DEVICES[slot].pad_ >= ConnectedPadCount()) {
            device += u8" (未接続)";
        }
        DrawStringFToHandle(bx + 4.0f * scale, y, device.c_str(), GetColor(220, 220, 230), font);

        y += line_h;
    }
}

}    // namespace PlayerInput
}    // namespace PoittersPoint
