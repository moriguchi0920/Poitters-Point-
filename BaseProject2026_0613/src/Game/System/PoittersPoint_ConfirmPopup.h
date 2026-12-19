#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_ConfirmPopup.h
//! @brief  「〇〇しますか？」の確認ポップアップ(はい / いいえ)
//! @details 使い方
//!          1. シーンの Init で Init()、Exit で Exit() を呼ぶ
//!          2. 開きたい時に Open(タイトル, 説明) を呼ぶ
//!          3. 開いている間は毎フレーム Update() を呼び、Yes / No が返ったら閉じた合図
//!             (開いている間は、シーン側の操作を受け付けないようにする)
//!          4. LateDraw の最後で Draw() を呼ぶ(開いていなければ何も描かない)
//!          操作: A D / ←→ で選ぶ、Space / Enter で決定、BackSpace で「いいえ」
//!          ※ ESC はエンジン(WinMain)がアプリの終了に使っているので使わない
//---------------------------------------------------------------------------
#include <string>

namespace PoittersPoint {

class ConfirmPopup
{
public:
    //! Update の結果
    enum class Result
    {
        None,    //!< まだ選んでいない(または閉じている)
        Yes,     //!< 「はい」を選んで閉じた
        No,      //!< 「いいえ」を選んで閉じた
    };

    //! @brief 画像とフォントを読み込む (シーンの Init で呼ぶ)
    void Init();

    //! @brief 画像とフォントを解放する (シーンの Exit で呼ぶ)
    void Exit();

    //! @brief ポップアップを開く(最初は安全な「いいえ」を選んでおく)
    //! @param title    大きく出す問いかけ(例: タイトルに戻りますか？)
    //! @param message  その下に小さく出す説明(空なら出さない。'\n' で改行)
    //! @param accent   帯・選んでいるボタンの色
    void Open(const std::string& title, const std::string& message, unsigned int accent);

    //! @brief 開いているか(閉じる演出の間も true)
    bool IsOpen() const { return state_ != State::Closed; }

    //! @brief 操作と演出を進める
    //! @return 閉じる演出が終わった時だけ Yes / No を返す
    Result Update(float delta_time);

    //! @brief 描画する(開いていなければ何もしない)
    void Draw();

    //! @brief 画面の右上に「[BackSpace] 〇〇」の案内を出す(ポップアップを開くキーを知らせる)
    //! @param text       案内の文字(例: 中断)
    //! @param right_base 帯の右端の位置(基準解像度 1280x720 の座標。省略すると画面の右端から 30)
    //! @param cy_base    帯の縦の真ん中(基準解像度の座標)
    void DrawBackHint(const char* text, float right_base = 1250.0f, float cy_base = 38.0f) const;

private:
    enum class State
    {
        Closed,     //!< 閉じている
        Opening,    //!< 開いている(操作できる)
        Closing,    //!< 選んだ後の閉じる演出中
    };

    //! キーの画像(通常 / 押した形)
    struct KeyImage
    {
        int up_   = -1;
        int down_ = -1;
    };

    void drawButton(float cx, float cy, float w, float h, const char* text, bool focused, float scale) const;
    void drawGuide(float cx, float cy, float scale) const;
    //! BackSpace のキーの形を描く。描いた幅を返す
    float drawBackSpaceKey(float x, float cy, float key_h, float scale, float alpha) const;

    State        state_   = State::Closed;
    Result       result_  = Result::None;    //!< 閉じた後に返す結果
    bool         yes_     = false;           //!< 「はい」を選んでいるか
    float        time_    = 0.0f;            //!< 開いてからの時間(秒)
    float        close_   = 0.0f;            //!< 閉じ始めてからの時間(秒)
    float        pressed_ = 0.0f;            //!< 決定を押した直後のボタンのへこみ(1→0)
    std::string  title_;
    std::string  message_;
    unsigned int accent_ = 0;

    KeyImage key_left_;
    KeyImage key_right_;
    KeyImage key_space_;

    int font_title_   = -1;
    int font_message_ = -1;
    int font_button_  = -1;
    int font_guide_   = -1;
    int font_key_     = -1;
    int font_hint_    = -1;    //!< 右上の「[BackSpace] 〇〇」の文字
};

}    // namespace PoittersPoint
