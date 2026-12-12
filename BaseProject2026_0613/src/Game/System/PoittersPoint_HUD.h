#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_HUD.h
//! @brief  試合中の画面表示(HUD)
//! @details ・画面下：キャラクターごとの枠(表示名・キャラ名・ハートの体力・体力バー・必殺ゲージ・脱落)
//!            必殺ゲージが満タンになると光り、操作しているキャラクターはゲージの上に [Q] を点滅させる
//!          ・キャラクターの頭上：1P / CPU1 などの表示と下向きの矢印(枠と同じ色)
//!          ・操作の案内：押すキーの画像だけを出す(文字は出さない)。掴める物に触れている時はその物の上、
//!            持っている時は頭上に [E] を「押す → 戻す」の動きで点滅させる
//!          ・画面左上：操作方法(キーの画像。試合開始からしばらくしたら消える)
//!          ・持ち上げゲージ：持ち上げている間、[E] が出る場所に円のゲージが溜まる
//!          ・画面外のキャラクター：画面の端にその方向を指す矢印と表示名
//!          ・残り時間：画面上。残り30秒で「あと30秒!」、残り10秒からは中央に大きく数字
//!          ・開始の演出：3, 2, 1, GO!   ・決着の演出：勝者の帯・紙吹雪・勝者の枠を光らせる
//!          表示の位置・大きさは 1280x720 を基準に書き、画面サイズに合わせて拡大縮小する。
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include "Game/System/PoittersPoint_MatchResult.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace PoittersPoint {
USING_PTR(Player);

class HUD
{
public:
    //! @brief 画像とフォントを読み込む (シーンの Init で呼ぶ)
    void Init();

    //! @brief 画像とフォントを解放する (シーンの Exit で呼ぶ)
    void Exit();

    //! @brief 演出(被弾の揺れ・体力バーの減り方など)を進める
    void Update(float delta_time);

    //! @brief 試合の進み具合
    enum class Phase
    {
        Countdown,    //!< 開始前のカウントダウン
        Playing,      //!< 試合中
        Result,       //!< 決着した
    };

    //! @brief 描画に必要な試合の情報(シーンから毎フレーム渡す)
    struct Frame
    {
        Phase              phase_       = Phase::Playing;
        float              countdown_   = 0.0f;       //!< 開始までの残り時間(秒)
        float              play_time_   = 0.0f;       //!< 試合が始まってからの時間(秒)
        float              remain_time_ = 0.0f;       //!< 試合の残り時間(秒)
        const MatchResult* result_      = nullptr;    //!< 決着した時の結果
        float              result_time_ = 0.0f;       //!< 決着してからの時間(秒)
    };

    //! @brief 描画する
    void Draw(const Frame& frame);

    //! @brief 枠の番号ごとの色(1P 赤・2P 青・3P 黄・4P 緑)
    static unsigned int GetSlotColor(int slot);

private:
    //! @brief キャラクターごとの演出の状態
    struct PanelState
    {
        float last_hp_    = -1.0f;    //!< 前のフレームの体力(被弾の検出用)
        float trail_hp_   = -1.0f;    //!< 遅れて減る体力バー(どれだけ減ったかを見せる)
        float trail_wait_ = 0.0f;     //!< 遅れて減り始めるまでの時間
        float shake_      = 0.0f;     //!< 揺れの残り時間
        float flash_      = 0.0f;     //!< 赤く光る残り時間
        bool  was_ready_  = false;    //!< 前のフレームで投げられる状態だったか
        float ready_pop_  = 0.0f;     //!< 投げられるようになった時に [E] を大きく出す残り時間
    };

    void drawPanels(const std::vector<PlayerPtr>& characters, const Frame& frame);

    //! @brief 必殺ゲージを描く(画面下の枠の中)。満タンなら光らせ、操作しているキャラクターには [Q] を点滅させる
    //! @param x,y,width,height ゲージの位置と大きさ(ピクセル)
    void drawSpecialGauge(const PlayerPtr& character, float x, float y, float width, float height, const Frame& frame);
    void drawLiftGauges(const std::vector<PlayerPtr>& characters);
    void drawOffscreenArrows(const std::vector<PlayerPtr>& characters);
    void drawTimer(const Frame& frame);
    void drawCountdown(const Frame& frame);
    void drawTimeWarnings(const Frame& frame);
    void drawResult(const Frame& frame);

    //! @brief 頭上の表示名の右(操作の案内・持ち上げゲージを出す所)の画面座標
    //! @retval false 画面に映っていない
    bool getHeadSidePos(const PlayerPtr& character, float& x, float& y) const;

    //! @brief 円のゲージ(輪)を描く
    //! @param progress 0.0〜1.0(12時の位置から時計回りに塗る)
    void drawRing(float x, float y, float radius, float thickness, float progress, unsigned int color);

    //! @brief 拡大した文字を中心に合わせて描く
    void drawTextCenter(float x, float y, const char* text, unsigned int color, int font, float scale, unsigned int edge_color = 0);
    void drawMarkers(const std::vector<PlayerPtr>& characters);
    void drawPrompts(const std::vector<PlayerPtr>& characters);
    void drawControls();

    //! @brief キーの画像を1つ描く
    //! @param key     キーの名前("E" / "Space" など。data/Game/Image/Key/Key_<名前>.png)
    //! @param x,y     中心の画面座標(ピクセル)
    //! @param height  高さ(ピクセル。幅は画像の比率に合わせる)
    //! @param pressed 押した形の画像を使うか
    //! @param alpha   不透明度 0〜255
    //! @return 描いた幅(ピクセル)
    float drawKey(const std::string& key, float x, float y, float height, bool pressed, int alpha = 255);

    //! @brief 「押す → 戻す」を繰り返すための今の状態(押している時 true)
    bool isKeyPressPhase() const;

    //! @brief 縁取り付きの文字を描く(1280x720 基準ではなくピクセル座標)
    void drawText(float x, float y, const char* text, unsigned int color, int font, unsigned int edge_color = 0);

    //! @brief 文字の幅(ピクセル)
    float textWidth(const char* text, int font) const;

    //! @brief 参加しているキャラクターを枠の番号順に取得する
    static std::vector<PlayerPtr> getCharacters();

    //! @brief 1280x720 基準の値を画面のピクセルに変換する
    float px(float v) const { return v * scale_; }

    std::unordered_map<int, PanelState> states_;    //!< 枠の番号ごとの演出の状態

    float time_  = 0.0f;    //!< 点滅・上下の揺れに使う経過時間
    float scale_ = 1.0f;    //!< 画面サイズ / 1280x720

    int heart_       = -1;    //!< ハート(体力)
    int heart_empty_ = -1;    //!< 空のハート(減った体力。うっすら形だけ見せる)

    //! @brief キーの画像(通常・押した形)
    struct KeyImage
    {
        int up_   = -1;
        int down_ = -1;
    };
    std::unordered_map<std::string, KeyImage> keys_;    //!< キーの名前 → 画像

    int font_label_  = -1;    //!< 枠の表示名 "1P"
    int font_name_   = -1;    //!< キャラクター名
    int font_hp_     = -1;    //!< 体力の数字
    int font_retire_ = -1;    //!< 「脱落」
    int font_marker_ = -1;    //!< 頭上の表示
    int font_small_  = -1;    //!< 画面左上の操作方法の説明
    int font_timer_  = -1;    //!< 残り時間
    int font_big_    = -1;    //!< カウントダウン・残り10秒の数字
    int font_banner_ = -1;    //!< 「GO!」・勝者の表示
    int font_sub_    = -1;    //!< 「あと30秒!」「TIME UP」など
};

}    // namespace PoittersPoint
