#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_GameSet.h
//! @brief  PoittersPointのゲームセットシーンのヘッダファイル
//! @details 試合の結果(PoittersPoint_Stage::GetLastResult())を、参加したキャラクターの
//!          3Dモデルを縦のレーンに並べた一覧(1位が左)にして見せ、タイトルへ戻る。
//!          勝者は金色の台で立ち、敗者は倒れて見せる。
//!          Clear / GameOver に代わる1つの画面(ToDo A11)。
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include <System/Component/ComponentModel.h>

#include <string>
#include <vector>

namespace PoittersPoint {
//! シーンクラス
class PoittersPoint_GameSet : public Scene::Base
{
public:
    //publicでこの記述をクラスに入れておけばGUIでオブジェクト生成が可能になる
    BP_CLASS_DECL(PoittersPoint_GameSet, u8"(gameSet)ポイッターズポイント ゲームセットシーン");

    //! @brief 初期化(フォント・カメラ・キャラクターのモデルを作る)
    //! @return 初期化済み
    bool Init() override;

    //! @brief 更新(倒れる演出・勝者の演出・決定入力または一定時間でタイトルへ戻る)
    void Update() override;

    //! @brief 終了(フォントを解放する)
    void Exit() override;

    //! @brief 描画(背景・レーンのパネル・台。キャラクターのモデルより前に描く)
    void Draw() override;

    //! @brief 描画(UI。キャラクターのモデルより後に描く)
    void LateDraw() override;

    //! @brief GUI表示
    void GUI() override;

private:
    //! @brief レーン1列ぶん(キャラクター1人のモデルと、その人の順位・勝敗の演出)
    struct Lane
    {
        ObjectWeakPtr         object_;               //!< キャラクターを入れるオブジェクト(原点は足元。倒れるのはここ)
        ComponentModelWeakPtr model_;                //!< キャラクターのモデル
        std::string           label_;                //!< 表示名("1P" / "CPU1" など)
        std::string           name_;                 //!< キャラクター名(「騎士」など)
        unsigned int          color_     = 0;        //!< 枠の色(HUD と同じ)
        int                   slot_      = -1;       //!< 参加枠の番号
        int                   rank_      = 1;        //!< 順位(1が1位)
        bool                  is_winner_ = false;    //!< 勝者か
        float                 angle_     = 0.0f;     //!< 今の倒れ角度(度)
        float                 spin_      = 0.0f;     //!< 勝者の今の向き(度)
    };

    //! @brief 試合結果からレーン(4人分のモデル)を作る
    void buildLanes();

    //! @brief モデルの実測(高さ・幅・足元を原点に合わせる量)を決める
    void measureLanes();

    //! @brief 4人のモデルが「レーンの領域」に収まるカメラ距離と、画面への写り方を決める
    void layoutCamera();

    //! @brief 毎フレーム、レーンの並び・倒れ方・カメラを反映する
    void updateLanes();

    //! @brief i 番目のレーンの横位置(1単位 = ステージと同じ長さ。0 が画面中央)
    float laneX(size_t index) const;

    //! @brief 拡大した文字を中心に合わせて描く
    void drawTextCenter(float x, float y, const char* text, unsigned int color, int font, unsigned int edge_color = 0) const;

    //! @brief 文字の幅(ピクセル)
    float textWidth(const char* text, int font) const;

    //! @brief 1280x720 基準の値を画面のピクセルに変換する
    float px(float v) const { return v * scale_; }

    //! @brief 横の位置(1単位 = ステージと同じ長さ)を画面の横位置(ピクセル)に変換する
    float screenX(float x) const { return static_cast<float>(WINDOW_W) * 0.5f + x * frame_scale_; }

    //! @brief 高さ(1単位 = ステージと同じ長さ)を画面の縦位置(ピクセル)に変換する
    float screenY(float y) const { return static_cast<float>(WINDOW_H) * 0.5f - (y - cam_y_) * frame_scale_; }

    float scale_      = 1.0f;     //!< 画面サイズ / 1280x720
    bool  is_changed_ = false;    //!< タイトルへの切り替えを要求済み(1回だけ要求する)

    std::vector<Lane> lanes_;     //!< 順位順に並んだレーン(左から1位)
    ObjectWeakPtr     camera_;    //!< レーン全体を見渡すカメラ

    //---------------------------------------------------------------
    // 3D の配置(1単位はステージと同じ長さ)
    //---------------------------------------------------------------
    float floor_y_        = 0.0f;     //!< 全キャラクターの足元の位置
    float model_scale_    = 0.11f;    //!< モデルの大きさ(キャラクターデータの値が基準)
    float measured_scale_ = -1.0f;    //!< model_scale_ を実測した時の値(変えたら測り直す)
    float model_lift_     = 0.0f;     //!< 足元が原点になるようモデルを上げる量(実測)
    float model_height_   = 18.0f;    //!< モデル1人分の高さ(実測)
    float model_width_    = 4.0f;     //!< モデル1人分の幅(実測)
    float cam_dist_       = 80.0f;    //!< カメラの距離(layoutCamera で決まる)

    //---------------------------------------------------------------
    // 画面への写り方(layoutCamera で決める)
    //---------------------------------------------------------------
    float cam_y_       = 0.0f;    //!< カメラの高さ(モデルをレーンの領域に収める位置)
    float frame_scale_ = 8.0f;    //!< 1単位あたりのピクセル

    int font_title_ = -1;    //!< 「GAME SET」
    int font_rank_  = -1;    //!< 順位(1位 など)
    int font_label_ = -1;    //!< 勝者の表示名
    int font_name_  = -1;    //!< キャラクター名
    int font_sub_   = -1;    //!< 「TIME UP」「YOU WIN!」・タイトルへ戻る案内

    // GUIで調整する項目(1280x720 基準)
    int   band_y_      = 96;       //!< 「GAME SET」の帯の中心の位置
    int   lane_top_    = 236;      //!< レーンの領域の上の位置(順位などの文字はこの上に出す)
    int   lane_bottom_ = 600;      //!< レーンの領域の下の位置
    float lane_gap_    = 34.0f;    //!< レーンの幅(キャラクター間の距離)
    float lane_yaw_    = 0.0f;     //!< キャラクターの向き(度。0 でカメラの方を向く)
    float cam_fov_     = 50.0f;    //!< 画角(度)
    float cam_margin_  = 1.10f;    //!< 余白(1.0 でぴったり。大きいと少し小さく映る)
    float fall_angle_  = 75.0f;    //!< 敗者が倒れる角度(度)
    float fall_time_   = 0.70f;    //!< 倒れ終わるまでの時間(秒)
    float win_spin_    = 60.0f;    //!< 勝者が回る速さ(1秒あたりの度。0 で回さない)
    float return_time_ = 5.0f;     //!< 表示を始めてからタイトルへ戻るまでの時間(秒)
};

}    // namespace PoittersPoint
