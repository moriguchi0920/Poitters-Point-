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
#include <cstring>

namespace PoittersPoint {

namespace {
// 右上のオプションボタン(1280x720 基準)
constexpr float OPTION_X = 1076.0f;
constexpr float OPTION_Y = 28.0f;
constexpr float OPTION_W = 180.0f;
constexpr float OPTION_H = 56.0f;
}    // namespace

//! @brief 初期化
//! @return 初期化済み
bool PoittersPoint_Title::Init()
{
    time_ = 0.0f;

    image_back_       = LoadGraph("data/Game/Image/c_b_.png");
    image_space_      = LoadGraph("data/Game/Image/Key/Key_Space.png");
    image_space_down_ = LoadGraph("data/Game/Image/Key/Key_Space_Down.png");
    font_start_       = CreateUtf8Font(static_cast<int>(UI::Size(40)), 9, 4);

    se_cursor_ = LoadSoundMem("data/Game/SE/CharacterSelect/Cursor.mp3");
    se_decide_ = LoadSoundMem("data/Game/SE/CharacterSelect/Decision.mp3");

    logo_.Init();

    option_menu_.Init();
    font_option_ = CreateUtf8Font(static_cast<int>(UI::Size(26)), 7, 0);
    select_      = Select::Start;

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

    const Select before = select_;

    // 上・右キーでオプションボタン、下・左キーでスタートを選ぶ
    if(Input::IsKeyDown(KEY_INPUT_W) || Input::IsKeyDown(KEY_INPUT_UP) || Input::IsKeyDown(KEY_INPUT_D) || Input::IsKeyDown(KEY_INPUT_RIGHT))
        select_ = Select::Option;
    if(Input::IsKeyDown(KEY_INPUT_S) || Input::IsKeyDown(KEY_INPUT_DOWN) || Input::IsKeyDown(KEY_INPUT_A) || Input::IsKeyDown(KEY_INPUT_LEFT))
        select_ = Select::Start;
    if(select_ != before)
        PlaySoundMem(se_cursor_, DX_PLAYTYPE_BACK);

    const bool decide = Input::IsKeyDown(KEY_INPUT_SPACE);
    const bool click  = IsMouseOn(MOUSE_INPUT_LEFT) && UI::IsMouseIn(OPTION_X, OPTION_Y, OPTION_W, OPTION_H);

    if(click || (decide && select_ == Select::Option)) {
        // 閉じた後はそのまま SPACE で始められるように、選択をスタートに戻しておく
        select_ = Select::Start;
        PlaySoundMem(se_decide_, DX_PLAYTYPE_BACK);
        option_menu_.Open();
        return;
    }

    // 次のシーンで使う物を読み込んでから、キャラクターセレクトへ進む
    // (スタートの音は、シーンが変わっても途切れないようにローディング側で鳴らす)
    if(decide)
        Scene::Change(Scene::GetScene<PoittersPoint_Loading>());
}

//===========================================================================
// 描画
//===========================================================================
//! @brief 「[Space] でスタート！」
void PoittersPoint_Title::drawStartGuide()
{
    if(!logo_.IsIntroEnd())
        return;

    // オプションボタンを選んでいる間は、薄くして動かさない
    const bool  is_selected = select_ == Select::Start;
    const bool  is_down     = is_selected && fmodf(time_, 1.0f) < 0.35f;
    const int   image       = is_down ? image_space_down_ : image_space_;
    const float y           = 585.0f;

    int image_w = 1;
    int image_h = 1;
    GetGraphSize(image, &image_w, &image_h);
    const float key_h = 58.0f;
    const float key_w = key_h * static_cast<float>(image_w) / static_cast<float>(image_h);

    // キーの画像と文字を合わせて中央に置く
    const char* text   = u8"でスタート！";
    const float text_w = static_cast<float>(GetDrawStringWidthToHandle(text, static_cast<int>(strlen(text)), font_start_)) / UI::X(1.0f);
    const float gap    = 16.0f;
    const float all_w  = key_w + gap + text_w;
    const float left   = 640.0f - all_w * 0.5f;

    SetDrawBlendMode(DX_BLENDMODE_ALPHA, is_selected ? 150 : 90);
    UI::DrawRoundBox(left - 34.0f, y - 46.0f, all_w + 68.0f, 92.0f, 46.0f, GetColor(15, 8, 35));

    SetDrawBlendMode(DX_BLENDMODE_ALPHA, is_selected ? 255 : 110);
    DrawExtendGraphF(UI::X(left), UI::Y(y - key_h * 0.5f), UI::X(left + key_w), UI::Y(y + key_h * 0.5f), image, TRUE);
    UI::DrawLabel(left + key_w + gap, y, text, is_down ? GetColor(255, 225, 120) : GetColor(255, 255, 255), font_start_);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void PoittersPoint_Title::LateDraw()
{
    UI::DrawBackground(image_back_, time_, logo_.GetShakeX(), logo_.GetShakeY(), 115);
    logo_.DrawBack();
    logo_.Draw();
    drawStartGuide();

    // オプションボタン
    {
        const bool selected = select_ == Select::Option || (!option_menu_.IsOpen() && UI::IsMouseIn(OPTION_X, OPTION_Y, OPTION_W, OPTION_H));

        UI::DrawButton(OPTION_X, OPTION_Y, OPTION_W, OPTION_H, selected);
        UI::DrawLabel(OPTION_X + OPTION_W * 0.5f, OPTION_Y + OPTION_H * 0.5f, u8"オプション", UI::Theme::Text(), font_option_, 0.5f);
    }

    if(option_menu_.IsOpen())
        option_menu_.Draw();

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

    for(int* font : {&font_option_, &font_start_}) {
        if(*font != -1)
            DeleteFontToHandle(*font);
        *font = -1;
    }
    for(int* se : {&se_cursor_, &se_decide_}) {
        if(*se != -1)
            DeleteSoundMem(*se);
        *se = -1;
    }
    for(int* image : {&image_back_, &image_space_, &image_space_down_}) {
        if(*image != -1)
            DeleteGraph(*image);
        *image = -1;
    }
}

void PoittersPoint_Title::GUI()
{
    if(ImGui::Button(u8"演出を最初から見る")) {
        time_ = 0.0f;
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
