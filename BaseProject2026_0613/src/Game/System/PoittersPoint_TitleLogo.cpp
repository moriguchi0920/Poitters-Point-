//---------------------------------------------------------------------------
//! @file   PoittersPoint_TitleLogo.cpp
//! @brief  タイトル画面の動くロゴ
//---------------------------------------------------------------------------
#include "PoittersPoint_TitleLogo.h"
#include "PoittersPoint_Font.h"
#include "PoittersPoint_JobEmblem.h"
#include "PoittersPoint_UI.h"
#include "PoittersPoint_UITheme.h"

#include <algorithm>
#include <cmath>

namespace PoittersPoint {

namespace {
//------------------------------------------------------------------
// ゲームの名前 (仮。決まったらここを書き換える)
// 文字の数が変わっても、画面の幅に収まるように自動で並ぶ
//------------------------------------------------------------------
constexpr const char* LOGO_RIBBON = u8"異世界";      //!< 帯の中の小さい文字
constexpr const char* LOGO_NORMAL = u8"ポイポイ";    //!< 金色の文字
constexpr const char* LOGO_STRONG = u8"大乱闘";      //!< 赤い強調文字

//------------------------------------------------------------------
// 音 (仮。ファイルを同じ名前で置き換えれば差し替えられる)
//------------------------------------------------------------------
struct SeFile
{
    const char* path_;
    int         volume_;    //!< 0(無音)〜255
};
constexpr SeFile SE_FILES[] = {
    {    "data/Game/SE/Title/Land.wav", 170},
    {"data/Game/SE/Title/LandLast.wav", 220},
    {  "data/Game/SE/Title/Ribbon.wav", 170},
};

// 位置 (1280x720 基準)
constexpr float LOGO_X         = 640.0f;
constexpr float LOGO_Y         = 300.0f;
constexpr float LOGO_MAX_WIDTH = 1080.0f;
constexpr float RIBBON_Y       = 170.0f;

// 動き
constexpr float DROP_START    = 0.4f;       //!< 最初の文字が落ち始める時間(秒)
constexpr float DROP_INTERVAL = 0.13f;      //!< 次の文字が落ち始めるまでの間隔(秒)
constexpr float DROP_HEIGHT   = 420.0f;     //!< 落ち始める高さ
constexpr float GRAVITY       = 6500.0f;    //!< 落ちる時の加速度
constexpr float SPRING        = 190.0f;     //!< 元の位置に戻る強さ
constexpr float DAMPING       = 7.0f;       //!< 揺れが収まる速さ
constexpr float RIBBON_TIME   = 0.45f;      //!< 帯が開く時間(秒)
constexpr float SHINE_CYCLE   = 4.0f;       //!< 光が走る間隔(秒)

// 職業の技
constexpr float ACTION_HIT = 0.20f;    //!< 技が始まってから当たるまでの時間(秒)
constexpr float ACTION_END = 1.0f;     //!< 技が終わるまでの時間(秒)

//! @brief UTF-8 の文字列を1文字ずつに分ける
std::vector<std::string> SplitUtf8(const std::string& text)
{
    std::vector<std::string> result;
    for(char c : text) {
        // 2バイト目以降(10xxxxxx)は前の文字の続き
        if((static_cast<unsigned char>(c) & 0xC0) == 0x80 && !result.empty())
            result.back() += c;
        else
            result.push_back(std::string(1, c));
    }
    return result;
}

//! @brief start 〜 end の範囲の乱数
float Random(float start, float end)
{
    return start + (end - start) * static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
}

//! @brief 色を混ぜる(t = 0.0 で a、1.0 で b)
unsigned int MixColor(const int (&a)[3], const int (&b)[3], float t)
{
    auto mix = [t](int from, int to) { return static_cast<int>(static_cast<float>(from) + static_cast<float>(to - from) * t); };
    return GetColor(mix(a[0], b[0]), mix(a[1], b[1]), mix(a[2], b[2]));
}
}    // namespace

//===========================================================================
// 初期化・終了
//===========================================================================
void TitleLogo::Init()
{
    font_logo_   = CreateUtf8Font(static_cast<int>(UI::Size(150)), 9, static_cast<int>(UI::Size(8)));
    font_ribbon_ = CreateUtf8Font(static_cast<int>(UI::Size(44)), 9, 2);

    static_assert(std::size(SE_FILES) == SeCount, "SE_FILES と Se の数を合わせてください");
    for(const auto& file : SE_FILES) {
        const int handle = LoadSoundMem(file.path_);
        ChangeVolumeSoundMem(file.volume_, handle);
        se_.push_back(handle);
    }

    layout();
    Replay();
}

void TitleLogo::playSe(Se se)
{
    if(se < static_cast<int>(se_.size()))
        PlaySoundMem(se_[se], DX_PLAYTYPE_BACK);
}

void TitleLogo::Exit()
{
    for(int* font : {&font_logo_, &font_ribbon_}) {
        if(*font != -1)
            DeleteFontToHandle(*font);
        *font = -1;
    }
    for(int handle : se_) {
        if(handle != -1)
            DeleteSoundMem(handle);
    }
    se_.clear();
    letters_.clear();
    sparks_.clear();
}

//---------------------------------------------------------------------------
// 文字を並べる
//---------------------------------------------------------------------------
void TitleLogo::layout()
{
    auto add = [this](const char* text, bool is_strong) {
        for(const auto& c : SplitUtf8(text)) {
            Letter letter;
            letter.text_      = c;
            letter.is_strong_ = is_strong;
            letter.scale_     = is_strong ? 1.12f : 1.0f;
            letter.width_     = static_cast<float>(GetDrawStringWidthToHandle(c.c_str(), static_cast<int>(c.size()), font_logo_));
            letter.height_    = static_cast<float>(GetFontSizeToHandle(font_logo_));
            letters_.push_back(letter);
        }
    };
    letters_.clear();
    add(LOGO_NORMAL, false);
    add(LOGO_STRONG, true);

    // 横幅(1280x720 基準)。長すぎる時は全体を縮める
    float total = 0.0f;
    for(const auto& letter : letters_) total += letter.width_ * letter.scale_ / UI::X(1.0f);
    const float shrink = std::min(LOGO_MAX_WIDTH / std::max(total, 1.0f), 1.0f);

    float x = LOGO_X - total * shrink * 0.5f;
    for(auto& letter : letters_) {
        letter.scale_     *= shrink;
        const float width  = letter.width_ * letter.scale_ / UI::X(1.0f);
        letter.x_          = x + width * 0.5f;
        letter.y_          = LOGO_Y;
        x                 += width;
    }
}

void TitleLogo::Replay()
{
    time_      = 0.0f;
    land_time_ = -1.0f;
    shake_     = 0.0f;

    job_         = UI::PickRandomJob();
    action_time_ = -0.8f;
    action_dir_  = 1.0f;
    target_      = letters_.empty() ? 0 : static_cast<size_t>(GetRand(static_cast<int>(letters_.size()) - 1));
    sparks_.clear();

    for(size_t i = 0; i < letters_.size(); ++i) {
        auto& letter      = letters_[i];
        letter.delay_     = DROP_START + DROP_INTERVAL * static_cast<float>(i);
        letter.is_landed_ = false;
        letter.offset_y_  = -DROP_HEIGHT;
        letter.speed_y_   = 0.0f;
        letter.angle_     = (i % 2 == 0) ? -0.5f : 0.5f;
        letter.spin_      = 0.0f;
        letter.squash_    = 0.0f;
    }
}

//===========================================================================
// 更新
//===========================================================================
void TitleLogo::Update(float delta_time)
{
    // 読み込みなどで画面が止まった直後に、動きが飛ばないようにする
    const float dt = std::min(delta_time, 1.0f / 30.0f);

    time_  += dt;
    shake_  = std::max(shake_ - shake_ * 9.0f * dt, 0.0f);

    for(size_t i = 0; i < letters_.size(); ++i) {
        auto& letter = letters_[i];
        if(time_ < letter.delay_)
            continue;

        if(!letter.is_landed_) {
            // 落下中。着地に近づくほど傾きをまっすぐに戻す
            letter.speed_y_  += GRAVITY * dt;
            letter.offset_y_ += letter.speed_y_ * dt;
            letter.angle_    -= letter.angle_ * 8.0f * dt;

            if(letter.offset_y_ >= 0.0f) {
                letter.is_landed_ = true;
                letter.offset_y_  = 0.0f;
                letter.speed_y_   = -320.0f;
                letter.squash_    = 1.0f;

                // 強調する文字は強く揺らす
                shake_ = letter.is_strong_ ? 13.0f : 7.0f;
                addSparks(letter.x_, letter.y_ + 70.0f, letter.is_strong_ ? 18 : 10, GetColor(255, 200, 80));

                if(i + 1 == letters_.size()) {
                    land_time_ = time_;
                    playSe(SeLandLast);
                    playSe(SeRibbon);
                }
                else {
                    playSe(SeLand);
                }
            }
            continue;
        }

        // 着地後はばねのように元の位置へ戻る
        letter.speed_y_  += (-SPRING * letter.offset_y_ - DAMPING * letter.speed_y_) * dt;
        letter.offset_y_ += letter.speed_y_ * dt;
        letter.spin_     += (-SPRING * 0.6f * letter.angle_ - DAMPING * 0.6f * letter.spin_) * dt;
        letter.angle_    += letter.spin_ * dt;
        letter.squash_   -= letter.squash_ * 10.0f * dt;
    }

    updateAction(dt);

    for(auto& spark : sparks_) {
        spark.speed_y_ += 700.0f * dt;
        spark.x_       += spark.speed_x_ * dt;
        spark.y_       += spark.speed_y_ * dt;
        spark.life_    -= dt;
    }
    std::erase_if(sparks_, [](const Spark& spark) { return spark.life_ <= 0.0f; });
}

//---------------------------------------------------------------------------
// 職業の技
//---------------------------------------------------------------------------
void TitleLogo::updateAction(float dt)
{
    if(!IsIntroEnd() || letters_.empty())
        return;

    const float before  = action_time_;
    action_time_       += dt;

    // 当たった瞬間に1回だけ、文字を動かす
    if(before < ACTION_HIT && action_time_ >= ACTION_HIT)
        hitAction();

    // 終わったら、少し待ってからもう一度
    if(action_time_ >= ACTION_END) {
        action_time_ = -Random(1.0f, 2.0f);
        action_dir_  = rand() % 2 == 0 ? 1.0f : -1.0f;
        target_      = static_cast<size_t>(rand()) % letters_.size();
    }
}

void TitleLogo::hitAction()
{
    const unsigned int color = UI::GetJobColor(job_);

    switch(job_) {
    case UI::Job::Wizard:
        // 魔法で全部の文字がふわっと浮く(隣の文字と逆に傾ける)
        shake_ = 3.0f;
        for(size_t i = 0; i < letters_.size(); ++i) {
            letters_[i].speed_y_ -= 330.0f;
            letters_[i].spin_    += i % 2 == 0 ? 2.5f : -2.5f;
            addSparks(letters_[i].x_, letters_[i].y_ + 50.0f, 6, color);
        }
        break;

    case UI::Job::Knight:
        shake_ = 7.0f;
        for(auto& letter : letters_) {
            letter.speed_y_ -= 150.0f;
            letter.spin_    += action_dir_ * 3.0f;
            addSparks(letter.x_, letter.y_, 4, color);
        }
        break;

    case UI::Job::Fighter:
        // 拳の上にある文字だけを強く跳ねさせる
        shake_ = 9.0f;
        for(auto& letter : letters_) {
            const float distance = letter.x_ - LOGO_X;
            if(fabsf(distance) > 200.0f)
                continue;
            letter.speed_y_  = -760.0f;
            letter.spin_    += distance >= 0.0f ? 4.0f : -4.0f;
        }
        addSparks(LOGO_X, LOGO_Y - 40.0f, 26, color);
        break;

    case UI::Job::Ninja:
        shake_                      = 4.0f;
        letters_[target_].speed_y_  = -420.0f;
        letters_[target_].spin_    += action_dir_ * 8.0f;
        addSparks(letters_[target_].x_, letters_[target_].y_, 14, color);
        break;

    default:
        break;
    }
}

void TitleLogo::addSparks(float x, float y, int count, unsigned int color)
{
    for(int i = 0; i < count; ++i) {
        const float angle = Random(-DX_PI_F, 0.0f);    // 上半分に飛ばす
        const float speed = Random(120.0f, 460.0f);
        sparks_.push_back(
            {x, y, cosf(angle) * speed, sinf(angle) * speed, Random(0.35f, 0.8f), Random(2.5f, 6.0f), i % 3 == 0 ? GetColor(255, 255, 255) : color});
    }
}

bool TitleLogo::IsIntroEnd() const
{
    return land_time_ >= 0.0f && time_ >= land_time_ + RIBBON_TIME;
}

float TitleLogo::GetShakeX() const
{
    return sinf(time_ * 83.0f) * shake_;
}

float TitleLogo::GetShakeY() const
{
    return cosf(time_ * 97.0f) * shake_;
}

//===========================================================================
// 描画
//===========================================================================
void TitleLogo::DrawBack()
{
    if(land_time_ < 0.0f)
        return;

    // ロゴが揃ってから、大きくなりながら現れる
    const float appear = std::min((time_ - land_time_) / 0.6f, 1.0f);
    const float ease   = 1.0f - (1.0f - appear) * (1.0f - appear);

    // 技の勢い。少し溜めてから一気に出して、ゆっくり戻る
    float power = 0.0f;
    if(action_time_ >= 0.0f) {
        if(action_time_ < ACTION_HIT * 0.6f)
            power = -0.3f * action_time_ / (ACTION_HIT * 0.6f);
        else if(action_time_ < ACTION_HIT)
            power = -0.3f + 1.3f * (action_time_ - ACTION_HIT * 0.6f) / (ACTION_HIT * 0.4f);
        else
            power = std::max(1.0f - (action_time_ - ACTION_HIT) / 0.5f, 0.0f);
    }
    // 魔法陣は線だけなので、ほかの絵より大きくする
    const bool is_wizard = job_ == UI::Job::Wizard;
    UI::DrawJob(job_, LOGO_X + GetShakeX(), LOGO_Y - (is_wizard ? 20.0f : 5.0f) + GetShakeY(), is_wizard ? 275.0f : 235.0f, time_, ease, power);
}

//---------------------------------------------------------------------------
// 技の、ロゴより手前に見える部分
//---------------------------------------------------------------------------
void TitleLogo::drawAction()
{
    if(!IsIntroEnd() || action_time_ < 0.0f)
        return;

    const float after = action_time_ - ACTION_HIT;    // 当たってからの時間(秒)

    switch(job_) {
    case UI::Job::Wizard:
        {
            // 魔法陣が大きく広がりながら消える
            const float t = after / 0.6f;
            if(t >= 0.0f && t < 1.0f)
                UI::DrawMagicCircle(LOGO_X, LOGO_Y - 20.0f, 275.0f + 440.0f * t, time_, 0.7f * (1.0f - t));
            break;
        }
    case UI::Job::Knight:
        {
            // ロゴを斜めに横切る細長い光。先端が走り抜けてから、後ろが追いついて消える
            const float head = std::clamp(action_time_ / ACTION_HIT, 0.0f, 1.0f);
            const float tail = std::clamp((action_time_ - ACTION_HIT * 0.7f) / 0.25f, 0.0f, 1.0f);
            if(tail >= 1.0f)
                break;

            const float sx = LOGO_X - action_dir_ * 620.0f;
            const float sy = LOGO_Y + 110.0f;
            const float dx = action_dir_ * 1240.0f;
            const float dy = -220.0f;
            const float ax = UI::X(sx + dx * tail);
            const float ay = UI::Y(sy + dy * tail);
            const float bx = UI::X(sx + dx * head);
            const float by = UI::Y(sy + dy * head);
            const float mx = (ax + bx) * 0.5f;
            const float my = (ay + by) * 0.5f;

            SetDrawBlendMode(DX_BLENDMODE_ADD, 200);
            DrawQuadrangleAA(ax, ay, mx, my - UI::Size(20.0f), bx, by, mx, my + UI::Size(20.0f), UI::Theme::Blue(), TRUE);
            SetDrawBlendMode(DX_BLENDMODE_ADD, 255);
            DrawQuadrangleAA(ax, ay, mx, my - UI::Size(8.0f), bx, by, mx, my + UI::Size(8.0f), GetColor(255, 255, 255), TRUE);
            break;
        }
    case UI::Job::Fighter:
        {
            // 当たった所から広がる輪
            const float t = after / 0.4f;
            if(t < 0.0f || t >= 1.0f)
                break;
            for(float scale : {1.0f, 0.7f}) {
                SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(255.0f * (1.0f - t)));
                DrawCircleAA(UI::X(LOGO_X),
                             UI::Y(LOGO_Y - 40.0f),
                             UI::Size((60.0f + 380.0f * t) * scale),
                             64,
                             GetColor(255, 170, 70),
                             FALSE,
                             UI::Size(10.0f * (1.0f - t) + 1.0f));
            }
            break;
        }
    case UI::Job::Ninja:
        {
            // 画面の外から文字へ飛び、当たった後は跳ね返って落ちる
            const auto& letter = letters_[target_];
            const float sx     = LOGO_X - action_dir_ * 720.0f;
            const float sy     = LOGO_Y + 230.0f;
            const float spin   = action_dir_ * action_time_ * 28.0f;
            if(after < 0.0f) {
                // 残像を付ける
                for(int i = 3; i >= 0; --i) {
                    const float t = std::max(action_time_ - static_cast<float>(i) * 0.018f, 0.0f) / ACTION_HIT;
                    SetDrawBlendMode(DX_BLENDMODE_ALPHA, i == 0 ? 255 : 110 - i * 28);
                    UI::DrawShuriken(sx + (letter.x_ - sx) * t, sy + (letter.y_ - sy) * t, 40.0f, spin - static_cast<float>(i) * 0.5f);
                }
            }
            else {
                UI::DrawShuriken(letter.x_ - action_dir_ * 260.0f * after, letter.y_ - 420.0f * after + 1500.0f * after * after, 40.0f, -spin);
            }
            break;
        }
    default:
        break;
    }
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void TitleLogo::Draw()
{
    for(size_t i = 0; i < letters_.size(); ++i) drawLetter(letters_[i], static_cast<int>(i));
    drawRibbon();
    drawAction();

    // 飛び散る光
    SetDrawBlendMode(DX_BLENDMODE_ADD, 255);
    for(const auto& spark : sparks_) {
        const float size = spark.size_ * std::min(spark.life_ * 4.0f, 1.0f);
        DrawCircleAA(UI::X(spark.x_), UI::Y(spark.y_), UI::Size(size), 12, spark.color_, TRUE);
    }

    // 最後の文字が着地した瞬間に、画面を光らせる
    const float flash = land_time_ >= 0.0f ? 1.0f - (time_ - land_time_) / 0.35f : 0.0f;
    if(flash > 0.0f) {
        SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(150.0f * flash));
        DrawBoxAA(0.0f, 0.0f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H), GetColor(255, 240, 200), TRUE);
    }
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

//---------------------------------------------------------------------------
// ロゴの1文字
//---------------------------------------------------------------------------
void TitleLogo::drawLetter(const Letter& letter, int index)
{
    if(time_ < letter.delay_)
        return;

    // 着地した後は、隣の文字と少しずつずれて波のように揺れる(急に動き出さないように、少しずつ大きくする)
    const float wave_time = IsIntroEnd() ? time_ - land_time_ - RIBBON_TIME : 0.0f;
    const float wave      = sinf(wave_time * 2.2f - static_cast<float>(index) * 0.6f) * 6.0f * std::min(wave_time, 1.0f);

    const float x    = UI::X(letter.x_ + GetShakeX());
    const float y    = UI::Y(letter.y_ + letter.offset_y_ + wave + GetShakeY());
    const float ex_x = letter.scale_ * (1.0f + 0.25f * letter.squash_);
    const float ex_y = letter.scale_ * (1.0f - 0.30f * letter.squash_);

    auto draw = [&](float offset_x, float offset_y, unsigned int color, unsigned int edge) {
        DrawRotaStringFToHandle(x + offset_x,
                                y + offset_y,
                                ex_x,
                                ex_y,
                                letter.width_ * 0.5f,
                                letter.height_ * 0.5f,
                                letter.angle_,
                                color,
                                font_logo_,
                                edge,
                                FALSE,
                                letter.text_.c_str());
    };

    // 影
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 130);
    draw(UI::Size(7.0f), UI::Size(10.0f), GetColor(0, 0, 0), GetColor(0, 0, 0));
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

    // 上から下へ色を変える(横に細く区切って、少しずつ違う色で描く)
    constexpr int      GOLD_TOP[3]    = {255, 250, 190};
    constexpr int      GOLD_BOTTOM[3] = {255, 150, 20};
    constexpr int      RED_TOP[3]     = {255, 190, 90};
    constexpr int      RED_BOTTOM[3]  = {225, 20, 40};
    constexpr int      BANDS          = 12;
    const unsigned int edge           = letter.is_strong_ ? GetColor(70, 5, 20) : GetColor(75, 35, 10);
    const float        text_top       = y - letter.height_ * ex_y * 0.5f;
    const float        band_h         = letter.height_ * ex_y / static_cast<float>(BANDS);

    for(int i = 0; i < BANDS; ++i) {
        const float t      = static_cast<float>(i) / static_cast<float>(BANDS - 1);
        const int   top    = i == 0 ? 0 : static_cast<int>(text_top + band_h * static_cast<float>(i));
        const int   bottom = i == BANDS - 1 ? WINDOW_H : static_cast<int>(text_top + band_h * static_cast<float>(i + 1));
        if(bottom <= 0 || top >= bottom)
            continue;

        SetDrawArea(0, std::max(top, 0), WINDOW_W, std::min(bottom, static_cast<int>(WINDOW_H)));
        draw(0.0f, 0.0f, letter.is_strong_ ? MixColor(RED_TOP, RED_BOTTOM, t) : MixColor(GOLD_TOP, GOLD_BOTTOM, t), edge);
    }
    SetDrawAreaFull();

    // 時々、左から右へ光が走る
    if(IsIntroEnd()) {
        const float position = fmodf(wave_time, SHINE_CYCLE) * 12.0f - 2.0f;
        const float light    = 1.0f - fabsf(position - static_cast<float>(index)) / 1.4f;
        if(light > 0.0f) {
            SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(170.0f * light));
            draw(0.0f, 0.0f, GetColor(255, 255, 255), GetColor(0, 0, 0));
            SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
        }
    }
}

//---------------------------------------------------------------------------
// ロゴの上の帯
//---------------------------------------------------------------------------
void TitleLogo::drawRibbon()
{
    if(land_time_ < 0.0f)
        return;

    // 中央から左右に開く。少し行き過ぎてから戻す
    const float t    = std::min((time_ - land_time_) / RIBBON_TIME, 1.0f);
    const float back = t - 1.0f;
    const float open = 1.0f + 2.7f * back * back * back + 1.7f * back * back;
    if(open <= 0.0f)
        return;

    const float x = LOGO_X + GetShakeX();
    const float y = RIBBON_Y + GetShakeY() + sinf(time_ * 1.8f) * 3.0f;
    UI::DrawRibbon(x, y, 170.0f, 33.0f, open);

    if(t >= 0.6f) {
        // 字の間を空けて並べる
        const auto  chars = SplitUtf8(LOGO_RIBBON);
        const float count = static_cast<float>(chars.size());
        const float pitch = std::min(82.0f, 300.0f / std::max(count, 1.0f));
        float       cx    = x - pitch * (count - 1.0f) * 0.5f;
        for(const auto& c : chars) {
            UI::DrawLabel(cx, y, c.c_str(), UI::Theme::Text(), font_ribbon_, 0.5f);
            cx += pitch;
        }
    }
}

}    // namespace PoittersPoint
