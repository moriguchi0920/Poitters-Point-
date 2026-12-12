#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_Loading.h
//! @brief  ローディングシーン (タイトル → ローディング → キャラクターセレクト)
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include <Game/System/PoittersPoint_JobEmblem.h>

#include <functional>
#include <memory>
#include <vector>

class Model;

namespace PoittersPoint {

//! @brief ローディングシーン
//! @details キャラクターのモデルとアニメーションを先に読み込んでおき、
//!          キャラクターセレクトに切り替わった時に画面が止まらないようにする。
//!          読み込む物はキャラクターのデータ(PoittersPoint_CharacterData.cpp)から決まるので、
//!          モデルを差し替えた時にここを書き換える必要はない。
class PoittersPoint_Loading : public Scene::Base
{
public:
    BP_CLASS_DECL(PoittersPoint_Loading, u8"(Loading)ポイッターズポイント ローディングシーン");

    bool Init() override;
    void Update() override;
    void LateDraw() override;
    void Exit() override;

    //! @brief 読み込んだ物を解放する (ゲームの終了時に呼ぶ)
    static void ReleasePreload();

private:
    //! @brief 読み込み1つ分。毎フレーム呼ばれ、終わったら true を返す
    using Task = std::function<bool()>;

    std::vector<Task> tasks_;
    size_t            task_index_ = 0;    //!< 今読み込んでいる物の番号

    bool  is_drawn_   = false;    //!< ローディング画面を1回でも表示したか
    bool  is_changed_ = false;    //!< シーンの切り替えを要求したか
    float time_       = 0.0f;     //!< 表示してからの時間(秒)
    float progress_   = 0.0f;     //!< 画面に出すゲージの割合(0.0〜1.0)

    float fade_      = 0.0f;    //!< 画面の暗さ(1.0 で真っ暗)
    float anim_time_ = 0.0f;    //!< 背景・魔法陣の動きの時間(秒)

    UI::Job job_ = UI::Job::Wizard;    //!< ゲージの中に出す職業(毎回ランダム)

    void drawGauge();

    int         image_back_   = -1;         //!< 背景
    int         se_start_     = -1;         //!< スタートの音(タイトルで SPACE を押した時の音)
    int         font_percent_ = -1;         //!< 「50%」
    int         font_loading_ = -1;         //!< 「NOW LOADING」
    int         font_tip_     = -1;         //!< 遊び方のヒント
    const char* tip_          = nullptr;    //!< 今回表示するヒント

    //! @brief 読み込んだモデル
    //! @note  Model が1つも無くなると共通のシェーダーが解放され、次に作る時にまた時間がかかる。
    //!        そのためゲームが終わるまで持っておく
    inline static std::vector<std::shared_ptr<Model>> preload_models_;
};

}    // namespace PoittersPoint
