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
    //! @brief タイトルの段階
    enum class Phase
    {
        PressKey,    //!< ロゴと「PRESS ANY KEY」だけを表示している
        Menu,        //!< メニューを表示している
    };
    Phase phase_ = Phase::PressKey;

    //! @brief メニューの項目(上からの並び順)
    enum Item
    {
        ItemStart,     //!< ゲームスタート
        ItemOption,    //!< オプション
        ItemBack,      //!< 「PRESS ANY KEY」に戻る

        ItemCount,
    };
    int select_ = ItemStart;    //!< 選んでいる項目

    int mouse_x_ = 0;    //!< 前のフレームのマウスの位置(動いた時だけ、マウスで項目を選ぶ)
    int mouse_y_ = 0;

    OptionMenu option_menu_;    //!< オプションの画面

    TitleLogo logo_;    //!< 動くロゴ

    void updateMenu();
    void decide(int item);

    void drawPressKey();
    void drawMenu();

    float time_ = 0.0f;    //!< タイトルが始まってからの時間(秒)

    int image_back_ = -1;    //!< 背景
    int font_press_ = -1;    //!< 「PRESS ANY KEY」
    int font_menu_  = -1;    //!< メニューの文字
    int font_guide_ = -1;    //!< 操作の説明
    int se_cursor_  = -1;    //!< 項目を選ぶ音
    int se_decide_  = -1;    //!< 決定の音
};

}    // namespace PoittersPoint
