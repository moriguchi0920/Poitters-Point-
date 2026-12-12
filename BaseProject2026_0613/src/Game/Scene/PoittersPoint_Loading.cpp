//---------------------------------------------------------------------------
//! @file   PoittersPoint_Loading.cpp
//! @brief  ローディングシーン (タイトル → ローディング → キャラクターセレクト)
//---------------------------------------------------------------------------
#include "PoittersPoint_Loading.h"
#include "PoittersPoint_CharacterSelect.h"

#include <Game/System/PoittersPoint_CharacterData.h>
#include <Game/System/PoittersPoint_Font.h>
#include <Game/System/PoittersPoint_UI.h>
#include <Game/System/PoittersPoint_UITheme.h>

#include <System/Graphics/Animation.h>
#include <System/Graphics/Model.h>
#include <System/Graphics/ResourceModel.h>

#include <algorithm>
#include <cmath>
#include <set>
#include <string>

namespace PoittersPoint {

namespace {
//! 最低でも表示しておく時間(秒)。読み込みが速い時に一瞬だけ映って、ちらついて見えるのを防ぐ
constexpr float MIN_SHOW_TIME = 1.0f;

//! 読み込みが終わるまでにゲージが伸びる上限。残りは終わった時に一気に伸ばす
constexpr float PROGRESS_LIMIT = 0.9f;

constexpr float FADE_TIME = 0.25f;    //!< 明るくなる・暗くなる時間(秒)

// 丸いゲージ(1280x720 基準)
constexpr float GAUGE_X = 640.0f;
constexpr float GAUGE_Y = 270.0f;
constexpr float GAUGE_R = 190.0f;

//! 遊び方のヒント。表示するたびに、この中から1つ選ぶ
constexpr const char* TIPS[] = {
    u8"W A S D で移動、Space でジャンプ！",
    u8"E で近くの物をつかんで、もう一度 E でなげつけよう！",
    u8"岩・丸太・スライム… 落ちている物はぜんぶ武器になる！",
};
}    // namespace

bool PoittersPoint_Loading::Init()
{
    image_back_   = LoadGraph("data/Game/Image/c_b_.png");
    font_percent_ = CreateUtf8Font(static_cast<int>(UI::Size(64)), 9, 4);
    font_loading_ = CreateUtf8Font(static_cast<int>(UI::Size(38)), 9, 2);
    font_tip_     = CreateUtf8Font(static_cast<int>(UI::Size(26)), 7, 0);
    tip_          = TIPS[GetRand(static_cast<int>(std::size(TIPS)) - 1)];
    fade_         = 1.0f;
    job_          = UI::PickRandomJob();

    // タイトルで SPACE を押した音。タイトルで鳴らすと、シーンが変わる時に途切れるのでここで鳴らす
    // (この画面は必ず MIN_SHOW_TIME 以上表示するので、最後まで鳴る)
    se_start_ = LoadSoundMem("data/Game/SE/Title/Start.wav");
    ChangeVolumeSoundMem(200, se_start_);
    PlaySoundMem(se_start_, DX_PLAYTYPE_BACK);

    // 全キャラクターのモデルと待機アニメーション(同じファイルは1回だけ)
    std::set<std::string> paths;
    for(int i = 0; i < static_cast<int>(CharacterType::Count); ++i) {
        const auto& data = GetCharacterData(static_cast<CharacterType>(i));

        if(paths.insert(data.model_path_).second) {
            tasks_.push_back([path = data.model_path_, model = std::shared_ptr<Model>()]() mutable {
                if(!model) {
                    // ファイルが無い時は飛ばす(止まらずに次の画面へ進めるように)
                    if(!HelperLib::File::CheckFileExistence(path))
                        return true;

                    model = std::make_shared<Model>();
                    model->load(path);
                    preload_models_.push_back(model);
                    return false;
                }
                // 読み込みは裏で進むので、終わるまで待つ(失敗した時も先へ進む)
                return CheckHandleASyncLoad(*model->resource()) != TRUE;
            });
        }

        for(const auto& anim : data.anims_) {
            if(anim.name_ != "idle" || !paths.insert(anim.file_path_).second)
                continue;

            tasks_.push_back([desc = anim]() {
                // 一度作るとファイルの中身が共有の場所に残り、次からはそれが使われる
                if(HelperLib::File::CheckFileExistence(desc.file_path_)) {
                    Animation animation(&desc, 1);
                }
                return true;
            });
        }
    }
    return true;
}

void PoittersPoint_Loading::Update()
{
    // 読み込みで画面が止まる前に、ローディング画面を1回表示する
    if(!is_drawn_ || is_changed_)
        return;

    const float delta_time  = GetDeltaTime();
    time_                  += delta_time;
    anim_time_             += std::min(delta_time, 1.0f / 30.0f);    // 読み込みで画面が止まっても、動きが飛ばないようにする

    // 1フレームに1つずつ進める
    if(task_index_ < tasks_.size() && tasks_[task_index_]())
        ++task_index_;

    // モデル1つの読み込みがどこまで進んだかは分からないので、終わるまでは時間に合わせて少しずつ伸ばす
    // (だんだん遅くなるので上限には届かない。止まって見えないようにするため)
    const bool  is_finished = task_index_ >= tasks_.size() && time_ >= MIN_SHOW_TIME;
    const float target      = is_finished ? 1.0f : PROGRESS_LIMIT * (1.0f - expf(-time_ / 1.5f));
    progress_               = std::min(progress_ + delta_time * 2.0f, target);

    // 最初は明るくしていき、読み込みが終わったら暗くしてから次へ進む
    const float fade_step = std::min(delta_time, 1.0f / 30.0f) / FADE_TIME;
    if(progress_ < 1.0f) {
        fade_ = std::max(fade_ - fade_step, 0.0f);
        return;
    }
    fade_ += fade_step;
    if(fade_ >= 1.0f) {
        fade_       = 1.0f;
        is_changed_ = true;
        Scene::Change(Scene::GetScene<PoittersPoint_CharacterSelect>());
    }
}

void PoittersPoint_Loading::LateDraw()
{
    UI::DrawBackground(image_back_, anim_time_, 0.0f, 0.0f, 165);
    drawGauge();

    // 「NOW LOADING...」(点の数が 0〜3 で変わる。文字がずれないように左端は固定)
    const std::string dots(static_cast<size_t>(anim_time_ / 0.3f) % 4, '.');
    UI::DrawRibbon(640.0f, 553.0f, 235.0f, 32.0f);
    UI::DrawLabel(445.0f, 553.0f, ("NOW LOADING" + dots).c_str(), UI::Theme::Text(), font_loading_);

    // ヒント
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 170);
    UI::DrawRoundBox(240.0f, 624.0f, 800.0f, 56.0f, 28.0f, UI::Theme::Groove());
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    UI::DrawLabel(640.0f, 652.0f, tip_, UI::Theme::Text(), font_tip_, 0.5f);

    if(fade_ > 0.0f) {
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(255.0f * fade_));
        DrawBoxAA(0.0f, 0.0f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H), GetColor(0, 0, 0), TRUE);
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    }

    is_drawn_ = true;
}

//! @brief 職業の絵の周りを、金色の光が1周するゲージ
void PoittersPoint_Loading::drawGauge()
{
    UI::DrawJob(job_, GAUGE_X, GAUGE_Y, job_ == UI::Job::Wizard ? GAUGE_R - 14.0f : GAUGE_R * 0.80f, anim_time_ * 2.0f);

    const float cx = UI::X(GAUGE_X);
    const float cy = UI::Y(GAUGE_Y);
    const float r  = UI::Size(GAUGE_R);
    DrawCircleAA(cx, cy, r, 96, UI::Theme::Groove(), FALSE, UI::Size(14.0f));

    // 真上から右回りに伸ばす(短い線をつなげて弧にする)
    constexpr int COUNT = 120;
    const float   start = -DX_PI_F * 0.5f;
    const float   end   = start + DX_TWO_PI_F * progress_;
    for(int i = 0; i < COUNT; ++i) {
        const float a0 = start + DX_TWO_PI_F * static_cast<float>(i) / COUNT;
        const float a1 = std::min(a0 + DX_TWO_PI_F / COUNT + 0.01f, end);    // すき間が出ないように少し重ねる
        if(a0 >= end)
            break;
        DrawLineAA(cx + cosf(a0) * r, cy + sinf(a0) * r, cx + cosf(a1) * r, cy + sinf(a1) * r, UI::Theme::Gold(), UI::Size(8.0f));
    }

    // 先端の光
    const float tip_x = GAUGE_X + cosf(end) * GAUGE_R;
    const float tip_y = GAUGE_Y + sinf(end) * GAUGE_R;
    SetDrawBlendMode(DX_BLENDMODE_ADD, 110);
    DrawCircleAA(UI::X(tip_x), UI::Y(tip_y), UI::Size(20.0f + 4.0f * sinf(anim_time_ * 12.0f)), 32, UI::Theme::Gold(), TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    UI::DrawDiamond(tip_x, tip_y, 13.0f, UI::Theme::Text());

    // 割合。魔法陣は線と重なって読みにくいので、中央を暗くする
    if(job_ == UI::Job::Wizard) {
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, 150);
        DrawCircleAA(cx, cy, UI::Size(84.0f), 64, UI::Theme::Groove(), TRUE);
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    }
    const std::string percent = std::to_string(static_cast<int>(progress_ * 100.0f)) + "%";
    UI::DrawLabel(GAUGE_X, GAUGE_Y, percent.c_str(), UI::Theme::Gold(), font_percent_, 0.5f);
}

void PoittersPoint_Loading::Exit()
{
    tasks_.clear();

    for(int* font : {&font_percent_, &font_loading_, &font_tip_}) {
        if(*font != -1)
            DeleteFontToHandle(*font);
        *font = -1;
    }
    if(se_start_ != -1)
        DeleteSoundMem(se_start_);
    se_start_ = -1;

    if(image_back_ != -1)
        DeleteGraph(image_back_);
    image_back_ = -1;
}

void PoittersPoint_Loading::ReleasePreload()
{
    preload_models_.clear();
}

}    // namespace PoittersPoint
