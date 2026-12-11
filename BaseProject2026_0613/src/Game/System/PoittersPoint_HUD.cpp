//---------------------------------------------------------------------------
//! @file   PoittersPoint_HUD.cpp
//! @brief  試合中の画面表示(HUD)
//---------------------------------------------------------------------------
#include "PoittersPoint_HUD.h"
#include "Game/Object/PoittersPoint_Player.h"

#include <Game/Component/ComponentCharacterPhysics.h>
#include <Game/Component/ComponentHitPoints.h>
#include <Game/Component/ComponentPlayerState.h>
#include <Game/Component/ComponentStateMachine.h>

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

constexpr float LOW_HP_RATIO = 0.3f;    //!< この割合以下で「体力が少ない」演出をする
constexpr float SHAKE_TIME   = 0.35f;   //!< 被弾した時に枠が揺れる時間(秒)
constexpr float FLASH_TIME   = 0.4f;    //!< 被弾した時に枠が赤く光る時間(秒)
constexpr float TRAIL_WAIT   = 0.4f;    //!< 遅れて減る体力バー・ハートが減り始めるまでの時間(秒)

constexpr float KEY_PRESS_CYCLE    = 0.6f;     //!< キーの「押す → 戻す」1回の時間(秒)
constexpr float CONTROLS_SHOW_TIME = 15.0f;    //!< 画面左上の操作方法を出しておく時間(秒)
constexpr float CONTROLS_FADE_TIME = 1.0f;     //!< 操作方法が消えるまでの時間(秒)

//! 読み込むキーの画像 (data/Game/Image/Key/Key_<名前>.png と Key_<名前>_Down.png)
//! 新しいキーの画像は tools/KeyImage/make_key_images.ps1 で作れる
const char* const KEY_NAMES[] = {"E", "W", "A", "S", "D", "Space"};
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
    for(int* font : {&font_label_, &font_name_, &font_hp_, &font_retire_, &font_marker_, &font_small_}) {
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
    }
}

//===========================================================================
// 描画
//===========================================================================
void HUD::Draw(bool in_match)
{
    auto characters = getCharacters();

    if(in_match) {
        drawMarkers(characters);
        drawPrompts(characters);
        drawControls();
    }
    drawPanels(characters);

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
void HUD::drawPanels(const std::vector<PlayerPtr>& characters)
{
    if(characters.empty()) {
        return;
    }

    const float count  = static_cast<float>(characters.size());
    const float gap    = 18.0f;
    const float height = 92.0f;
    // 4人なら 1枠 270。人数が増えたら(デバッグの F7 など)画面に収まるよう細くする
    const float width  = std::min(270.0f, (1240.0f - gap * (count - 1.0f)) / count);
    const float total  = width * count + gap * (count - 1.0f);
    const float left   = 640.0f - total * 0.5f;
    const float top    = 720.0f - height - 14.0f;

    char buf[32];

    for(size_t i = 0; i < characters.size(); i++) {
        auto&       character = characters[i];
        PanelState& state     = states_[character->GetSlot()];

        auto        hp       = character->GetComponent<ComponentHitPoints>();
        const float current  = hp ? std::max(hp->GetHitPoints(), 0.0f) : 0.0f;
        const float max_hp   = hp ? std::max(hp->GetMaxHitPoints(), 1.0f) : 1.0f;
        const float ratio    = current / max_hp;
        const bool  retired  = !character->IsAlive() || current <= 0.0f;
        const unsigned color = retired ? GetColor(110, 110, 110) : GetSlotColor(character->GetSlot());

        // 被弾した直後は左右に揺らす
        float shake = 0.0f;
        if(state.shake_ > 0.0f) {
            shake = sinf(time_ * 90.0f) * 6.0f * (state.shake_ / SHAKE_TIME);
        }

        const float x  = px(left + (width + gap) * static_cast<float>(i) + shake);
        const float y  = px(top);
        const float w  = px(width);
        const float h  = px(height);
        const float r  = px(14.0f);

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
            const float cy = y + h * 0.5f - px(4.0f);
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
            const float by = y + h - px(18.0f);
            const float bw = w - px(28.0f);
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
        // カメラの後ろ・画面の外なら描かない
        if(screen.z <= 0.0f || screen.z >= 1.0f) {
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
            // 持っている：頭上の表示名の右に [E](投げられる)
            float height = 22.0f;
            if(auto mover = character->GetComponent<ComponentCharacterPhysics>()) {
                height = mover->GetHeight();
            }
            const float3 head   = character->GetTranslate() + float3(0.0f, height + 4.0f, 0.0f);
            const VECTOR screen = ConvWorldPosToScreenPos(VGet(head.x, head.y, head.z));
            if(screen.z > 0.0f && screen.z < 1.0f) {
                drawKey("E", screen.x + px(58.0f), screen.y - px(30.0f), px(isKeyPressPhase() ? 40.0f : 46.0f), isKeyPressPhase());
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

    // [W][A][S][D] 移動   [Space] ジャンプ   [E] つかむ・なげる
    struct Entry
    {
        std::vector<const char*> keys;
        const char*              text;
    };
    const Entry entries[] = {
        {{"W", "A", "S", "D"}, u8"移動"},
        {{"Space"}, u8"ジャンプ"},
        {{"E"}, u8"つかむ・なげる"},
    };

    const float key_h = px(34.0f);
    const float y     = px(40.0f);
    float       x     = px(24.0f);

    // 背景
    float total = 0.0f;
    for(auto& entry : entries) {
        for(const char* key : entry.keys) {
            auto it = keys_.find(key);
            if(it != keys_.end() && it->second.up_ != -1) {
                int w = 0, h = 0;
                GetGraphSize(it->second.up_, &w, &h);
                total += key_h * static_cast<float>(w) / static_cast<float>(std::max(h, 1)) + px(2.0f);
            }
        }
        total += px(6.0f) + textWidth(entry.text, font_small_) + px(22.0f);
    }
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha * 140 / 255);
    DrawRoundRectAA(x - px(10), y - key_h * 0.5f - px(8), x + total, y + key_h * 0.5f + px(8), px(10), px(10), 8, GetColor(0, 0, 0), TRUE);

    for(auto& entry : entries) {
        for(const char* key : entry.keys) {
            auto  it    = keys_.find(key);
            float width = 0.0f;
            if(it != keys_.end() && it->second.up_ != -1) {
                int w = 0, h = 0;
                GetGraphSize(it->second.up_, &w, &h);
                width = key_h * static_cast<float>(w) / static_cast<float>(std::max(h, 1));
            }
            drawKey(key, x + width * 0.5f, y, key_h, false, alpha);
            x += width + px(2.0f);
        }
        x += px(6.0f);
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
        drawText(x, y - px(11.0f), entry.text, GetColor(255, 255, 255), font_small_);
        x += textWidth(entry.text, font_small_) + px(22.0f);
    }
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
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
