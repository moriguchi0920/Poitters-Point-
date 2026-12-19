//---------------------------------------------------------------------------
//! @file   PoittersPoint_Title.cpp
//! @brief  タイトルシーン
//---------------------------------------------------------------------------
// 自分が一番上
#include "PoittersPoint_Title.h"
// 自作系
#include "PoittersPoint_Loading.h"
#include <Game/System/PoittersPoint_AdminCommand.h>
#include <Game/System/PoittersPoint_Font.h>
#include <Game/System/PoittersPoint_UI.h>
#include <Game/System/PoittersPoint_UITheme.h>

// システム
// システム系
#include <System/Scene.h>

#include <algorithm>
#include <cmath>
#include <iterator>

namespace PoittersPoint {

namespace {
// メニューのボタン(1280x720 基準)
constexpr float MENU_W    = 340.0f;
constexpr float MENU_H    = 58.0f;
constexpr float MENU_X    = (1280.0f - MENU_W) * 0.5f;
constexpr float MENU_Y    = 440.0f;    //!< 一番上のボタンの上端
constexpr float MENU_STEP = 72.0f;     //!< ボタンの間隔

//! メニューの文字 (PoittersPoint_Title::Item の順番)
constexpr const char* MENU_TEXTS[] = {u8"ゲームスタート", u8"オプション", u8"もどる"};

float GetMenuY(int item)
{
    return MENU_Y + MENU_STEP * static_cast<float>(item);
}

//! @brief 何かのキーを押した瞬間か (左クリック・右クリックも含む)
bool IsAnyKeyDown()
{
    // デバッグ用の画面(ImGui)の操作では反応しない
    if((IsMouseOn(MOUSE_INPUT_LEFT) || IsMouseOn(MOUSE_INPUT_RIGHT)) && !ImGui::GetIO().WantCaptureMouse)
        return true;

    for(int key = 0; key < 256; ++key) {
        switch(key) {
        // ゲームの終了・ウィンドウの切り替え・文字入力の切り替えなど、別の役割があるキーは除く
        case KEY_INPUT_ESCAPE:
        case KEY_INPUT_LWIN:
        case KEY_INPUT_RWIN:
        case KEY_INPUT_LALT:
        case KEY_INPUT_RALT:
        case KEY_INPUT_LCONTROL:
        case KEY_INPUT_RCONTROL:
        case KEY_INPUT_LSHIFT:
        case KEY_INPUT_RSHIFT:
        case KEY_INPUT_SYSRQ:
        case KEY_INPUT_CAPSLOCK:
        case KEY_INPUT_NUMLOCK:
        case KEY_INPUT_SCROLL:
        case KEY_INPUT_KANA:
        case KEY_INPUT_KANJI:
        case KEY_INPUT_CONVERT:
        case KEY_INPUT_NOCONVERT:
        // F1〜F12 はデバッグ用
        case KEY_INPUT_F1:
        case KEY_INPUT_F2:
        case KEY_INPUT_F3:
        case KEY_INPUT_F4:
        case KEY_INPUT_F5:
        case KEY_INPUT_F6:
        case KEY_INPUT_F7:
        case KEY_INPUT_F8:
        case KEY_INPUT_F9:
        case KEY_INPUT_F10:
        case KEY_INPUT_F11:
        case KEY_INPUT_F12:
            continue;
        default:
            break;
        }
        if(Input::IsKeyDown(key))
            return true;
    }
    return false;
}
}    // namespace

//! @brief 初期化
//! @return 初期化済み
bool PoittersPoint_Title::Init()
{
    time_ = 0.0f;

    image_back_ = LoadGraph("data/Game/Image/c_b_.png");
    font_press_ = CreateUtf8Font(static_cast<int>(UI::Size(40)), 9, 4);
    font_menu_  = CreateUtf8Font(static_cast<int>(UI::Size(28)), 7, 0);
    font_guide_ = CreateUtf8Font(static_cast<int>(UI::Size(18)), 5, 2);

    se_cursor_ = LoadSoundMem("data/Game/SE/CharacterSelect/Cursor.mp3");
    se_decide_ = LoadSoundMem("data/Game/SE/CharacterSelect/Decision.mp3");

    logo_.Init();

    option_menu_.Init();

    phase_   = Phase::PressKey;
    select_  = ItemStart;
    mouse_x_ = GetMouseX();
    mouse_y_ = GetMouseY();

    return __super::Init();
}

//===========================================================================
// 更新
//===========================================================================
void PoittersPoint_Title::Update()
{
    // 演出はオプションを開いている間も動かし続ける
    // (読み込みなどで画面が止まった直後に、動きが飛ばないように上限を付ける)
    const float delta_time  = std::min(GetDeltaTime(), 1.0f / 30.0f);
    time_                  += delta_time;
    logo_.Update(delta_time);

    // オプションを開いている間は、タイトルの操作をしない
    if(option_menu_.IsOpen()) {
        option_menu_.Update();
        AdminCommand::Update();    // 管理者コマンドはオプションを開いている間だけ使える
        return;
    }

    if(phase_ == Phase::Menu) {
        updateMenu();
        return;
    }

    // 「PRESS ANY KEY」が出るまで(ロゴの演出中)は反応しない
    if(logo_.IsIntroEnd() && IsAnyKeyDown()) {
        phase_  = Phase::Menu;
        select_ = ItemStart;
        PlaySoundMem(se_decide_, DX_PLAYTYPE_BACK);
    }
}

//! @brief メニューの操作
void PoittersPoint_Title::updateMenu()
{
    // 右クリックは、どこで押しても「もどる」になる(デバッグ用の画面の上は除く)
    if(IsMouseOn(MOUSE_INPUT_RIGHT) && !ImGui::GetIO().WantCaptureMouse) {
        decide(ItemBack);
        return;
    }

    const int before = select_;

    if(Input::IsKeyDown(KEY_INPUT_W) || Input::IsKeyDown(KEY_INPUT_UP))
        select_ = (select_ + ItemCount - 1) % ItemCount;
    if(Input::IsKeyDown(KEY_INPUT_S) || Input::IsKeyDown(KEY_INPUT_DOWN))
        select_ = (select_ + 1) % ItemCount;

    // マウスは動いた時だけ選ぶ(置いたままのマウスが、キーボードの操作を邪魔しないように)
    const bool is_moved = GetMouseX() != mouse_x_ || GetMouseY() != mouse_y_;
    mouse_x_            = GetMouseX();
    mouse_y_            = GetMouseY();

    bool is_clicked = false;
    for(int item = 0; item < ItemCount; ++item) {
        if(!UI::IsMouseIn(MENU_X, GetMenuY(item), MENU_W, MENU_H))
            continue;

        is_clicked = IsMouseOn(MOUSE_INPUT_LEFT);
        if(is_moved || is_clicked)
            select_ = item;
    }

    if(is_clicked || Input::IsKeyDown(KEY_INPUT_SPACE) || Input::IsKeyDown(KEY_INPUT_RETURN))
        decide(select_);
    else if(select_ != before)
        PlaySoundMem(se_cursor_, DX_PLAYTYPE_BACK);
}

//! @brief メニューの項目を決定する
void PoittersPoint_Title::decide(int item)
{
    switch(item) {
    case ItemStart:
        // 次のシーンで使う物を読み込んでから、キャラクターセレクトへ進む
        // (スタートの音は、シーンが変わっても途切れないようにローディング側で鳴らす)
        Scene::Change(Scene::GetScene<PoittersPoint_Loading>());
        break;
    case ItemOption:
        PlaySoundMem(se_decide_, DX_PLAYTYPE_BACK);
        option_menu_.Open();
        break;
    case ItemBack:
        PlaySoundMem(se_cursor_, DX_PLAYTYPE_BACK);
        phase_ = Phase::PressKey;
        break;
    default:
        break;
    }
}

//===========================================================================
// 描画
//===========================================================================
//! @brief 「PRESS ANY KEY」(ゆっくり点滅する)
void PoittersPoint_Title::drawPressKey()
{
    if(!logo_.IsIntroEnd())
        return;

    const float light = 0.5f + 0.5f * cosf(time_ * 3.0f);
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(70.0f + 185.0f * light));
    UI::DrawLabel(640.0f, 585.0f, u8"PRESS ANY KEY", UI::Theme::Text(), font_press_, 0.5f);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

//! @brief メニュー
void PoittersPoint_Title::drawMenu()
{
    static_assert(std::size(MENU_TEXTS) == ItemCount, "MENU_TEXTS と Item の数を合わせてください");

    for(int item = 0; item < ItemCount; ++item) {
        const float y        = GetMenuY(item);
        const bool  selected = select_ == item;

        UI::DrawButton(MENU_X, y, MENU_W, MENU_H, selected);
        if(selected)
            UI::DrawDiamond(MENU_X + 30.0f, y + MENU_H * 0.5f, 9.0f, UI::Theme::Gold());
        UI::DrawLabel(640.0f, y + MENU_H * 0.5f, MENU_TEXTS[item], UI::Theme::Text(), font_menu_, 0.5f);
    }

    UI::DrawLabel(640.0f, 682.0f, u8"W / S：選ぶ　　SPACE：決定　　(マウスでも操作できます)", UI::Theme::Text(), font_guide_, 0.5f);
}

void PoittersPoint_Title::LateDraw()
{
    UI::DrawBackground(image_back_, time_, logo_.GetShakeX(), logo_.GetShakeY(), 115);
    logo_.DrawBack();
    logo_.Draw();

    if(option_menu_.IsOpen())
        option_menu_.Draw();
    else if(phase_ == Phase::Menu)
        drawMenu();
    else
        drawPressKey();

    // 最初は暗い所から明るくする
    const float fade = 1.0f - time_ / 0.5f;
    if(fade > 0.0f) {
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(255.0f * fade));
        DrawBoxAA(0.0f, 0.0f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H), GetColor(0, 0, 0), TRUE);
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    }
}

void PoittersPoint_Title::Exit()
{
    option_menu_.Exit();
    logo_.Exit();

    for(int* font : {&font_press_, &font_menu_, &font_guide_}) {
        if(*font != -1)
            DeleteFontToHandle(*font);
        *font = -1;
    }
    for(int* se : {&se_cursor_, &se_decide_}) {
        if(*se != -1)
            DeleteSoundMem(*se);
        *se = -1;
    }
    if(image_back_ != -1)
        DeleteGraph(image_back_);
    image_back_ = -1;
}

void PoittersPoint_Title::GUI()
{
    if(ImGui::Button(u8"演出を最初から見る")) {
        time_  = 0.0f;
        phase_ = Phase::PressKey;
        logo_.Replay();
    }

    // ロゴの後ろの職業を選んで見る
    const char* names[] = {u8"魔法使い", u8"騎士", u8"武闘家", u8"忍者"};
    for(int i = 0; i < static_cast<int>(UI::Job::Count); ++i) {
        if(i > 0)
            ImGui::SameLine();
        if(ImGui::Button(names[i]))
            logo_.SetJob(static_cast<UI::Job>(i));
    }
}

}    // namespace PoittersPoint
