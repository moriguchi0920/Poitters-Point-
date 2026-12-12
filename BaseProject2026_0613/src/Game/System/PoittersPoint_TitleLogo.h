#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_TitleLogo.h
//! @brief  タイトル画面の動くロゴ
//! @details ・文字が1つずつ落ちてきて着地する → 帯が開く → 光る
//!          ・その後はゆっくり揺れ続け、後ろの職業が技を出して文字が跳ねる
//!          ・後ろに出る職業は、魔法使い・騎士・武闘家・忍者からランダムに1つ選ばれる
//!          ・ゲームの名前は PoittersPoint_TitleLogo.cpp の先頭の LOGO_〜 だけを書き換えれば変えられる
//!          表示の位置・大きさは 1280x720 を基準に書き、画面サイズに合わせて拡大縮小する。
//---------------------------------------------------------------------------
#include "PoittersPoint_JobEmblem.h"

#include <string>
#include <vector>

namespace PoittersPoint {

class TitleLogo
{
public:
    //! @brief フォントと音を読み込む (シーンの Init で呼ぶ)
    void Init();

    //! @brief フォントと音を解放する (シーンの Exit で呼ぶ)
    void Exit();

    //! @brief 最初の演出からやり直す (後ろの職業も選び直す)
    void Replay();

    //! @brief 後ろに出す職業を指定する (確認用)
    void SetJob(UI::Job job) { job_ = job; }

    void Update(float delta_time);

    //! @brief ロゴの後ろの、職業の絵を描く
    void DrawBack();

    //! @brief ロゴを描く
    void Draw();

    //! @brief 最初の演出(文字が全部落ちて帯が開く)が終わったか
    bool IsIntroEnd() const;

    //! @brief 着地した時の画面の揺れ(1280x720 基準。背景も一緒に揺らすのに使う)
    float GetShakeX() const;
    float GetShakeY() const;

private:
    //! @brief ロゴの1文字
    struct Letter
    {
        std::string text_;                 //!< 文字(UTF-8)
        bool        is_strong_ = false;    //!< 強調する文字か(色と大きさを変える)
        float       x_         = 0.0f;     //!< 中心の位置(1280x720 基準)
        float       y_         = 0.0f;
        float       width_     = 0.0f;    //!< 文字の幅と高さ(ピクセル)
        float       height_    = 0.0f;
        float       scale_     = 1.0f;

        float delay_     = 0.0f;     //!< 落ち始める時間(秒)
        bool  is_landed_ = false;    //!< 着地したか
        float offset_y_  = 0.0f;     //!< 本来の位置からのずれと速度
        float speed_y_   = 0.0f;
        float angle_     = 0.0f;    //!< 傾き(ラジアン)と速度
        float spin_      = 0.0f;
        float squash_    = 0.0f;    //!< つぶれ具合(0.0〜1.0)
    };

    //! @brief 着地した時や跳ねた時に飛び散る光
    struct Spark
    {
        float        x_, y_;
        float        speed_x_, speed_y_;
        float        life_;    //!< 残り時間(秒)
        float        size_;
        unsigned int color_;
    };

    //! @brief 音の種類(ファイル名と音量は PoittersPoint_TitleLogo.cpp の SE_FILES に書く)
    enum Se
    {
        SeLand,        //!< 文字の着地
        SeLandLast,    //!< 最後の文字の着地
        SeRibbon,      //!< 帯が開く

        SeCount,
    };

    void playSe(Se se);
    void layout();
    void updateAction(float dt);
    void hitAction();
    void drawAction();
    void addSparks(float x, float y, int count, unsigned int color);
    void drawLetter(const Letter& letter, int index);
    void drawRibbon();

    std::vector<Letter> letters_;
    std::vector<Spark>  sparks_;

    float time_      = 0.0f;     //!< 演出が始まってからの時間(秒)
    float land_time_ = -1.0f;    //!< 最後の文字が着地した時間(秒。まだなら負)
    float shake_     = 0.0f;     //!< 画面の揺れの強さ

    UI::Job job_ = UI::Job::Wizard;    //!< 後ろに出す職業

    float  action_time_ = 0.0f;    //!< 技が始まってからの時間(秒)。負なら始まるまでの待ち時間
    float  action_dir_  = 1.0f;    //!< 技の向き(1 で左から右、-1 で右から左)
    size_t target_      = 0;       //!< 手裏剣で狙う文字の番号

    std::vector<int> se_;    //!< 音のハンドル(Se の順番)

    int font_logo_   = -1;
    int font_ribbon_ = -1;
};

}    // namespace PoittersPoint
