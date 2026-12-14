//---------------------------------------------------------------------------
//! @file   PoittersPoint_GameSet.cpp
//! @brief  PoittersPointのゲームセットシーン(参加したキャラクターを縦のレーンに並べた結果表示)
//! @details 試合の結果は PoittersPoint_Stage::GetLastResult() から読む。
//!          Clear / GameOver に代わる1つの画面(ToDo A11)。
//!          2D の背景・レーンのパネル・台は Draw()(キャラクターのモデルより前に描く)、
//!          順位などの文字は LateDraw()(モデルより後に描く)で描く。
//!          3D のレーンは、モデルの高さ・幅から求めたカメラの写り方で 2D の位置と対応させる。
//!          表示の位置・大きさは 1280x720 を基準に書き、画面サイズに合わせて拡大縮小する。
//---------------------------------------------------------------------------
// 自分が一番上
#include "PoittersPoint_GameSet.h"
// 自作系
#include "PoittersPoint_Stage.h"
#include "PoittersPoint_Title.h"
#include "Game/System/PoittersPoint_CharacterData.h"
#include "Game/System/PoittersPoint_HUD.h"
#include "Game/System/PoittersPoint_MatchResult.h"
#include "Game/System/PoittersPoint_PhysicsHelper.h"
// システム
#include <System/Scene.h>
#include <System/Component/ComponentModel.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace PoittersPoint {

namespace {
// HUD と同じ作り方。UTF-8 の文字列を受け取るフォントにして日本語の文字化けを防ぐ(文字列は u8"..." で書く)
int CreateUtf8Font(int size, int thick, int edge)
{
    int font = CreateFontToHandle("Meiryo UI", size, thick, DX_FONTTYPE_ANTIALIASING_EDGE_8X8, -1, edge);
    if(font != -1) {
        SetFontCharCodeFormatToHandle(DX_CHARCODEFORMAT_UTF8, font);
    }
    return font;
}

constexpr float FALL_START_DELAY  = 0.30f;    //!< 敗者が倒れ始めるまでの待ち時間(秒。勝者が目立つよう少し遅らせる)
constexpr float HORIZONTAL_FILL   = 0.94f;    //!< レーンが画面の幅のうち使ってよい割合
constexpr float RANK_TEXT_OFFSET  = 78.0f;    //!< レーンの領域の上から順位文字までの距離(1280x720 基準)
constexpr float LABEL_TEXT_OFFSET = 46.0f;    //!< レーンの領域の上から表示名までの距離
constexpr float NAME_TEXT_OFFSET  = 22.0f;    //!< レーンの領域の上からキャラクター名までの距離
}    // namespace

//! @brief 初期化
//! @return 初期化済み
bool PoittersPoint_GameSet::Init()
{
    scale_ = std::min(WINDOW_W / 1280.0f, WINDOW_H / 720.0f);

    font_title_ = CreateUtf8Font(static_cast<int>(px(76.0f)), 9, 5);
    font_rank_  = CreateUtf8Font(static_cast<int>(px(40.0f)), 9, 4);
    font_label_ = CreateUtf8Font(static_cast<int>(px(30.0f)), 8, 3);
    font_name_  = CreateUtf8Font(static_cast<int>(px(22.0f)), 7, 2);
    font_sub_   = CreateUtf8Font(static_cast<int>(px(28.0f)), 9, 3);

    // レーン全体を見渡すカメラ(1単位 = ステージと同じ長さ。位置は layoutCamera で決める)
    auto camera = Scene::Object::Create<Object>("ResultCamera");
    camera->AddComponent<ComponentCamera>();
    if(auto cam = camera->GetComponent<ComponentCamera>()) {
        cam->SetCurrentCamera();
        cam->SetNearFar(1.0f, 2000.0f);
    }
    camera_ = camera;

    buildLanes();
    measureLanes();
    layoutCamera();

    return true;
}

//! @brief 試合結果からレーン(参加したキャラクター全員のモデル)を作る
void PoittersPoint_GameSet::buildLanes()
{
    lanes_.clear();

    const MatchResult& result = PoittersPoint_Stage::GetLastResult();

    // 順位つきの参加者を使う。結果が無い時は勝者だけで組み立てる
    std::vector<MatchResult::Participant> participants = result.participants_;
    if(participants.empty()) {
        for(const auto& winner : result.winners_) {
            MatchResult::Participant participant;
            participant.label_    = winner.label_;
            participant.slot_     = winner.slot_;
            participant.type_     = winner.type_;
            participant.is_human_ = winner.is_human_;
            participant.rank_     = 1;
            participants.push_back(participant);
        }
    }

    for(const auto& participant : participants) {
        Lane lane;
        lane.label_     = participant.label_;
        lane.name_      = GetCharacterData(participant.type_).name_;
        lane.slot_      = participant.slot_;
        lane.rank_      = participant.rank_ == 0 ? 1 : participant.rank_;
        lane.is_winner_ = participant.rank_ == 1;
        lane.color_     = HUD::GetSlotColor(participant.slot_);

        // モデルと待機アニメーションはキャラクターのデータ(PoittersPoint_CharacterData.cpp)から取る
        const auto& data = GetCharacterData(participant.type_);

        auto object = Scene::Object::Create<Object>("ResultLane" + std::to_string(participant.slot_));
        object->SetTranslate({0.0f, floor_y_, 0.0f});    // 横位置は毎フレーム laneX で決める
        object->AddComponent<ComponentModel>(data.model_path_);
        if(auto model = object->GetComponent<ComponentModel>()) {
            std::vector<Animation::Desc> idle_anims;
            for(const auto& anim : data.anims_) {
                if(anim.name_ == "idle")
                    idle_anims.push_back(anim);
            }
            model->SetAnimation(idle_anims);
            model->SetScaleAxisXYZ({model_scale_, model_scale_, model_scale_});
            model->PlayAnimation("idle", true);
            lane.model_ = model;
        }
        lane.object_ = object;

        lanes_.push_back(std::move(lane));
    }
}

//! @brief モデルの実測(高さ・幅・足元を原点に合わせる量)を決める
void PoittersPoint_GameSet::measureLanes()
{
    // 現在の大きさしてから測る(GUI で model_scale_ を変えた時も同じ手順)
    for(auto& lane : lanes_) {
        if(auto model = lane.model_.lock()) {
            model->SetScaleAxisXYZ({model_scale_, model_scale_, model_scale_});
        }
    }

    // 同じモデル・同じ大きさなので、1人ぶん測れば全員に使える
    ComponentModelPtr target;
    for(auto& lane : lanes_) {
        if(auto model = lane.model_.lock()) {
            target = model;
            break;
        }
    }
    if(!target) {
        return;
    }

    // 足元を原点に合わせる前に測る(モデルの移動は無にしてから実測する)
    target->SetTranslate({0.0f, 0.0f, 0.0f});
    PhysicsHelper::Bounds bounds;
    if(!PhysicsHelper::GetModelBounds(target, bounds)) {
        return;    // 実測できない時は既定の高さ・幅のままにする
    }

    const float height = bounds.max_.y - bounds.min_.y;
    const float width  = bounds.max_.x - bounds.min_.x;
    if(height <= 0.0f || width <= 0.0f) {
        return;
    }

    model_height_   = height;
    model_width_    = width;
    model_lift_     = -bounds.min_.y;    // 足元(bounds.min_.y)を原点まで上げる
    measured_scale_ = model_scale_;

    // 倒れる支点が足元になるよう、全員のモデルを上げておく(オブジェクトの原点 = 足元)
    for(auto& lane : lanes_) {
        if(auto model = lane.model_.lock()) {
            model->SetTranslate({0.0f, model_lift_, 0.0f});
        }
    }
}

//! @brief モデルがレーンの領域に収まるカメラ距離と、画面への写り方を決める
void PoittersPoint_GameSet::layoutCamera()
{
    const int count = static_cast<int>(lanes_.size());
    if(count == 0) {
        return;
    }

    const float aspect   = static_cast<float>(WINDOW_W) / static_cast<float>(WINDOW_H);
    const float tan_half = tanf(cam_fov_ * (DX_PI_F / 180.0f) * 0.5f);

    const float region_top    = px(static_cast<float>(lane_top_));
    const float region_bottom = px(static_cast<float>(lane_bottom_));
    const float region_h      = std::max(region_bottom - region_top, 1.0f);

    // 縦(レーンの領域の高さ)と横(画面幅)のうち、大きく必要だった側の距離で決める
    const float half_width = (count - 1) * 0.5f * lane_gap_ + model_width_ * 0.5f;
    const float dist_v     = model_height_ / (tan_half * (region_h / static_cast<float>(WINDOW_H)));
    const float dist_h     = half_width / (tan_half * HORIZONTAL_FILL * aspect);
    cam_dist_              = std::max(std::max(dist_v, dist_h), 1.0f) * cam_margin_;

    // 1単位あたりのピクセル。カメラの高さ・距離が決まると、この写り方で 3D と 2D の位置が合う
    frame_scale_ = static_cast<float>(WINDOW_H) * 0.5f / (cam_dist_ * tan_half);

    // モデルの縦中央がレーンの領域の中央に映る高さまでカメラを上げる(「GAME SET」の帯と重ならないための調整)
    const float model_center  = floor_y_ + model_height_ * 0.5f;
    const float region_center = (region_top + region_bottom) * 0.5f;
    cam_y_                    = model_center + (region_center - static_cast<float>(WINDOW_H) * 0.5f) / frame_scale_;

    if(auto camera = camera_.lock()) {
        if(auto cam = camera->GetComponent<ComponentCamera>()) {
            cam->SetPerspective(cam_fov_, aspect);
            // カメラは水平(位置と注視点の高さを同じ)に保つと、レーンの面(z=0)の写り方が一定になる
            cam->SetPositionAndTarget({0.0f, cam_y_, -cam_dist_}, {0.0f, cam_y_, 0.0f});
        }
    }
}

//! @brief 毎フレーム、レーンの並び・倒れ方・カメラを反映する
void PoittersPoint_GameSet::updateLanes()
{
    if(lanes_.empty()) {
        return;
    }
    if(measured_scale_ != model_scale_) {
        measureLanes();
    }

    layoutCamera();

    const float scene_time = GetSceneTime();
    const float delta_time = GetDeltaTime();

    for(size_t i = 0; i < lanes_.size(); ++i) {
        auto object = lanes_[i].object_.lock();
        if(!object) {
            continue;
        }

        if(lanes_[i].is_winner_) {
            // 勝者は立ったまま、ゆっくり回してキャラクターが見えるようにする
            lanes_[i].angle_  = 0.0f;
            lanes_[i].spin_  += win_spin_ * delta_time;
        }
        else {
            // 敗者は少し遅れて、最初はゆっくり・だんだん速く倒す(脱落演出と同じ緩急)
            const float t    = std::clamp((scene_time - FALL_START_DELAY) / fall_time_, 0.0f, 1.0f);
            lanes_[i].angle_ = fall_angle_ * t * t;
            lanes_[i].spin_  = 0.0f;
        }

        // 原点(足元)をレーンの位置へ置き、足元を支点に倒す・回す
        object->SetTranslate({laneX(i), floor_y_, 0.0f});
        object->SetRotationAxisXYZ({lanes_[i].angle_, lane_yaw_ + lanes_[i].spin_, 0.0f});
    }
}

//! @brief i 番目のレーンの横位置(0 が画面中央。1位が左端)
float PoittersPoint_GameSet::laneX(size_t index) const
{
    const float count = static_cast<float>(lanes_.size());
    return (static_cast<float>(index) - (count - 1.0f) * 0.5f) * lane_gap_;
}

//! @brief 更新
void PoittersPoint_GameSet::Update()
{
    updateLanes();

    if(is_changed_) {
        return;
    }
    // 決定入力(Space / Enter)または一定時間でタイトルへ戻る(1ゲーム想定。リトライはしない)
    const bool decide = Input::IsKeyDown(KEY_INPUT_SPACE) || Input::IsKeyDown(KEY_INPUT_RETURN);
    if(decide || return_time_ <= GetSceneTime()) {
        is_changed_ = true;
        Scene::Change(Scene::GetScene<PoittersPoint_Title>());
    }
}

//! @brief 終了
void PoittersPoint_GameSet::Exit()
{
    for(int* font : {&font_title_, &font_rank_, &font_label_, &font_name_, &font_sub_}) {
        if(*font != -1) {
            DeleteFontToHandle(*font);
            *font = -1;
        }
    }
}

//! @brief 描画(背景・レーンのパネル・台。キャラクターのモデルより前に描く)
void PoittersPoint_GameSet::Draw()
{
    const float sw = static_cast<float>(WINDOW_W);
    const float sh = static_cast<float>(WINDOW_H);

    const unsigned int gold = GetColor(255, 200, 60);

    // 試合の場面を消して、結果だけが見えるようにする
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 235);
    DrawBoxAA(0.0f, 0.0f, sw, sh, GetColor(16, 20, 38), TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

    const float top    = px(static_cast<float>(lane_top_));
    const float bottom = px(static_cast<float>(lane_bottom_));
    const float foot_y = screenY(floor_y_);    // 全キャラクターの足元の位置(台を描く場所)

    for(size_t i = 0; i < lanes_.size(); ++i) {
        const bool         winner     = lanes_[i].is_winner_;
        const unsigned int slot_color = lanes_[i].color_;
        const float        center     = screenX(laneX(i));
        const float        half       = lane_gap_ * 0.5f * frame_scale_;
        const float        left       = center - half;
        const float        right      = center + half;

        // 列の背景(勝者の列だけ明るく)
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, winner ? 62 : 34);
        DrawBoxAA(left, top, right, bottom, winner ? GetColor(74, 60, 22) : GetColor(28, 34, 54), TRUE);
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

        // 台(足元の楕円)。勝者は金色、敗者は枠の色
        const float rx = std::max(model_width_ * 0.8f * frame_scale_, 8.0f);
        const float ry = rx * 0.30f;
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, winner ? 200 : 120);
        DrawOvalAA(center, foot_y, rx, ry, 48, winner ? GetColor(96, 76, 20) : GetColor(26, 30, 46), TRUE);
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, winner ? 255 : 170);
        DrawOvalAA(center, foot_y, rx, ry, 48, winner ? gold : slot_color, FALSE);
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

        // 列の枠(その人の枠の色)
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, winner ? 230 : 130);
        DrawLineAA(left, top, left, bottom, slot_color);
        DrawLineAA(right, top, right, bottom, slot_color);
        DrawLineAA(left, top, right, top, slot_color);
        DrawLineAA(left, bottom, right, bottom, slot_color);
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    }
}

//! @brief 描画(UI。「GAME SET」の帯・順位・勝敗。キャラクターのモデルより後に描く)
void PoittersPoint_GameSet::LateDraw()
{
    const MatchResult& result = PoittersPoint_Stage::GetLastResult();

    const float sw = static_cast<float>(WINDOW_W);
    const float sh = static_cast<float>(WINDOW_H);
    const float cx = px(640.0f);

    const unsigned int gold  = GetColor(255, 200, 60);
    const unsigned int black = GetColor(0, 0, 0);
    const unsigned int dim   = GetColor(150, 160, 180);

    // 「GAME SET」の帯(HUD の決着演出の帯と同じ色)
    const float band_y = px(static_cast<float>(band_y_));
    const float band_h = px(34.0f);
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 215);
    DrawBoxAA(0.0f, band_y - band_h, sw, band_y + band_h, black, TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    DrawBoxAA(0.0f, band_y - band_h - px(3.0f), sw, band_y - band_h, gold, TRUE);
    DrawBoxAA(0.0f, band_y + band_h, sw, band_y + band_h + px(3.0f), gold, TRUE);
    drawTextCenter(cx, band_y, "GAME SET", gold, font_title_, GetColor(255, 255, 255));

    // 時間切れで決着した時は、その理由を帯の上に小さく出す
    if(result.reason_ == MatchResult::Reason::TimeUp) {
        DrawStringFToHandle(px(16.0f), band_y - band_h - px(34.0f), "TIME UP", GetColor(235, 240, 250), font_sub_, black);
    }

    // 同列1位(複数の勝者)は、レーンの上に順位が並ぶことを添える
    if(result.winners_.size() >= 2) {
        drawTextCenter(cx, band_y + band_h + px(20.0f), u8"同列1位", gold, font_sub_, black);
    }

    // 各レーンの順位・表示名・キャラクター名(モデルより後に描くので、上から被っても読める)
    const float rank_y  = px(static_cast<float>(lane_top_)) - px(RANK_TEXT_OFFSET);
    const float label_y = px(static_cast<float>(lane_top_)) - px(LABEL_TEXT_OFFSET);
    const float name_y  = px(static_cast<float>(lane_top_)) - px(NAME_TEXT_OFFSET);
    for(size_t i = 0; i < lanes_.size(); ++i) {
        const float       center    = screenX(laneX(i));
        const bool        winner    = lanes_[i].is_winner_;
        const std::string rank_text = std::to_string(lanes_[i].rank_) + u8"位";
        drawTextCenter(center, rank_y, rank_text.c_str(), winner ? gold : dim, font_rank_, black);
        drawTextCenter(center, label_y, lanes_[i].label_.c_str(), lanes_[i].color_, font_label_, black);
        drawTextCenter(center, name_y, lanes_[i].name_.c_str(), GetColor(255, 255, 255), font_name_, black);
    }

    // 操作プレイヤーの勝ち負け(HUD の決着演出にあった仮表示をここへ移した)
    const bool human_win = std::any_of(result.participants_.begin(), result.participants_.end(), [](const MatchResult::Participant& participant) {
        return participant.is_human_ && participant.rank_ == 1;
    });
    drawTextCenter(cx, sh - px(80.0f), human_win ? "YOU WIN!" : "YOU LOSE...", human_win ? gold : GetColor(140, 170, 255), font_sub_, black);

    // タイトルへ戻る案内(点滅)
    if((GetNowCount() / 400) % 2 == 0) {
        drawTextCenter(cx, sh - px(30.0f), u8"Space または Enter で タイトルへ", GetColor(255, 255, 140), font_sub_, black);
    }
}

//! @brief GUI表示
void PoittersPoint_GameSet::GUI()
{
    ImGui::DragInt("BandTop", &band_y_);
    ImGui::DragInt("LaneTop", &lane_top_);
    ImGui::DragInt("LaneBottom", &lane_bottom_);
    ImGui::DragFloat("LaneGap", &lane_gap_, 0.5f, 8.0f, 90.0f, "%.1f");
    ImGui::DragFloat("LaneYaw", &lane_yaw_, 1.0f, -180.0f, 180.0f, "%.1f");
    ImGui::DragFloat("ModelScale", &model_scale_, 0.001f, 0.02f, 0.30f, "%.3f");
    ImGui::DragFloat("CamFov", &cam_fov_, 1.0f, 20.0f, 100.0f, "%.1f");
    ImGui::DragFloat("CamMargin", &cam_margin_, 0.01f, 1.00f, 2.00f, "%.2f");
    ImGui::DragFloat("FallAngle", &fall_angle_, 1.0f, 0.0f, 180.0f, "%.1f");
    ImGui::DragFloat("FallTime", &fall_time_, 0.01f, 0.10f, 3.00f, "%.2f");
    ImGui::DragFloat("WinSpin", &win_spin_, 1.0f, 0.0f, 360.0f, "%.1f");
    ImGui::DragFloat("ReturnTime", &return_time_, 0.1f, 1.0f, 20.0f, "%.1f");
    ImGui::Text("Lanes %d  CamDist %.1f  PixelPerUnit %.2f", static_cast<int>(lanes_.size()), cam_dist_, frame_scale_);
}

void PoittersPoint_GameSet::drawTextCenter(float x, float y, const char* text, unsigned int color, int font, unsigned int edge_color) const
{
    if(font == -1 || text == nullptr) {
        return;
    }
    const float w = textWidth(text, font);
    const float h = static_cast<float>(GetFontSizeToHandle(font));
    DrawStringFToHandle(x - w * 0.5f, y - h * 0.5f, text, color, font, edge_color);
}

float PoittersPoint_GameSet::textWidth(const char* text, int font) const
{
    return static_cast<float>(GetDrawStringWidthToHandle(text, static_cast<int>(std::strlen(text)), font));
}

}    // namespace PoittersPoint
