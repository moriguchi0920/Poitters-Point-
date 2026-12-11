#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_HUD.h
//! @brief  試合中の画面表示(HUD)
//! @details ・画面下：キャラクターごとの枠(表示名・キャラ名・ハートの体力・体力バー・脱落)
//!          ・キャラクターの頭上：1P / CPU1 などの表示と下向きの矢印(枠と同じ色)
//!          ・操作の案内：押すキーの画像だけを出す(文字は出さない)。掴める物に触れている時はその物の上、
//!            持っている時は頭上に [E] を「押す → 戻す」の動きで点滅させる
//!          ・画面左上：操作方法(キーの画像。試合開始からしばらくしたら消える)
//!          表示の位置・大きさは 1280x720 を基準に書き、画面サイズに合わせて拡大縮小する。
//---------------------------------------------------------------------------
#include <System/Scene.h>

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

    //! @brief 描画する
    //! @param in_match 試合中か(決着後は頭上の表示と操作の案内を消し、勝敗の表示を見やすくする)
    void Draw(bool in_match);

    //! @brief 枠の番号ごとの色(1P 赤・2P 青・3P 黄・4P 緑)
    static unsigned int GetSlotColor(int slot);

private:
    //! @brief キャラクターごとの演出の状態
    struct PanelState
    {
        float last_hp_  = -1.0f;    //!< 前のフレームの体力(被弾の検出用)
        float trail_hp_ = -1.0f;    //!< 遅れて減る体力バー(どれだけ減ったかを見せる)
        float trail_wait_ = 0.0f;   //!< 遅れて減り始めるまでの時間
        float shake_    = 0.0f;     //!< 揺れの残り時間
        float flash_    = 0.0f;     //!< 赤く光る残り時間
    };

    void drawPanels(const std::vector<PlayerPtr>& characters);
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
};

}    // namespace PoittersPoint
