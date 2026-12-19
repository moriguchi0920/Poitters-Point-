//---------------------------------------------------------------------------
//! @file   PoittersPoint_Option.cpp
//! @brief  オプション(ボリューム・明るさ)
//---------------------------------------------------------------------------
#include "PoittersPoint_Option.h"
#include "PoittersPoint_Font.h"
#include "PoittersPoint_UI.h"
#include "PoittersPoint_UITheme.h"

#include <System/MasterVolume.h>
#include <System/Utils/IniFileLib.h>

#include <algorithm>
#include <string>

namespace PoittersPoint {

namespace {
constexpr const char* SAVE_FOLDER = "data/_save";
constexpr const char* SAVE_FILE   = "_save/Option.ini";    // IniFileLib が先頭に "data/" を付ける
constexpr const char* SECTION     = "Option";

constexpr int   KEY_STEP        = 5;        //!< 左右キー1回で動く量
constexpr float KEY_WAIT_FIRST  = 0.35f;    //!< 左右キーを押し続けた時、連続で動き始めるまでの時間(秒)
constexpr float KEY_WAIT_REPEAT = 0.06f;    //!< 連続で動く間隔(秒)

// 画面(1280x720 基準)
constexpr float PANEL_W = 720.0f;
constexpr float PANEL_H = 440.0f;
constexpr float PANEL_X = (1280.0f - PANEL_W) * 0.5f;
constexpr float PANEL_Y = (720.0f - PANEL_H) * 0.5f;
constexpr float KNOB_R  = 15.0f;    //!< スライダーのつまみの半径

bool IsDown(int key_a, int key_b)
{
    return Input::IsKeyDown(key_a) || Input::IsKeyDown(key_b);
}
bool IsHold(int key_a, int key_b)
{
    return Input::IsKey(key_a) || Input::IsKey(key_b);
}
}    // namespace

//===========================================================================
// 設定の値
//===========================================================================
void Option::Load()
{
    IniFileLib ini(SAVE_FILE);

    // ファイルが無い時(初めて起動した時)は初期値になる
    SetVolume(ini.GetInt(SECTION, "Volume", DEFAULT_VOLUME));
    SetBrightness(ini.GetInt(SECTION, "Brightness", DEFAULT_BRIGHTNESS));
}

void Option::Save()
{
    HelperLib::File::CreateFolder(SAVE_FOLDER);

    const std::string path = std::string("data/") + SAVE_FILE;
    WritePrivateProfileStringA(SECTION, "Volume", std::to_string(volume_).c_str(), path.c_str());
    WritePrivateProfileStringA(SECTION, "Brightness", std::to_string(brightness_).c_str(), path.c_str());
}

void Option::SetVolume(int value)
{
    volume_ = std::clamp(value, 0, VALUE_MAX);
    ::SetMasterVolume(static_cast<float>(volume_) / VALUE_MAX);
}

void Option::SetBrightness(int value)
{
    brightness_ = std::clamp(value, 0, VALUE_MAX);
    ::SetScreenBrightness(static_cast<float>(brightness_) / VALUE_MAX);
}

//===========================================================================
// 設定を変える画面
//===========================================================================
void OptionMenu::Init()
{
    font_title_ = CreateUtf8Font(static_cast<int>(UI::Size(40)), 9, 0);
    font_item_  = CreateUtf8Font(static_cast<int>(UI::Size(28)), 7, 0);
    font_guide_ = CreateUtf8Font(static_cast<int>(UI::Size(18)), 5, 0);
    se_sample_  = LoadSoundMem("data/Game/SE/CharacterSelect/Cursor.mp3");

    is_open_ = false;
}

void OptionMenu::Exit()
{
    if(is_open_)
        close();

    for(int* font : {&font_title_, &font_item_, &font_guide_}) {
        if(*font != -1)
            DeleteFontToHandle(*font);
        *font = -1;
    }
    if(se_sample_ != -1)
        DeleteSoundMem(se_sample_);
    se_sample_ = -1;
}

void OptionMenu::Open()
{
    is_open_ = true;
    select_  = ItemVolume;
    drag_    = -1;
}

void OptionMenu::close()
{
    is_open_ = false;
    Option::Save();
}

//---------------------------------------------------------------------------
// 操作
//---------------------------------------------------------------------------
void OptionMenu::Update()
{
    // 右クリックは、どこで押しても「閉じる」になる(デバッグ用の画面の上は除く)
    if(IsMouseOn(MOUSE_INPUT_RIGHT) && !ImGui::GetIO().WantCaptureMouse) {
        close();
        return;
    }

    //----------------------------------------------------------
    // キーボード
    //----------------------------------------------------------
    if(IsDown(KEY_INPUT_W, KEY_INPUT_UP))
        select_ = (select_ + ItemCount - 1) % ItemCount;
    if(IsDown(KEY_INPUT_S, KEY_INPUT_DOWN))
        select_ = (select_ + 1) % ItemCount;

    // 左右キーで値を変える。押し続けると連続で動く
    if(select_ == ItemVolume || select_ == ItemBrightness) {
        const bool down = IsDown(KEY_INPUT_A, KEY_INPUT_LEFT) || IsDown(KEY_INPUT_D, KEY_INPUT_RIGHT);
        const int  dir  = (IsHold(KEY_INPUT_D, KEY_INPUT_RIGHT) ? 1 : 0) - (IsHold(KEY_INPUT_A, KEY_INPUT_LEFT) ? 1 : 0);

        key_wait_ = down ? 0.0f : key_wait_ - GetDeltaTime();
        if(dir != 0 && key_wait_ <= 0.0f) {
            key_wait_ = down ? KEY_WAIT_FIRST : KEY_WAIT_REPEAT;

            setValue(select_, getValue(select_) + dir * KEY_STEP);
            if(select_ == ItemVolume)
                playSample();
        }
    }

    if(IsDown(KEY_INPUT_SPACE, KEY_INPUT_RETURN)) {
        decide(select_);
        return;
    }

    //----------------------------------------------------------
    // マウス
    //----------------------------------------------------------
    if(IsMouseOn(MOUSE_INPUT_LEFT)) {
        for(int item : {ItemVolume, ItemBrightness}) {
            // つまみが掴みやすいように、当たりの範囲はバーより広くする
            const Rect r = getSliderRect(item);
            if(UI::IsMouseIn(r.x_ - KNOB_R, r.y_ - KNOB_R, r.w_ + KNOB_R * 2.0f, r.h_ + KNOB_R * 2.0f)) {
                drag_   = item;
                select_ = item;
            }
        }
        for(int item : {ItemReset, ItemClose}) {
            const Rect r = getButtonRect(item);
            if(UI::IsMouseIn(r.x_, r.y_, r.w_, r.h_)) {
                select_ = item;
                decide(item);
                return;
            }
        }
    }
    if(drag_ != -1) {
        if(IsMouseRelease(MOUSE_INPUT_LEFT)) {
            if(drag_ == ItemVolume)
                playSample();
            drag_ = -1;
        }
        else {
            const Rect  r     = getSliderRect(drag_);
            const float ratio = (static_cast<float>(GetMouseX()) - UI::X(r.x_)) / UI::X(r.w_);
            const int   value = static_cast<int>(std::clamp(ratio, 0.0f, 1.0f) * Option::VALUE_MAX + 0.5f);
            if(value != getValue(drag_))
                setValue(drag_, value);
        }
    }
}

void OptionMenu::decide(int item)
{
    switch(item) {
    case ItemReset:
        Option::SetVolume(Option::DEFAULT_VOLUME);
        Option::SetBrightness(Option::DEFAULT_BRIGHTNESS);
        playSample();
        break;
    case ItemClose:
        close();
        break;
    default:
        break;
    }
}

int OptionMenu::getValue(int item)
{
    return item == ItemVolume ? Option::GetVolume() : Option::GetBrightness();
}

void OptionMenu::setValue(int item, int value)
{
    if(item == ItemVolume)
        Option::SetVolume(value);
    else
        Option::SetBrightness(value);
}

void OptionMenu::playSample()
{
    StopSoundMem(se_sample_);
    PlaySoundMem(se_sample_, DX_PLAYTYPE_BACK);
}

//---------------------------------------------------------------------------
// 描画
//---------------------------------------------------------------------------
OptionMenu::Rect OptionMenu::getSliderRect(int item)
{
    return {PANEL_X + 250.0f, PANEL_Y + 138.0f + 80.0f * static_cast<float>(item - ItemVolume), 320.0f, 14.0f};
}

OptionMenu::Rect OptionMenu::getButtonRect(int item)
{
    return {PANEL_X + 60.0f + 320.0f * static_cast<float>(item - ItemReset), PANEL_Y + 300.0f, 280.0f, 60.0f};
}

void OptionMenu::Draw()
{
    // 後ろのタイトルを暗くする
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 140);
    DrawBoxAA(0.0f, 0.0f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H), GetColor(6, 2, 20), TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

    UI::DrawPanel(PANEL_X, PANEL_Y, PANEL_W, PANEL_H);

    // 見出し(枠の上の辺に帯を重ねる)
    UI::DrawRibbon(640.0f, PANEL_Y + 4.0f, 190.0f, 34.0f);
    UI::DrawLabel(640.0f, PANEL_Y + 4.0f, u8"オプション", UI::Theme::Text(), font_title_, 0.5f);

    // スライダー
    for(int item : {ItemVolume, ItemBrightness}) {
        const Rect  r        = getSliderRect(item);
        const float cy       = r.y_ + r.h_ * 0.5f;
        const int   value    = getValue(item);
        const bool  selected = select_ == item;
        const float knob_x   = r.x_ + r.w_ * static_cast<float>(value) / Option::VALUE_MAX;

        // 選んでいる項目は、明るい板とひし形で示す
        if(selected) {
            UI::DrawRoundBox(PANEL_X + 34.0f, cy - 32.0f, PANEL_W - 68.0f, 64.0f, 12.0f, UI::Theme::PanelLight());
            UI::DrawDiamond(PANEL_X + 56.0f, cy, 9.0f, UI::Theme::Gold());
        }

        UI::DrawLabel(PANEL_X + 78.0f, cy, item == ItemVolume ? u8"ボリューム" : u8"明るさ", selected ? UI::Theme::Gold() : UI::Theme::Text(), font_item_);

        // バー(溝の上に、今の値まで金色を重ねる)
        UI::DrawRoundBox(r.x_, r.y_, r.w_, r.h_, r.h_ * 0.5f, UI::Theme::Groove());
        if(value > 0)
            UI::DrawRoundBox(r.x_, r.y_, knob_x - r.x_, r.h_, std::min(r.h_, knob_x - r.x_) * 0.5f, UI::Theme::Gold());
        UI::DrawRoundBox(r.x_, r.y_, r.w_, r.h_, r.h_ * 0.5f, UI::Theme::GoldDark(), 2.0f);

        // つまみ(宝石)
        UI::DrawDiamond(knob_x, cy, KNOB_R + 4.0f, UI::Theme::Gold());
        UI::DrawDiamond(knob_x, cy, KNOB_R - 2.0f, selected ? GetColor(255, 60, 95) : UI::Theme::Red());

        UI::DrawLabel(PANEL_X + PANEL_W - 56.0f, cy, std::to_string(value).c_str(), UI::Theme::Text(), font_item_, 1.0f);
    }

    // ボタン
    for(int item : {ItemReset, ItemClose}) {
        const Rect r        = getButtonRect(item);
        const bool selected = select_ == item || UI::IsMouseIn(r.x_, r.y_, r.w_, r.h_);

        UI::DrawButton(r.x_, r.y_, r.w_, r.h_, selected);
        UI::DrawLabel(r.x_ + r.w_ * 0.5f, r.y_ + r.h_ * 0.5f, item == ItemReset ? u8"最初の設定に戻す" : u8"閉じる", UI::Theme::Text(), font_item_, 0.5f);
    }

    UI::DrawLabel(
        640.0f, PANEL_Y + 400.0f, u8"W / S：選ぶ　　A / D：変える　　SPACE：決定　　(マウスでも操作できます)", GetColor(190, 175, 215), font_guide_, 0.5f);
}

}    // namespace PoittersPoint
