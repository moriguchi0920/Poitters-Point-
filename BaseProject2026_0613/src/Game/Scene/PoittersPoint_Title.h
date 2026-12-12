#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint.h
//! @brief  PoittersPointのタイトルのヘッダファイル
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include "Game/System/PoittersPoint_Option.h"
#include "Game/System/PoittersPoint_TitleLogo.h"

namespace PoittersPoint {
//-----------------------------------------------------------------------
// BPでは
// Sceneクラスを作成する必要がある( Scene::Baseから継承する )
// ●何も表示しないシーン( Tutorial_01 )を作成しています
//
// Game.ini を以下の設定にすると初期で実行されます
// ; シーン
// [Scene]
// ; 初期に読み込むシーン
// Start = Tutorial_01
//-----------------------------------------------------------------------
// ここから
// ↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓
//! シーンクラス
class PoittersPoint_Title : public Scene::Base
{
public:
    //publicでこの記述をクラスに入れておけばGUIでオブジェクト生成が可能になる
    BP_CLASS_DECL(PoittersPoint_Title, u8"(Title)ポイッターズポイント タイトルシーン");

    //! @brief 初期化
    //! @return 初期化済み
    bool Init() override;

    void Update() override;

    void LateDraw() override;

    //! @brief 終了(画像・フォントなどを解放する)
    void Exit() override;

    void GUI() override;

private:
    //! @brief キーボードで選んでいる物
    enum class Select
    {
        Start,     //!< スタート
        Option,    //!< 右上のオプションボタン
    };
    Select select_ = Select::Start;

    OptionMenu option_menu_;         //!< オプションの画面
    int        font_option_ = -1;    //!< オプションボタンの文字

    TitleLogo logo_;    //!< 動くロゴ

    void drawStartGuide();

    float time_ = 0.0f;    //!< タイトルが始まってからの時間(秒)

    int image_back_       = -1;    //!< 背景
    int image_space_      = -1;    //!< スペースキー
    int image_space_down_ = -1;    //!< スペースキー(押した形)
    int font_start_       = -1;    //!< 「でスタート！」
    int se_cursor_        = -1;    //!< ボタンを選ぶ音
    int se_decide_        = -1;    //!< オプションを開く音
};

}    // namespace PoittersPoint
