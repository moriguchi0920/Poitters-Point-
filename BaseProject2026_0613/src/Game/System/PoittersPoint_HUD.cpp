//---------------------------------------------------------------------------
//! @file   PoittersPoint_HUD.cpp
//! @brief  試合中の画面表示(HUD)
//---------------------------------------------------------------------------
#include "PoittersPoint_HUD.h"
#include "Game/Object/PoittersPoint_Player.h"

#include <Game/Component/ComponentCharacterPhysics.h>
#include <Game/Component/ComponentHitPoints.h>
#include <Game/Component/ComponentMagicPoint.h>
#include <Game/Component/ComponentPlayerState.h>
#include <Game/Component/ComponentStateMachine.h>
#include <Game/Component/ComponentStateGrab.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace PoittersPoint {

namespace {
// 日本語を表示するため、フォントは UTF-8 の文字列を受け取る設定にする(文字列は u8"..." で書く)
// ※ Game.ini の UseUTF8 を変えなくても、このフォントで描く文字は文字化けしない
int CreateUtf8Font(int size, int thick, int edge)
{
    int font = CreateFontToHandle("Meiryo UI", size, thick, DX_FONTTYPE_ANTIALIASING_EDGE_8X8, -1, edge);
    if(font != -1) {
        SetFontCharCodeFormatToHandle(DX_CHARCODEFORMAT_UTF8, font);
    }
    return font;
}

void DeleteHandle(int& handle, bool is_font)
{
    if(handle != -1) {
        if(is_font) {
            DeleteFontToHandle(handle);
        }
        else {
            DeleteGraph(handle);
        }
    }
    handle = -1;
}

// 体力の割合に合わせた色(多い 緑 → 黄 → 少ない 赤)
unsigned int HpColor(float ratio)
{
    if(ratio > 0.5f) {
        return GetColor(80, 220, 90);
    }
    if(ratio > 0.3f) {
        return GetColor(240, 200, 40);
    }
    return GetColor(240, 60, 50);
}

constexpr float LOW_HP_RATIO = 0.3f;     //!< この割合以下で「体力が少ない」演出をする
constexpr float SHAKE_TIME   = 0.35f;    //!< 被弾した時に枠が揺れる時間(秒)
constexpr float FLASH_TIME   = 0.4f;     //!< 被弾した時に枠が赤く光る時間(秒)
constexpr float TRAIL_WAIT   = 0.4f;     //!< 遅れて減る体力バー・ハートが減り始めるまでの時間(秒)

constexpr float KEY_PRESS_CYCLE    = 0.6f;     //!< キーの「押す → 戻す」1回の時間(秒)
constexpr float CONTROLS_SHOW_TIME = 15.0f;    //!< 画面左上の操作方法を出しておく時間(秒)
constexpr float CONTROLS_FADE_TIME = 1.0f;     //!< 操作方法が消えるまでの時間(秒)

constexpr float READY_POP_TIME    = 0.25f;    //!< 投げられるようになった時に [E] を大きく出す時間(秒)
constexpr float GO_TIME           = 0.9f;     //!< 「GO!」を出す時間(秒)
constexpr float HURRY_BANNER_TIME = 2.5f;     //!< 「あと30秒!」の帯を出す時間(秒)

//! 読み込むキーの画像 (data/Game/Image/Key/Key_<名前>.png と Key_<名前>_Down.png)
//! 新しいキーの画像は tools/KeyImage/make_key_images.ps1 で作れる
const char* const KEY_NAMES[] = {"E", "W", "A", "S", "D", "Space", "Shift", "Q"};

constexpr float ENDURE_SHOW_TIME = 1.2f;    //!< 「こらえた!」(忍者のきあいのハチマキ)を出す時間(秒)
}    // namespace

//===========================================================================
// 初期化・終了
//===========================================================================
void HUD::Init()
{
    scale_ = std::min(WINDOW_W / 1280.0f, WINDOW_H / 720.0f);

    heart_       = LoadGraph("data/Game/Image/Heart.png");
    heart_empty_ = LoadGraph("data/Game/Image/HeartBlack.png");

    keys_.clear();
    for(const char* name : KEY_NAMES) {
        const std::string base = std::string("data/Game/Image/Key/Key_") + name;
        keys_[name]            = {LoadGraph((base + ".png").c_str()), LoadGraph((base + "_Down.png").c_str())};
    }

    font_label_  = CreateUtf8Font(static_cast<int>(px(34)), 9, 3);
    font_name_   = CreateUtf8Font(static_cast<int>(px(20)), 7, 2);
    font_hp_     = CreateUtf8Font(static_cast<int>(px(40)), 9, 3);
    font_retire_ = CreateUtf8Font(static_cast<int>(px(36)), 9, 3);
    font_marker_ = CreateUtf8Font(static_cast<int>(px(24)), 9, 3);
    font_small_  = CreateUtf8Font(static_cast<int>(px(17)), 6, 2);
    font_timer_  = CreateUtf8Font(static_cast<int>(px(44)), 9, 3);
    font_big_    = CreateUtf8Font(static_cast<int>(px(160)), 9, 6);
    font_banner_ = CreateUtf8Font(static_cast<int>(px(88)), 9, 5);
    font_sub_    = CreateUtf8Font(static_cast<int>(px(40)), 9, 3);

    states_.clear();
    time_ = 0.0f;
}

void HUD::Exit()
{
    DeleteHandle(heart_, false);
    DeleteHandle(heart_empty_, false);
    for(auto& [name, key] : keys_) {
        DeleteHandle(key.up_, false);
        DeleteHandle(key.down_, false);
    }
    keys_.clear();
    for(int* font : {&font_label_, &font_name_, &font_hp_, &font_retire_, &font_marker_, &font_small_, &font_timer_, &font_big_, &font_banner_, &font_sub_}) {
        DeleteHandle(*font, true);
    }
}

//===========================================================================
// 更新(演出)
//===========================================================================
void HUD::Update(float delta_time)
{
    time_ += delta_time;

    for(auto& character : getCharacters()) {
        auto hp = character->GetComponent<ComponentHitPoints>();
        if(!hp) {
            continue;
        }
        const float current = std::max(hp->GetHitPoints(), 0.0f);
        const float max_hp  = std::max(hp->GetMaxHitPoints(), 1.0f);

        PanelState& state = states_[character->GetSlot()];
        if(state.last_hp_ < 0.0f) {
            state.last_hp_  = current;
            state.trail_hp_ = current;
        }

        // 体力が減った：枠を揺らして赤く光らせ、減った分のバーは少し待ってから減らす
        if(current < state.last_hp_) {
            state.shake_      = SHAKE_TIME;
            state.flash_      = FLASH_TIME;
            state.trail_wait_ = TRAIL_WAIT;
        }
        state.last_hp_ = current;

        state.shake_ = std::max(state.shake_ - delta_time, 0.0f);
        state.flash_ = std::max(state.flash_ - delta_time, 0.0f);

        if(state.trail_wait_ > 0.0f) {
            state.trail_wait_ -= delta_time;
        }
        else {
            // 1秒で最大体力の半分の速さで追いつく
            state.trail_hp_ = std::max(state.trail_hp_ - max_hp * 0.5f * delta_time, current);
        }
        // 回復した時はすぐに合わせる
        state.trail_hp_ = std::max(state.trail_hp_, current);

        // 投げられるようになった瞬間に [E] を大きく出す(持ち上げゲージから切り替わったのが分かるように)
        if(auto state_machine = character->GetComponent<ComponentStateMachine>()) {
            const bool ready = state_machine->CanThrow();
            if(ready && !state.was_ready_) {
                state.ready_pop_ = READY_POP_TIME;
            }
            state.was_ready_ = ready;
        }
        state.ready_pop_ = std::max(state.ready_pop_ - delta_time, 0.0f);
    }
}

//===========================================================================
// 描画
//===========================================================================
void HUD::Draw(const Frame& frame)
{
    auto characters = getCharacters();

    // キャラクターの周り(決着後は消して、勝敗の表示を見やすくする)
    if(frame.phase_ != Phase::Result) {
        drawMarkers(characters);
        drawLiftGauges(characters);
        if(frame.phase_ == Phase::Playing) {
            drawPrompts(characters);
        }
        drawOffscreenArrows(characters);
        drawControls();
    }

    drawPanels(characters, frame);
    drawTimer(frame);

    switch(frame.phase_) {
    case Phase::Countdown:
        drawCountdown(frame);
        break;
    case Phase::Playing:
        drawCountdown(frame);    // GO!
        drawTimeWarnings(frame);
        break;
    case Phase::Result:
        drawResult(frame);
        break;
    }

    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

unsigned int HUD::GetSlotColor(int slot)
{
    switch(slot) {
    case 0:
        return GetColor(235, 60, 60);    // 1P 赤
    case 1:
        return GetColor(60, 130, 245);    // 2P 青
    case 2:
        return GetColor(240, 200, 40);    // 3P 黄
    case 3:
        return GetColor(60, 190, 80);    // 4P 緑
    default:
        return GetColor(170, 170, 170);
    }
}

//---------------------------------------------------------------------------
// 画面下：キャラクターごとの枠
//---------------------------------------------------------------------------
void HUD::drawPanels(const std::vector<PlayerPtr>& characters, const Frame& frame)
{
    if(characters.empty()) {
        return;
    }

    const float count  = static_cast<float>(characters.size());
    const float gap    = 18.0f;
    const float height = 116.0f;    // 下側に体力バーと必殺ゲージ、その右に [Q] を出す場所がある
    // 4人なら 1枠 270。人数が増えたら(デバッグの F7 など)画面に収まるよう細くする
    const float width = std::min(270.0f, (1240.0f - gap * (count - 1.0f)) / count);
    const float total = width * count + gap * (count - 1.0f);
    const float left  = 640.0f - total * 0.5f;
    const float top   = 720.0f - height - 14.0f;

    char buf[32];

    for(size_t i = 0; i < characters.size(); i++) {
        auto&       character = characters[i];
        PanelState& state     = states_[character->GetSlot()];

        auto           hp      = character->GetComponent<ComponentHitPoints>();
        const float    current = hp ? std::max(hp->GetHitPoints(), 0.0f) : 0.0f;
        const float    max_hp  = hp ? std::max(hp->GetMaxHitPoints(), 1.0f) : 1.0f;
        const float    ratio   = current / max_hp;
        const bool     retired = !character->IsAlive() || current <= 0.0f;
        const unsigned color   = retired ? GetColor(110, 110, 110) : GetSlotColor(character->GetSlot());

        // 被弾した直後は左右に揺らす
        float shake = 0.0f;
        if(state.shake_ > 0.0f) {
            shake = sinf(time_ * 90.0f) * 6.0f * (state.shake_ / SHAKE_TIME);
        }

        const float x = px(left + (width + gap) * static_cast<float>(i) + shake);
        const float y = px(top);
        const float w = px(width);
        const float h = px(height);
        const float r = px(14.0f);

        // 背景(半透明)
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, retired ? 200 : 170);
        DrawRoundRectAA(x, y, x + w, y + h, r, r, 16, retired ? GetColor(40, 40, 40) : GetColor(18, 22, 40), TRUE);

        // 被弾した直後は赤く光る
        if(state.flash_ > 0.0f) {
            SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(150.0f * state.flash_ / FLASH_TIME));
            DrawRoundRectAA(x, y, x + w, y + h, r, r, 16, GetColor(255, 40, 40), TRUE);
        }
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

        // 枠線(枠の番号の色)。操作しているキャラクターは太くする
        DrawRoundRectAA(x, y, x + w, y + h, r, r, 16, color, FALSE, px(character->IsHuman() ? 4.0f : 3.0f));

        // 表示名 "1P" / "CPU1"(枠の左上に重ねる)
        const std::string label = character->GetLabel();
        drawText(x + px(10), y - px(24), label.c_str(), color, font_label_);

        // キャラクター名
        drawText(x + px(14), y + px(22), character->GetCharacterStatus().name_, GetColor(255, 255, 255), font_name_);

        // ハート：体力が減った分だけ上から消える
        //  減った直後は白く光り、少し待ってから上から順に消えていく(体力バーと同じ動き)
        //  体力が少ない時は鼓動させる
        {
            int img_w = 0;
            int img_h = 0;
            GetGraphSize(heart_, &img_w, &img_h);

            float size = 1.0f;
            if(!retired && ratio <= LOW_HP_RATIO) {
                size += 0.08f * std::max(sinf(time_ * 9.0f), 0.0f);
            }
            const float hw = px(66.0f) * size;
            const float hh = px(60.0f) * size;
            const float cx = x + w - px(48.0f);
            const float cy = y + px(40.0f);    // 枠の高さが変わっても位置は変えない
            const float hx = cx - hw * 0.5f;
            const float hy = cy - hh * 0.5f;

            // ハートの下から low〜high の割合の部分だけを描く
            auto drawHeartPart = [&](float low, float high) {
                if(img_h <= 0 || high <= low) {
                    return;
                }
                const int   src_top    = static_cast<int>(static_cast<float>(img_h) * (1.0f - high));
                const int   src_bottom = static_cast<int>(static_cast<float>(img_h) * (1.0f - low));
                const float dest_top   = hy + hh * (1.0f - high);
                const float dest_bot   = hy + hh * (1.0f - low);
                if(src_bottom > src_top) {
                    DrawRectExtendGraphF(hx, dest_top, hx + hw, dest_bot, 0, src_top, img_w, src_bottom - src_top, heart_, TRUE);
                }
            };

            // 消えた所は、ハートの大きさが分かる程度にうっすら形だけ残す
            SetDrawBlendMode(DX_BLENDMODE_ALPHA, 45);
            DrawExtendGraphF(hx, hy, hx + hw, hy + hh, heart_empty_, TRUE);

            // 今減ったばかりの所は白く光らせる(この部分が上から少しずつ消えていく)
            const float trail = std::clamp(state.trail_hp_ / max_hp, 0.0f, 1.0f);
            if(trail > ratio) {
                SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
                drawHeartPart(ratio, trail);
                SetDrawBlendMode(DX_BLENDMODE_ADD, 255);
                drawHeartPart(ratio, trail);
            }

            // 残っている体力
            SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
            drawHeartPart(0.0f, ratio);
        }

        // 体力の数字(ハートの左)。脱落したら数字の代わりに「脱落」を出す
        if(retired) {
            const char* text = u8"脱落";
            drawText(x + w - px(92.0f) - textWidth(text, font_retire_), y + px(16), text, GetColor(235, 70, 200), font_retire_);
        }
        else {
            snprintf(buf, sizeof(buf), "%d", static_cast<int>(ceilf(current)));
            const unsigned hp_color = ratio <= LOW_HP_RATIO ? GetColor(255, 90, 80) : GetColor(255, 255, 255);
            drawText(x + w - px(92.0f) - textWidth(buf, font_hp_), y + px(14), buf, hp_color, font_hp_);
        }

        // 体力バー(枠の下側)。減った分は白く残してから遅れて減らす
        {
            const float bx = x + px(14.0f);
            const float by = y + px(78.0f);
            const float bw = w - px(76.0f);    // 右端は必殺ゲージの [Q] を出す場所として空けておく
            const float bh = px(8.0f);
            DrawBoxAA(bx, by, bx + bw, by + bh, GetColor(10, 10, 10), TRUE);
            const float trail = std::clamp(state.trail_hp_ / max_hp, 0.0f, 1.0f);
            if(trail > ratio) {
                DrawBoxAA(bx, by, bx + bw * trail, by + bh, GetColor(255, 255, 255), TRUE);
            }
            if(ratio > 0.0f) {
                DrawBoxAA(bx, by, bx + bw * ratio, by + bh, HpColor(ratio), TRUE);
            }
        }

        // 必殺ゲージ(体力バーの下)。満タンになると光り、操作しているキャラクターはゲージの右端に [Q] を点滅させる
        if(!retired) {
            drawSpecialGauge(character, x + px(14.0f), y + px(94.0f), w - px(76.0f), px(8.0f), frame);
        }

        // 決着：勝者の枠は金色に光らせ、それ以外は暗くする
        if(frame.phase_ == Phase::Result && frame.result_) {
            if(frame.result_->IsWinner(character->GetSlot())) {
                const float glow = 0.5f + 0.5f * sinf(time_ * 6.0f);
                SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(120.0f + 135.0f * glow));
                DrawRoundRectAA(x - px(4), y - px(4), x + w + px(4), y + h + px(4), r + px(4), r + px(4), 16, GetColor(255, 200, 60), FALSE, px(5.0f));
                SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
                drawText(x + w - px(84.0f), y - px(24), "WIN", GetColor(255, 200, 60), font_label_);
            }
            else {
                SetDrawBlendMode(DX_BLENDMODE_ALPHA, 130);
                DrawRoundRectAA(x, y, x + w, y + h, r, r, 16, GetColor(0, 0, 0), TRUE);
                SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
            }
        }
    }
}

//---------------------------------------------------------------------------
// 必殺ゲージ(画面下の枠の中)
//  溜まっている間は水色、満タンになると金色に光る
//  操作しているキャラクターは、満タンの時にゲージの右端に [Q] を「押す → 戻す」で点滅させる
//  ※必殺技の中身はまだ無い(ToDo B2)。[Q] を押しても今は何も起きない
//---------------------------------------------------------------------------
void HUD::drawSpecialGauge(const PlayerPtr& character, float x, float y, float width, float height, const Frame& frame)
{
    auto gauge = character->GetComponent<ComponentMagicPoint>();
    if(!gauge) {
        return;
    }
    const float ratio = gauge->GetRatio();
    const bool  full  = gauge->IsFull();
    const float r     = height * 0.5f;

    // 下地
    DrawRoundRectAA(x - px(2), y - px(2), x + width + px(2), y + height + px(2), r + px(2), r + px(2), 8, GetColor(0, 0, 0), TRUE);
    DrawRoundRectAA(x, y, x + width, y + height, r, r, 8, GetColor(45, 45, 60), TRUE);

    // 溜まった分
    if(ratio > 0.0f) {
        unsigned color = GetColor(90, 190, 255);
        if(full) {
            // 満タン：金色と白の間で明滅させる
            const float glow = 0.5f + 0.5f * sinf(time_ * 8.0f);
            color            = GetColor(255, static_cast<int>(190.0f + 65.0f * glow), static_cast<int>(40.0f + 200.0f * glow));
        }
        const float fill = std::max(width * ratio, height);    // 少しだけ溜まった時も丸い形が崩れないようにする
        DrawRoundRectAA(x, y, x + fill, y + height, r, r, 8, color, TRUE);
    }

    if(!full) {
        return;
    }

    // 満タン：ゲージの周りを光らせる
    {
        const float glow = 0.5f + 0.5f * sinf(time_ * 8.0f);
        SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(60.0f + 100.0f * glow));
        DrawRoundRectAA(x - px(4), y - px(4), x + width + px(4), y + height + px(4), r + px(4), r + px(4), 8, GetColor(255, 200, 60), FALSE, px(3.0f));
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    }

    // 操作しているキャラクターには、押すキー [Q] をゲージの右端(体力バーと必殺ゲージの右に空けた場所)に点滅させる(決着後は出さない)
    if(character->IsHuman() && frame.phase_ == Phase::Playing && character->GetComponent<ComponentPlayerState>()) {
        const bool pressed = isKeyPressPhase();
        // 体力バーと必殺ゲージの右に空けた場所の中に収める(枠線に重ならないように)
        drawKey("Q", x + width + px(26.0f), y + height * 0.5f - px(8.0f), px(pressed ? 36.0f : 40.0f), pressed);
    }
}

//---------------------------------------------------------------------------
// キャラクターの頭上：1P / CPU1 と下向きの矢印
//---------------------------------------------------------------------------
void HUD::drawMarkers(const std::vector<PlayerPtr>& characters)
{
    for(auto& character : characters) {
        if(!character->IsAlive()) {
            continue;
        }

        float height = 22.0f;
        if(auto mover = character->GetComponent<ComponentCharacterPhysics>()) {
            height = mover->GetHeight();
        }
        const float3 head   = character->GetTranslate() + float3(0.0f, height + 4.0f, 0.0f);
        const VECTOR screen = ConvWorldPosToScreenPos(VGet(head.x, head.y, head.z));
        // カメラの後ろ・画面の外なら描かない(画面の外のキャラクターは drawOffscreenArrows で矢印を出す)
        if(screen.z <= 0.0f || screen.z >= 1.0f || screen.x < 0.0f || screen.x > static_cast<float>(WINDOW_W) || screen.y < 0.0f ||
           screen.y > static_cast<float>(WINDOW_H)) {
            continue;
        }

        const unsigned color = GetSlotColor(character->GetSlot());
        // 操作しているキャラクターは上下にゆらして目立たせる
        const float bob = character->IsHuman() ? sinf(time_ * 5.0f) * px(3.0f) : 0.0f;

        // 矢印(先端がキャラクターの頭上)
        const float tip_x = screen.x;
        const float tip_y = screen.y + bob;
        const float aw    = px(character->IsHuman() ? 11.0f : 8.0f);
        const float ah    = px(character->IsHuman() ? 12.0f : 9.0f);
        DrawTriangleAA(tip_x - aw - px(2), tip_y - ah - px(2), tip_x + aw + px(2), tip_y - ah - px(2), tip_x, tip_y + px(3), GetColor(0, 0, 0), TRUE);
        DrawTriangleAA(tip_x - aw, tip_y - ah, tip_x + aw, tip_y - ah, tip_x, tip_y, color, TRUE);

        // 表示名
        const std::string label = character->GetLabel();
        const float       tw    = textWidth(label.c_str(), font_marker_);
        drawText(tip_x - tw * 0.5f, tip_y - ah - px(30), label.c_str(), color, font_marker_);

        // 忍者のきあいのハチマキで耐えた：表示名の上に「こらえた!」を浮かび上がらせる
        const float endure = character->GetTimeSinceEndure();
        if(endure < ENDURE_SHOW_TIME) {
            const float t     = endure / ENDURE_SHOW_TIME;    // 0 → 1
            const int   alpha = static_cast<int>(255.0f * std::min((1.0f - t) * 3.0f, 1.0f));
            const char* text  = u8"こらえた!";
            const float ew    = textWidth(text, font_marker_);
            SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
            drawText(tip_x - ew * 0.5f, tip_y - ah - px(62.0f) - px(20.0f) * t, text, GetColor(255, 230, 80), font_marker_);
            SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
        }
    }
}

//---------------------------------------------------------------------------
// 操作の案内：押すキーの画像だけを出す(文字は出さない)
//  掴める物に触れている時：その物の上に [E]
//  持っている時          ：頭上の表示名の右に [E]
//---------------------------------------------------------------------------
void HUD::drawPrompts(const std::vector<PlayerPtr>& characters)
{
    for(auto& character : characters) {
        // 案内は人間が操作しているキャラクターだけ
        if(!character->IsHuman() || !character->IsAlive() || !character->GetComponent<ComponentPlayerState>()) {
            continue;
        }
        auto state_machine = character->GetComponent<ComponentStateMachine>();
        if(!state_machine) {
            continue;
        }
        if(state_machine->CanThrow()) {
            // 持っている：頭上の表示名の右に [E](投げられる)。投げられるようになった瞬間は大きく出す
            float x = 0.0f;
            float y = 0.0f;
            if(getHeadSidePos(character, x, y)) {
                const float pop    = states_[character->GetSlot()].ready_pop_ / READY_POP_TIME;    // 1 → 0
                const float height = px(isKeyPressPhase() ? 40.0f : 46.0f) * (1.0f + 0.6f * pop);
                drawKey("E", x, y, height, isKeyPressPhase());
            }
        }
        else if(state_machine->CanStartGrab()) {
            // 掴める物に触れている：その物の上に [E](持ち上げられる)
            if(auto target = state_machine->GetGrabCandidate()) {
                const float3 pos    = target->GetTranslate();
                const VECTOR screen = ConvWorldPosToScreenPos(VGet(pos.x, pos.y, pos.z));
                if(screen.z > 0.0f && screen.z < 1.0f) {
                    // 押した形の時は少し縮めて、「押す → 戻す」の動きを分かりやすくする
                    drawKey("E", screen.x, screen.y - px(52.0f), px(isKeyPressPhase() ? 50.0f : 58.0f), isKeyPressPhase());
                }
            }
        }
    }
}

float HUD::drawKey(const std::string& key, float x, float y, float height, bool pressed, int alpha)
{
    auto it = keys_.find(key);
    if(it == keys_.end()) {
        return 0.0f;
    }
    const int image = pressed ? it->second.down_ : it->second.up_;
    if(image == -1) {
        return 0.0f;
    }

    int img_w = 0;
    int img_h = 0;
    GetGraphSize(image, &img_w, &img_h);
    if(img_h <= 0) {
        return 0.0f;
    }
    const float width = height * static_cast<float>(img_w) / static_cast<float>(img_h);

    SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
    DrawExtendGraphF(x - width * 0.5f, y - height * 0.5f, x + width * 0.5f, y + height * 0.5f, image, TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    return width;
}

bool HUD::isKeyPressPhase() const
{
    return fmodf(time_, KEY_PRESS_CYCLE) >= KEY_PRESS_CYCLE * 0.5f;
}

//---------------------------------------------------------------------------
// 画面左上：操作方法
//---------------------------------------------------------------------------
void HUD::drawControls()
{
    // 試合開始からしばらくしたら消す(慣れた人には邪魔になるため)
    const float remain = CONTROLS_SHOW_TIME - time_;
    if(remain <= 0.0f) {
        return;
    }
    const int alpha = static_cast<int>(255.0f * std::min(remain / CONTROLS_FADE_TIME, 1.0f));

    // 1行目: [W][A][S][D] 移動   [Space] ジャンプ   [E] つかむ・なげる
    // 2行目: [Shift] 回避   [Q] 必殺技
    // (1行に並べると画面上の残り時間に重なるため、2行に分ける)
    struct Entry
    {
        std::vector<const char*> keys;
        const char*              text;
    };
    const std::vector<std::vector<Entry>> rows = {
        {
         {{"W", "A", "S", "D"}, u8"移動"},
         {{"Space"}, u8"ジャンプ"},
         {{"E"}, u8"つかむ・なげる"},
         },
        {
         {{"Shift"}, u8"回避"},
         {{"Q"}, u8"必殺技"},
         },
    };

    const float key_h   = px(34.0f);
    const float row_gap = px(42.0f);
    const float left    = px(24.0f);
    const float top     = px(40.0f);

    // キーの画像の幅(高さ key_h に合わせた時)
    auto keyWidth = [&](const char* key) {
        auto it = keys_.find(key);
        if(it == keys_.end() || it->second.up_ == -1) {
            return 0.0f;
        }
        int w = 0, h = 0;
        GetGraphSize(it->second.up_, &w, &h);
        return key_h * static_cast<float>(w) / static_cast<float>(std::max(h, 1));
    };

    // 背景(一番長い行に合わせる)
    float total = 0.0f;
    for(auto& row : rows) {
        float row_width = 0.0f;
        for(auto& entry : row) {
            for(const char* key : entry.keys) {
                row_width += keyWidth(key) + px(2.0f);
            }
            row_width += px(6.0f) + textWidth(entry.text, font_small_) + px(22.0f);
        }
        total = std::max(total, row_width);
    }
    const float bottom = top + row_gap * static_cast<float>(rows.size() - 1);
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha * 140 / 255);
    DrawRoundRectAA(left - px(10), top - key_h * 0.5f - px(8), left + total, bottom + key_h * 0.5f + px(8), px(10), px(10), 8, GetColor(0, 0, 0), TRUE);

    for(size_t r = 0; r < rows.size(); r++) {
        const float y = top + row_gap * static_cast<float>(r);
        float       x = left;
        for(auto& entry : rows[r]) {
            for(const char* key : entry.keys) {
                const float width = keyWidth(key);
                drawKey(key, x + width * 0.5f, y, key_h, false, alpha);
                x += width + px(2.0f);
            }
            x += px(6.0f);
            SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
            drawText(x, y - px(11.0f), entry.text, GetColor(255, 255, 255), font_small_);
            x += textWidth(entry.text, font_small_) + px(22.0f);
        }
    }
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

//---------------------------------------------------------------------------
// 持ち上げゲージ：持ち上げている間、[E] が出る場所に円のゲージを溜める
//  満タンになると [E](投げられる)に切り替わる
//---------------------------------------------------------------------------
void HUD::drawLiftGauges(const std::vector<PlayerPtr>& characters)
{
    for(auto& character : characters) {
        if(!character->IsAlive()) {
            continue;
        }
        auto grab = character->GetComponent<ComponentStateGrab>();
        if(!grab) {
            continue;
        }
        float x = 0.0f;
        float y = 0.0f;
        if(!getHeadSidePos(character, x, y)) {
            continue;
        }

        const float    progress = grab->GetProgress();
        const unsigned color    = GetSlotColor(character->GetSlot());
        // 操作しているキャラクターは大きく、CPU は小さく(CPU がもうすぐ投げてくることも分かる)
        const float radius    = px(character->IsHuman() ? 19.0f : 13.0f);
        const float thickness = px(character->IsHuman() ? 7.0f : 5.0f);

        // 下地(暗い輪)→ 溜まった分(枠の色)
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, 170);
        DrawCircleAA(x, y, radius + thickness * 0.5f + px(2.0f), 32, GetColor(0, 0, 0), TRUE);
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
        drawRing(x, y, radius, thickness, 1.0f, GetColor(70, 70, 80));
        drawRing(x, y, radius, thickness, progress, color);
    }
}

//---------------------------------------------------------------------------
// 画面外のキャラクター：画面の端にその方向を指す矢印と表示名
//---------------------------------------------------------------------------
void HUD::drawOffscreenArrows(const std::vector<PlayerPtr>& characters)
{
    const float screen_w = static_cast<float>(WINDOW_W);
    const float screen_h = static_cast<float>(WINDOW_H);

    // 矢印を置く範囲(画面の端から少し内側。下は体力の枠の上まで)
    const float left   = px(46.0f);
    const float right  = screen_w - px(46.0f);
    const float top    = px(70.0f);
    const float bottom = screen_h - px(150.0f);
    const float cx     = (left + right) * 0.5f;
    const float cy     = (top + bottom) * 0.5f;

    for(auto& character : characters) {
        if(!character->IsAlive()) {
            continue;
        }

        float height = 22.0f;
        if(auto mover = character->GetComponent<ComponentCharacterPhysics>()) {
            height = mover->GetHeight();
        }
        const float3 center = character->GetTranslate() + float3(0.0f, height * 0.5f, 0.0f);
        const VECTOR screen = ConvWorldPosToScreenPos(VGet(center.x, center.y, center.z));
        const bool   front  = screen.z > 0.0f && screen.z < 1.0f;

        // 画面に映っていれば出さない
        if(front && screen.x >= 0.0f && screen.x <= screen_w && screen.y >= 0.0f && screen.y <= screen_h) {
            continue;
        }

        // 画面の中心から見たキャラクターの方向
        float dx = 0.0f;
        float dy = 0.0f;
        if(front) {
            dx = screen.x - cx;
            dy = screen.y - cy;
        }
        else {
            // カメラの後ろにいる時は、カメラの右・上方向で左右上下を決める
            const VECTOR cam     = GetCameraPosition();
            const VECTOR to      = VSub(VGet(center.x, center.y, center.z), cam);
            const VECTOR right_v = GetCameraRightVector();
            const VECTOR up_v    = GetCameraUpVector();
            dx                   = VDot(to, right_v);
            dy                   = -VDot(to, up_v);
        }
        const float len = sqrtf(dx * dx + dy * dy);
        if(len < 0.001f) {
            dx = 0.0f;
            dy = 1.0f;
        }
        else {
            dx /= len;
            dy /= len;
        }

        // 矢印を置く範囲の端との交点
        const float tx = fabsf(dx) > 0.0001f ? (right - cx) / fabsf(dx) : FLT_MAX;
        const float ty = fabsf(dy) > 0.0001f ? (bottom - cy) / fabsf(dy) : FLT_MAX;
        const float t  = std::min(tx, ty);
        const float ax = cx + dx * t;
        const float ay = cy + dy * t;

        const unsigned color = GetSlotColor(character->GetSlot());
        const float    pulse = 1.0f + 0.12f * sinf(time_ * 8.0f);

        // 矢印(三角形。先が画面の外を指す)
        const float tip  = px(18.0f) * pulse;
        const float back = px(10.0f);
        const float half = px(14.0f) * pulse;
        const float nx   = -dy;
        const float ny   = dx;
        const float edge = px(3.0f);
        DrawTriangleAA(ax + dx * (tip + edge),
                       ay + dy * (tip + edge),
                       ax - dx * (back + edge) + nx * (half + edge),
                       ay - dy * (back + edge) + ny * (half + edge),
                       ax - dx * (back + edge) - nx * (half + edge),
                       ay - dy * (back + edge) - ny * (half + edge),
                       GetColor(0, 0, 0),
                       TRUE);
        DrawTriangleAA(ax + dx * tip,
                       ay + dy * tip,
                       ax - dx * back + nx * half,
                       ay - dy * back + ny * half,
                       ax - dx * back - nx * half,
                       ay - dy * back - ny * half,
                       color,
                       TRUE);

        // 表示名(矢印の内側)
        const std::string label = character->GetLabel();
        drawTextCenter(ax - dx * px(40.0f), ay - dy * px(32.0f), label.c_str(), color, font_marker_, 1.0f);
    }
}

//---------------------------------------------------------------------------
// 残り時間(画面上中央)。残り10秒を切ったら赤くして1秒ごとに脈打たせる
//---------------------------------------------------------------------------
void HUD::drawTimer(const Frame& frame)
{
    const int remain = static_cast<int>(ceilf(std::max(frame.remain_time_, 0.0f)));
    char      buf[16];
    snprintf(buf, sizeof(buf), "%d:%02d", remain / 60, remain % 60);

    const bool hurry = frame.phase_ == Phase::Playing && remain <= 10;
    float      scale = 1.0f;
    if(hurry) {
        // 1秒の始めに大きく、すぐ元に戻す
        const float t  = static_cast<float>(remain) - frame.remain_time_;    // 0 → 1
        scale         += 0.25f * std::max(1.0f - t * 4.0f, 0.0f);
    }

    // 背景
    const float x = px(640.0f);
    const float y = px(44.0f);
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 140);
    DrawRoundRectAA(x - px(78.0f), y - px(30.0f), x + px(78.0f), y + px(30.0f), px(12.0f), px(12.0f), 8, GetColor(0, 0, 0), TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

    drawTextCenter(x, y, buf, hurry ? GetColor(255, 80, 70) : GetColor(255, 255, 255), font_timer_, scale);
}

//---------------------------------------------------------------------------
// 開始の演出：3, 2, 1 → GO!
//---------------------------------------------------------------------------
void HUD::drawCountdown(const Frame& frame)
{
    const float x = px(640.0f);
    const float y = px(320.0f);

    if(frame.phase_ == Phase::Countdown) {
        // 画面を少し暗くして、数字に目が行くようにする
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, 70);
        DrawBox(0, 0, WINDOW_W, WINDOW_H, GetColor(0, 0, 0), TRUE);
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

        const int   number = std::max(static_cast<int>(ceilf(frame.countdown_)), 1);
        const float t      = static_cast<float>(number) - frame.countdown_;    // その数字が出てからの時間 0 → 1

        // 大きく出てすぐ縮み、最後に薄くなる
        const float in    = std::min(t * 5.0f, 1.0f);
        const float scale = 1.0f + 0.8f * (1.0f - in) * (1.0f - in);
        const int   alpha = t < 0.75f ? 255 : static_cast<int>(255.0f * (1.0f - (t - 0.75f) / 0.25f));

        static const unsigned colors[] = {GetColor(235, 60, 60), GetColor(240, 200, 40), GetColor(60, 130, 245)};    // 1 赤・2 黄・3 青
        char                  buf[8];
        snprintf(buf, sizeof(buf), "%d", number);

        drawTextCenter(x, y - px(150.0f), "READY?", GetColor(255, 255, 255), font_sub_, 1.0f, GetColor(0, 0, 0));
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
        drawTextCenter(x, y, buf, colors[std::clamp(number - 1, 0, 2)], font_big_, scale, GetColor(0, 0, 0));
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
        return;
    }

    // GO!(試合開始から少しの間)
    const float t = frame.play_time_;
    if(t < GO_TIME) {
        const float in    = std::min(t / 0.15f, 1.0f);
        const float scale = 2.0f - in;
        const float fade  = GO_TIME - 0.3f;
        const int   alpha = t < fade ? 255 : static_cast<int>(255.0f * (1.0f - (t - fade) / 0.3f));
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
        drawTextCenter(x, y, "GO!", GetColor(255, 210, 40), font_banner_, scale, GetColor(0, 0, 0));
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    }
}

//---------------------------------------------------------------------------
// 残り時間の演出：残り30秒で「あと30秒!」の帯、残り10秒からは中央に大きく数字
//---------------------------------------------------------------------------
void HUD::drawTimeWarnings(const Frame& frame)
{
    const float remain = frame.remain_time_;

    // 「あと30秒!」の帯(右から入ってきて、左へ抜ける)
    const float since30 = 30.0f - remain;
    if(since30 >= 0.0f && since30 < HURRY_BANNER_TIME) {
        const float in     = std::min(since30 / 0.3f, 1.0f);
        const float out    = std::max((since30 - (HURRY_BANNER_TIME - 0.3f)) / 0.3f, 0.0f);
        const float offset = px(1280.0f) * ((1.0f - in) * (1.0f - in) - out * out);
        const float y      = px(190.0f);

        SetDrawBlendMode(DX_BLENDMODE_ALPHA, 170);
        DrawBoxAA(0.0f, y - px(34.0f), static_cast<float>(WINDOW_W), y + px(34.0f), GetColor(0, 0, 0), TRUE);
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
        DrawBoxAA(0.0f, y - px(36.0f), static_cast<float>(WINDOW_W), y - px(33.0f), GetColor(255, 150, 40), TRUE);
        DrawBoxAA(0.0f, y + px(33.0f), static_cast<float>(WINDOW_W), y + px(36.0f), GetColor(255, 150, 40), TRUE);
        drawTextCenter(px(640.0f) + offset, y, u8"あと30秒!", GetColor(255, 170, 50), font_sub_, 1.0f, GetColor(0, 0, 0));
    }

    // 残り10秒：中央に大きく(プレイの邪魔にならないよう半透明)
    if(remain > 0.0f && remain <= 10.0f) {
        const int   number = static_cast<int>(ceilf(remain));
        const float t      = static_cast<float>(number) - remain;    // 0 → 1
        const float scale  = 1.0f + 0.5f * std::max(1.0f - t * 4.0f, 0.0f);
        const int   alpha  = static_cast<int>(150.0f - 90.0f * t);
        char        buf[8];
        snprintf(buf, sizeof(buf), "%d", number);
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
        drawTextCenter(px(640.0f), px(300.0f), buf, GetColor(255, 80, 70), font_big_, scale, GetColor(0, 0, 0));
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    }
}

//---------------------------------------------------------------------------
// 決着の演出：画面を少し暗くし、帯の上に勝者を出して紙吹雪を降らせる
//  (勝者の枠を光らせるのは drawPanels)
//---------------------------------------------------------------------------
void HUD::drawResult(const Frame& frame)
{
    if(!frame.result_) {
        return;
    }
    const MatchResult& result = *frame.result_;
    const float        t      = frame.result_time_;
    const float        sw     = static_cast<float>(WINDOW_W);
    const float        sh     = static_cast<float>(WINDOW_H);

    // 画面を少し暗く
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(90.0f * std::min(t * 3.0f, 1.0f)));
    DrawBox(0, 0, WINDOW_W, WINDOW_H, GetColor(0, 0, 0), TRUE);

    // 紙吹雪(位置は番号と時間から決めるので、状態を持たなくてよい)
    if(t > 0.3f) {
        static const unsigned colors[] = {
            GetColor(235, 60, 60), GetColor(60, 130, 245), GetColor(240, 200, 40), GetColor(60, 190, 80), GetColor(255, 255, 255)};
        auto random = [](int i, float k) {
            const float v = sinf(static_cast<float>(i) * 12.9898f + k * 78.233f) * 43758.5453f;
            return v - floorf(v);
        };
        const float ct = t - 0.3f;
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, 230);
        for(int i = 0; i < 90; i++) {
            const float speed = px(140.0f + 160.0f * random(i, 1.0f));
            const float py    = -px(30.0f) - random(i, 2.0f) * px(400.0f) + ct * speed;
            if(py < -px(20.0f) || py > sh + px(20.0f)) {
                continue;
            }
            const float pxp   = random(i, 3.0f) * sw + sinf(ct * 2.5f + random(i, 4.0f) * 6.28f) * px(30.0f);
            const float angle = ct * (3.0f + 5.0f * random(i, 5.0f));
            const float hw    = px(5.0f);
            const float hh    = px(9.0f) * fabsf(cosf(angle * 0.7f)) + px(1.0f);    // くるくる回って見えるよう縦の長さを変える
            const float c     = cosf(angle);
            const float s     = sinf(angle);
            auto        pt    = [&](float lx, float ly, float& ox, float& oy) {
                ox = pxp + lx * c - ly * s;
                oy = py + lx * s + ly * c;
            };
            float x1, y1, x2, y2, x3, y3, x4, y4;
            pt(-hw, -hh, x1, y1);
            pt(hw, -hh, x2, y2);
            pt(hw, hh, x3, y3);
            pt(-hw, hh, x4, y4);
            DrawQuadrangleAA(x1, y1, x2, y2, x3, y3, x4, y4, colors[i % 5], TRUE);
        }
    }
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

    // 帯(中央から左右に広がる)
    const float cy     = px(320.0f);
    const float open   = std::min(t / 0.3f, 1.0f);
    const float band_w = sw * (1.0f - (1.0f - open) * (1.0f - open));
    const float band_h = px(84.0f);
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 200);
    DrawBoxAA(sw * 0.5f - band_w * 0.5f, cy - band_h, sw * 0.5f + band_w * 0.5f, cy + band_h, GetColor(0, 0, 0), TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    const unsigned gold = GetColor(255, 200, 60);
    DrawBoxAA(sw * 0.5f - band_w * 0.5f, cy - band_h - px(4.0f), sw * 0.5f + band_w * 0.5f, cy - band_h, gold, TRUE);
    DrawBoxAA(sw * 0.5f - band_w * 0.5f, cy + band_h, sw * 0.5f + band_w * 0.5f, cy + band_h + px(4.0f), gold, TRUE);

    // 時間切れで決着した時は、その理由を帯の上に出す
    if(result.reason_ == MatchResult::Reason::TimeUp) {
        drawTextCenter(px(640.0f), cy - band_h - px(44.0f), "TIME UP", GetColor(255, 255, 255), font_sub_, 1.0f, GetColor(0, 0, 0));
    }

    // 勝者 例: "1P WIN!" / "CPU1 & CPU3 WIN!"(1人なら枠の色、同列1位なら金色)
    if(t > 0.2f) {
        std::string text;
        for(auto& winner : result.winners_) {
            if(!text.empty()) {
                text += " & ";
            }
            text += winner.label_;
        }
        // ※勝者がいないのは、試合開始直後に全員が同時に倒れた時だけ
        text = text.empty() ? std::string("DRAW") : text + " WIN!";

        const unsigned color = result.winners_.size() == 1 ? GetSlotColor(result.winners_[0].slot_) : gold;
        const float    in    = std::min((t - 0.2f) / 0.2f, 1.0f);
        const float    scale = 1.0f + 1.2f * (1.0f - in) * (1.0f - in);
        drawTextCenter(px(640.0f), cy - px(14.0f), text.c_str(), color, font_banner_, scale, GetColor(255, 255, 255));

        // 操作プレイヤーの勝ち負け(人間が1人の間の仮表示。ゲームセット画面 A11 で見直す)
        const bool human_win = std::any_of(result.winners_.begin(), result.winners_.end(), [](const MatchResult::Winner& w) { return w.is_human_; });
        drawTextCenter(
            px(640.0f), cy + px(54.0f), human_win ? "YOU WIN!" : "YOU LOSE...", human_win ? gold : GetColor(140, 170, 255), font_sub_, 1.0f, GetColor(0, 0, 0));
    }
}

bool HUD::getHeadSidePos(const PlayerPtr& character, float& x, float& y) const
{
    float height = 22.0f;
    if(auto mover = character->GetComponent<ComponentCharacterPhysics>()) {
        height = mover->GetHeight();
    }
    const float3 head   = character->GetTranslate() + float3(0.0f, height + 4.0f, 0.0f);
    const VECTOR screen = ConvWorldPosToScreenPos(VGet(head.x, head.y, head.z));
    if(screen.z <= 0.0f || screen.z >= 1.0f) {
        return false;
    }
    x = screen.x + px(58.0f);
    y = screen.y - px(30.0f);
    return true;
}

void HUD::drawRing(float x, float y, float radius, float thickness, float progress, unsigned int color)
{
    progress = std::clamp(progress, 0.0f, 1.0f);
    if(progress <= 0.0f) {
        return;
    }
    constexpr int SEGMENTS = 48;
    const int     count    = std::max(static_cast<int>(ceilf(SEGMENTS * progress)), 1);
    const float   inner    = radius - thickness * 0.5f;
    const float   outer    = radius + thickness * 0.5f;
    for(int i = 0; i < count; i++) {
        // 12時の位置から時計回り
        const float a0 = -DX_PI_F * 0.5f + DX_TWO_PI_F * progress * static_cast<float>(i) / static_cast<float>(count);
        const float a1 = -DX_PI_F * 0.5f + DX_TWO_PI_F * progress * static_cast<float>(i + 1) / static_cast<float>(count);
        DrawQuadrangleAA(x + cosf(a0) * outer,
                         y + sinf(a0) * outer,
                         x + cosf(a1) * outer,
                         y + sinf(a1) * outer,
                         x + cosf(a1) * inner,
                         y + sinf(a1) * inner,
                         x + cosf(a0) * inner,
                         y + sinf(a0) * inner,
                         color,
                         TRUE);
    }
}

void HUD::drawTextCenter(float x, float y, const char* text, unsigned int color, int font, float scale, unsigned int edge_color)
{
    const float w = textWidth(text, font) * scale;
    const float h = static_cast<float>(GetFontSizeToHandle(font)) * scale;
    DrawExtendStringFToHandle(x - w * 0.5f, y - h * 0.5f, scale, scale, text, color, font, edge_color);
}

//===========================================================================
// 共通
//===========================================================================
void HUD::drawText(float x, float y, const char* text, unsigned int color, int font, unsigned int edge_color)
{
    DrawStringFToHandle(x, y, text, color, font, edge_color);
}

float HUD::textWidth(const char* text, int font) const
{
    return static_cast<float>(GetDrawStringWidthToHandle(text, static_cast<int>(strlen(text)), font));
}

std::vector<PlayerPtr> HUD::getCharacters()
{
    std::vector<PlayerPtr> result;
    for(auto& character : Scene::Object::GetArray<Player>()) {
        // 参加枠の無いキャラクター(GUIから作った物など)は表示しない
        if(character->GetSlot() >= 0) {
            result.push_back(character);
        }
    }
    std::sort(result.begin(), result.end(), [](const PlayerPtr& a, const PlayerPtr& b) { return a->GetSlot() < b->GetSlot(); });
    return result;
}

}    // namespace PoittersPoint
