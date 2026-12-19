//---------------------------------------------------------------------------
//! @file   ComponentSpecialCircleSlash.cpp
//! @brief  必殺技「円形の斬撃」
//---------------------------------------------------------------------------
#include <Game/Component/ComponentSpecialCircleSlash.h>
#include <Game/System/PoittersPoint_AreaHit.h>
#include <Game/System/PoittersPoint_Hit.h>
#include <Game/System/PoittersPoint_LightFx.h>
#include <Game/Object/PoittersPoint_Camera.h>
#include <Game/Object/PoittersPoint_Player.h>
#include <System/Component/ComponentModel.h>
#include <TsubuNova/TsubuFx.h>

#include <algorithm>

namespace {

constexpr float TRAIL_LIFE = 0.22f;              //!< 剣の軌跡が消えるまでの時間(秒。1回転の 9割ほどが残り、円に見える)
constexpr float ARC_HOLD   = 0.12f;              //!< 回り終わってから光の弧が消え始めるまでの時間(秒)
constexpr float ARC_FADE   = 0.4f;               //!< 光の弧が消えていく時間(秒)
constexpr float ARC_STEP   = 4.0f * DegToRad;    //!< 光の弧を細かく分ける角度

//! @brief 斬撃の残光の1本(回り始めから何度回った所から何度の所までに描くか)
struct SlashArc
{
    float from_deg;    //!< 描き始め(回り始めからの角度)
    float to_deg;      //!< 描き終わり
    float radius;      //!< 半径(技の範囲に対する割合)
    float height;      //!< 高さのずれ
    float tilt;        //!< 傾き(半径に対する上下の揺れの割合。弧どうしが交差して見えるように)
    float phase;       //!< 傾きの向き(ラジアン)
    float width;       //!< 太さ(帯の半分の幅)
};
constexpr SlashArc ARCS[] = {
    { 10.0f, 330.0f, 0.72f,  1.0f,  0.10f, 0.0f, 1.3f},
    {240.0f, 560.0f, 0.86f, -0.5f, -0.09f, 1.3f, 1.6f},
    {470.0f, 718.0f,  1.0f,  1.5f,  0.12f, 2.6f, 1.9f},
};
constexpr float FLOOR_OFFSET = 0.3f;    //!< 地面の光を床から浮かせる高さ(床とちらつかないように)
constexpr float SWORD_IN     = 0.3f;    //!< 剣が光から形になるまでの時間(秒)
constexpr float SWORD_OUT    = 0.3f;    //!< 剣が消えていく時間(秒。技の最後)

float EaseOut2(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return 1.0f - (1.0f - t) * (1.0f - t);
}

//! @brief 技を始めてからの時間に合わせた体の向き(度)
float SpinAngle(float time)
{
    using Slash = ComponentSpecialCircleSlash;
    if(time < Slash::CHARGE_TIME) {
        // 溜め: ゆっくり逆にひねる
        return Slash::WINDUP_ANGLE * EaseOut2(time / Slash::CHARGE_TIME);
    }
    const float end = 360.0f * Slash::SPIN_TURNS;
    if(time < Slash::CHARGE_TIME + Slash::SPIN_TIME) {
        // 回転斬り: 最初の一瞬で速さに乗り、ほぼ同じ速さで回り、最後の少しで止まる(回っているのがわかるように)
        const float u = (time - Slash::CHARGE_TIME) / Slash::SPIN_TIME;
        float       k;
        if(u < 0.1f) {
            k = 0.5f * u * u / 0.1f;    // 加速
        }
        else if(u < 0.85f) {
            k = 0.05f + (u - 0.1f);    // 一定の速さ
        }
        else {
            const float v = (u - 0.85f) / 0.15f;
            k             = 0.8f + 0.075f * (2.0f * v - v * v);    // 減速(速さがつながるように)
        }
        k /= 0.875f;
        return Slash::WINDUP_ANGLE + (end - Slash::WINDUP_ANGLE) * std::clamp(k, 0.0f, 1.0f);
    }
    return end;
}

}    // namespace

void ComponentSpecialCircleSlash::Init()
{
    __super::Init();
    SetName<Component>("Special CircleSlash");
    // 光はキャラクターや地面を描いた後に重ねる
    SetPriority(ProcTiming::Draw, ProcPriority::LOWEST);
}

bool ComponentSpecialCircleSlash::OnActivate()
{
    struck_ = false;
    trail_.clear();
    spin_angles_.clear();
    slash_time_ = -1.0f;

    // 溜め: 周りから光が集まり、足元から立ちのぼる(TsubuNova の KnightCharge)
    TsubuFx::Play(TsubuFx::Clip::KnightCharge, GetOwner()->GetTranslate(), float3(0.0f, 1.0f, 0.0f), fx_scale_);
    // 溜めている間、地面が小さく震える
    PoittersPoint::Camera::Shake(CHARGE_TIME, 0.6f);
    return true;
}

void ComponentSpecialCircleSlash::OnUpdateMotion(float time, [[maybe_unused]] float delta_time)
{
    // 溜めが終わったら1回だけ斬る(回り始めに当てる)
    if(!struck_ && CHARGE_TIME <= time) {
        struck_ = true;
        Strike();
    }
}

void ComponentSpecialCircleSlash::OnCancel()
{
    // 軌跡はそのまま消えていくのに任せる
}

void ComponentSpecialCircleSlash::UpdateModel(ComponentModel& model, const matrix& base_matrix)
{
    // 足元(モデル原点)を支点に、モデルのローカルY軸で回す
    matrix spin = cast(MGetRotY(SpinAngle(GetTime()) * DegToRad));
    model.SetMatrix(mul(spin, base_matrix));
}

void ComponentSpecialCircleSlash::Strike()
{
    auto         owner  = GetOwner();
    const float3 center = owner->GetTranslate();

    last_hit_count_ = 0;
    for(auto& target : PoittersPoint::FindCharactersInCircle(center, radius_, height_, owner)) {
        // 自分から外側へ吹き飛ばす
        const float3 dir   = PoittersPoint::HorizontalDirection(center, target->GetTranslate());
        const float3 knock = dir * knockback_ + float3(0.0f, knockback_up_, 0.0f);
        if(!PoittersPoint::ApplyHit(*target, damage_, knock, owner)) {
            continue;    // 無敵の相手
        }
        last_hit_count_++;

        // 当たった所(相手の胸の高さ)に火花。吹き飛ぶ向きへ散らす
        float3 point  = target->GetTranslate();
        point.y      += 11.0f;
        TsubuFx::Play(TsubuFx::Clip::KnightHit, point, dir, fx_scale_);
    }

    // 外へ散る火花と、回り終わった後に弧に沿ってきらめく光の粒(TsubuNova の KnightSlash)
    TsubuFx::Play(TsubuFx::Clip::KnightSlash, center, float3(0.0f, 1.0f, 0.0f), fx_scale_);
    // 斬撃の残光(Draw で描く)
    strike_center_ = center;
    slash_time_    = 0.0f;
    PoittersPoint::Camera::Shake(last_hit_count_ > 0 ? 0.45f : 0.3f, last_hit_count_ > 0 ? 5.0f : 3.0f);
}

void ComponentSpecialCircleSlash::Update()
{
    __super::Update();

    const float dt = GetDeltaTime();
    for(auto& point : trail_) {
        point.age += dt;
    }
    std::erase_if(trail_, [](const TrailPoint& point) { return TRAIL_LIFE < point.age; });

    if(0.0f <= slash_time_) {
        slash_time_ += dt;
        if(SPIN_TIME + ARC_HOLD + ARC_FADE < slash_time_) {
            slash_time_ = -1.0f;
        }
    }
}

void ComponentSpecialCircleSlash::CalcSwordLook(float& reveal, float& power) const
{
    const float time  = GetTime();
    const float total = GetMotionDuration();

    reveal = IsPerforming() ? EaseOut2(time / SWORD_IN) : 0.0f;
    if(IsPerforming() && total - SWORD_OUT < time) {
        reveal *= 1.0f - (time - (total - SWORD_OUT)) / SWORD_OUT;
    }

    if(time < CHARGE_TIME) {
        // 溜め: だんだん強く。溜め切りの直前は明滅して「来る」ことを知らせる
        const float k = time / CHARGE_TIME;
        power         = 0.2f + 0.8f * k * k;
        if(k > 0.7f) {
            power *= 0.8f + 0.2f * sinf(time * 60.0f);
        }
    }
    else if(time < CHARGE_TIME + SPIN_TIME) {
        power = 1.0f;
    }
    else {
        power = 1.0f - 0.7f * EaseOut2((time - CHARGE_TIME - SPIN_TIME) / RECOVER_TIME);
    }
}

bool ComponentSpecialCircleSlash::CalcSwordFrame(PoittersPoint::Sword::SwordFrame& frame) const
{
    auto owner     = GetOwner();
    auto character = dynamic_cast<const PoittersPoint::Player*>(owner);
    auto model     = owner->GetComponent<ComponentModel>();
    if(!character || !model) {
        return false;
    }
    frame = PoittersPoint::Sword::MakeFrameFromHand(model->GetNodeMatrix(character->GetCharacterStatus().hand_bone_));
    return true;
}

void ComponentSpecialCircleSlash::Draw()
{
    __super::Draw();

    namespace Fx = PoittersPoint::LightFx;
    namespace Sw = PoittersPoint::Sword;

    const float3 center = GetOwner()->GetTranslate();
    const float  time   = GetTime();

    //--- 剣(実体と光)。回転斬りの間は軌跡と剣圧を記録する ---
    Sw::SwordFrame frame;
    float          reveal = 0.0f, power = 0.0f;
    CalcSwordLook(reveal, power);
    if(reveal > 0.0f && CalcSwordFrame(frame)) {
        Sw::SwordStyle style;
        style.blade_length = blade_length_;
        style.gold         = color_;
        Sw::Draw(frame, style, reveal, power);

        if(IsPerforming() && CHARGE_TIME <= time && time < CHARGE_TIME + SPIN_TIME + 0.05f) {
            float3 root, tip;
            Sw::GetBladeEnds(frame, style, reveal, root, tip);
            // 軌跡は刃の先の半分だけ(根元まで塗ると、回った時に円盤に見える)
            trail_.push_back({root + (tip - root) * 0.5f, tip, 0.0f});

            // 斬撃の残光: 剣の先の向きを記録する(前の向きから続くように 2π を足し引きして、回った分だけ増やす)
            const float dx = (float)tip.x - (float)center.x, dz = (float)tip.z - (float)center.z;
            if(dx * dx + dz * dz > 0.25f) {
                float angle = atan2f(dz, dx);
                if(!spin_angles_.empty()) {
                    const float prev = spin_angles_.back();
                    while(angle - prev > DX_PI_F) {
                        angle -= DX_TWO_PI_F;
                    }
                    while(angle - prev < -DX_PI_F) {
                        angle += DX_TWO_PI_F;
                    }
                }
                spin_angles_.push_back(angle);
                arc_height_ += ((float)tip.y - (float)center.y - arc_height_) * 0.3f;
            }
        }
    }

    Fx::Begin();

    //--- 溜め: 技の範囲を地面に示す(だんだん濃く。TsubuNova の輪と重ねる) ---
    if(IsPerforming() && time < CHARGE_TIME) {
        const float3 feet = center + float3(0.0f, FLOOR_OFFSET, 0.0f);
        const float  k    = EaseOut2(time / CHARGE_TIME);
        Fx::DrawDisc(feet, radius_, color_, 0.14f * k);
        Fx::DrawRing(feet, radius_, 1.2f, color_, 0.7f * k, 0.1f);
    }

    //--- 斬撃の残光(細く鋭い光の弧) ---
    DrawSlashArcs();

    //--- 剣が描く光の軌跡(刃の先の半分。白く強い) ---
    auto draw_trail = [&](const std::vector<TrailPoint>& list, float life, float strength, const float3& color) {
        if(list.size() < 2) {
            return;
        }
        std::vector<float3> roots, tips;
        std::vector<float>  alphas;
        for(auto& point : list) {
            const float k = 1.0f - point.age / life;
            roots.push_back(point.root);
            tips.push_back(point.tip);
            alphas.push_back(strength * k * k);
        }
        Fx::DrawTrail(roots, tips, alphas, color);
    };
    draw_trail(trail_, TRAIL_LIFE, 1.0f, float3(1.0f, 0.95f, 0.8f));

    Fx::End();
}

void ComponentSpecialCircleSlash::DrawSlashArcs() const
{
    namespace Fx = PoittersPoint::LightFx;

    if(slash_time_ < 0.0f || spin_angles_.size() < 2) {
        return;
    }

    // 回った角度(回り始めから。向きはどちらでもよいよう絶対値)
    const float start = spin_angles_.front();
    const float sign  = spin_angles_.back() >= start ? 1.0f : -1.0f;
    const float swept = std::abs(spin_angles_.back() - start);

    // 回り終わってから少し残し、広がりながら細くなって消える
    const float fade_k = std::clamp((slash_time_ - SPIN_TIME - ARC_HOLD) / ARC_FADE, 0.0f, 1.0f);
    const float alpha  = powf(1.0f - fade_k, 1.5f);
    const float thin   = 1.0f - 0.8f * fade_k;
    const float grow   = 1.0f + 0.08f * fade_k;
    if(alpha <= 0.0f) {
        return;
    }

    for(const auto& arc : ARCS) {
        const float from = arc.from_deg * DegToRad;
        const float to   = arc.to_deg * DegToRad;
        const float head = std::min(to, swept);    // 剣の先がまだ届いていない所は描かない
        if(head <= from) {
            continue;
        }
        const float r = radius_ * arc.radius * grow;

        std::vector<float3> points, flat_sides, up_sides;
        std::vector<float>  widths, fin_widths, alphas;
        for(float s = from;; s += ARC_STEP) {
            s                  = std::min(s, head);
            const float  angle = start + sign * s;
            const float  u     = (s - from) / (to - from);    // 弧の中での位置 0〜1
            const float3 out   = {cosf(angle), 0.0f, sinf(angle)};
            const float  y     = arc_height_ + arc.height + arc.tilt * r * sinf(angle + arc.phase);
            // 両端がとがった三日月(真ん中が一番太い)
            const float w = arc.width * thin * powf(std::max(sinf(DX_PI_F * u), 0.0f), 0.7f);

            points.push_back(strike_center_ + out * r + float3(0.0f, y, 0.0f));
            flat_sides.push_back(out);
            up_sides.push_back({0.0f, 1.0f, 0.0f});
            widths.push_back(w);
            fin_widths.push_back(w * 0.45f);
            alphas.push_back(alpha);
            if(s >= head) {
                break;
            }
        }
        // 外側の色の光 → 白い芯。横から見ても見えるよう、縦向きの薄い帯も重ねる
        std::vector<float> glow_widths = widths;
        for(auto& w : glow_widths) {
            w *= 2.6f;
        }
        std::vector<float> glow_alphas = alphas;
        for(auto& a : glow_alphas) {
            a *= 0.55f;
        }
        Fx::DrawSlash(points, flat_sides, glow_widths, glow_alphas, color_);
        Fx::DrawSlash(points, flat_sides, widths, alphas, float3(1.0f, 0.97f, 0.88f));
        Fx::DrawSlash(points, up_sides, fin_widths, alphas, float3(1.0f, 0.92f, 0.7f));
    }
}

void ComponentSpecialCircleSlash::GUI()
{
    __super::GUI();

    ImGui::Begin(GetOwner()->GetName().data());
    {
        ImGui::Separator();
        if(ImGui::TreeNode(u8"必殺技(円形の斬撃)")) {
            ImGui::Text(u8"最後に当たった人数: %d", last_hit_count_);
            ImGui::DragFloat(u8"半径", &radius_, 0.5f, 0.0f, 200.0f);
            ImGui::DragFloat(u8"当たる高さ", &height_, 0.5f, 0.0f, 100.0f);
            ImGui::DragFloat(u8"ダメージ", &damage_, 1.0f, 0.0f, 200.0f);
            ImGui::DragFloat(u8"吹き飛ばす強さ", &knockback_, 1.0f, 0.0f, 1000.0f);
            ImGui::DragFloat(u8"浮かせる強さ", &knockback_up_, 1.0f, 0.0f, 1000.0f);
            ImGui::DragFloat(u8"剣の長さ", &blade_length_, 0.1f, 1.0f, 40.0f);
            ImGui::DragFloat(u8"エフェクトの大きさ", &fx_scale_, 0.005f, 0.01f, 1.0f);
            ImGui::TreePop();
        }
    }
    ImGui::End();
}

CEREAL_REGISTER_TYPE(ComponentSpecialCircleSlash)
CEREAL_REGISTER_POLYMORPHIC_RELATION(ComponentSpecial, ComponentSpecialCircleSlash)
