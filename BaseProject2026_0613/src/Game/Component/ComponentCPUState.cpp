#include <Game/Component/ComponentCPUState.h>
#include <Game/Component/ComponentStateTargetWalk.h>
#include <Game/Component/ComponentStateGrab.h>
#include <Game/Component/ComponentStateThrow.h>
#include <Game/Component/ComponentStatePlayerJump.h>
#include <Game/Component/ComponentStateDodge.h>
#include <Game/Component/ComponentGrabbable.h>
#include <Game/Component/ComponentHitPoints.h>
#include <Game/Component/ComponentPlayerState.h>
#include <Game/Object/PoittersPoint_Rock.h>
#include <Game/Object/PoittersPoint_Player.h>
#include <Game/Component/ComponentStateSetRangeWalk.h>
#include <Game/Component/ComponentStateThink.h>

#include <algorithm>
#include <iterator>
#include <random>

namespace {

//! CPU用の乱数(rand()は他の処理と共有されるため、CPUの行動用に別で持つ)
std::mt19937& CPURandom()
{
    static std::mt19937 engine(static_cast<unsigned int>(GetNowCount()));
    return engine;
}

}    // namespace

//---------------------------------------------------------------------------
// 性格ごとのパラメータ
//---------------------------------------------------------------------------
// clang-format off
ComponentCPUState::PersonalityParam ComponentCPUState::PERSONALITY_PARAMS[] = {
    //  名前          思考最小  思考最大  避ける確率  投げる距離  キャラ掴み  うろうろ  近さ重視  HP重視  プレイヤー  飛び込み  方向ミス  必殺技
    { "Aggressive",  0.20f,    0.70f,    0.25f,      45.0f,      0.50f,      0.15f,    1.20f,    0.3f,   10.0f,      0.15f,    0.40f,    0.80f },
    { "Cautious",    0.60f,    1.50f,    0.80f,      25.0f,      0.10f,      0.40f,    0.60f,    1.5f,    0.0f,      0.35f,    0.20f,    0.40f },
    { "Balanced",    0.40f,    1.00f,    0.50f,      35.0f,      0.25f,      0.25f,    1.00f,    0.8f,   20.0f,      0.25f,    0.30f,    0.60f },
};
// clang-format on

//---------------------------------------------------------------------------
// 全員共通の調整値 (初期値は ComponentCPUState.h の Tuning に書いている)
//---------------------------------------------------------------------------
ComponentCPUState::Tuning ComponentCPUState::TUNING;

const ComponentCPUState::PersonalityParam& ComponentCPUState::Param() const
{
    return PERSONALITY_PARAMS[static_cast<int>(personality_)];
}

const char* ComponentCPUState::ActionName(CPU_ACTION action)
{
    static const char* NAMES[] = {"Think", "Grab", "Avoid", "Attack", "EvasionJump", "Wander", "Dodge", "ThrowAway", "Special"};
    static_assert(std::size(NAMES) == static_cast<size_t>(CPU_ACTION::ACTION_NUM), "CPU_ACTION を追加したら名前も追加する");
    return NAMES[static_cast<int>(action)];
}

float ComponentCPUState::DistanceXZ(const float3& a, const float3& b)
{
    float dx = a.x - b.x;
    float dz = a.z - b.z;
    return sqrtf(dx * dx + dz * dz);
}

float ComponentCPUState::RandomRange(float a, float b)
{
    if(b < a) {
        std::swap(a, b);
    }
    std::uniform_real_distribution<float> dist(a, b);
    return dist(CPURandom());
}

bool ComponentCPUState::RandomChance(float chance)
{
    return RandomRange(0.0f, 1.0f) < chance;
}

float3 ComponentCPUState::NormalizeXZ(const float3& v, const float3& fallback)
{
    float x   = v.x;
    float z   = v.z;
    float len = sqrtf(x * x + z * z);
    if(len < 0.001f) {
        return fallback;
    }
    return float3(x / len, 0.0f, z / len);
}

float3 ComponentCPUState::RotateXZ(const float3& v, float degree)
{
    float s = sinf(degree * DegToRad);
    float c = cosf(degree * DegToRad);
    float x = v.x;
    float y = v.y;
    float z = v.z;
    return float3(x * c - z * s, y, x * s + z * c);
}

//===========================================================================
// 初期化
//===========================================================================
void ComponentCPUState::Init()
{
    __super::Init();
    auto owner = GetOwner();

    can_throw_ = false;

    // 性格をランダムに決める
    personality_ = static_cast<CPU_PERSONALITY>(static_cast<int>(RandomRange(0.0f, static_cast<float>(CPU_PERSONALITY::NUM) - 0.001f)));

    // 思考はprevに入れないため、行動実績がない初期状態は
    // 手が空いているATTACK後と同じ基準で最初の行動を決めさせる
    prev_action_ = CPU_ACTION::ACTION_ATTACK;
    cur_action_  = CPU_ACTION::ACTION_THINK;
    // 全員が同時に動き出さないよう、最初の思考時間をばらけさせる
    owner->AddComponent<ComponentStateThink>()->SetThinkingFinishTime(RandomRange(0.2f, 1.2f));
}

//===========================================================================
// 更新
//===========================================================================
void ComponentCPUState::Update()
{
    __super::Update();

    auto owner = GetOwner();

    // ダウン中(吹き飛び中・誰かに掴まれている間も含む)は行動しない
    // 復帰した時は OnRecover() で考え直す
    if(IsDown()) {
        dodge_pending_ = false;
        return;
    }

    float dt       = GetDeltaTime();
    action_timer_ += dt;
    for(float* timer : {&evasion_jump_cooldown_timer_, &avoid_cooldown_, &threat_check_timer_, &projectile_check_timer_, &special_check_timer_}) {
        if(*timer > 0.0f) {
            *timer -= dt;
        }
    }

    //-----------------------------------------------------------
    // どの行動中でも割り込む処理
    //-----------------------------------------------------------
    // 飛んでくる物に気付いていたら、反応の遅れを待ってから飛び込む
    if(dodge_pending_) {
        dodge_pending_timer_ -= dt;
        if(dodge_pending_timer_ <= 0.0f) {
            dodge_pending_ = false;
            if(StartDodgeAction(dodge_pending_dir_)) {
                return;
            }
        }
    }
    else {
        TryDodgeProjectile();
    }

    // 必殺技が使えて、相手が範囲内なら使う
    if(TrySpecial()) {
        return;
    }

    //-----------------------------------------------------------
    // 行動ごとの更新
    //-----------------------------------------------------------
    switch(cur_action_) {
    case CPU_ACTION::ACTION_THINK:
        {
            if(auto component_think = owner->GetComponent<ComponentStateThink>()) {
                if(component_think->GetFinished()) {
                    DecideAction();
                }
            }
            else {
                // 思考ステートが無い(他の処理でステートが変わった)場合は思考し直す
                StartThink();
            }
            break;
        }
    case CPU_ACTION::ACTION_GRAB:
        UpdateGrabAction();
        break;

    case CPU_ACTION::ACTION_ATTACK:
        UpdateAttackAction();
        break;

    case CPU_ACTION::ACTION_THROW_AWAY:
        UpdateThrowAwayAction();
        break;

    case CPU_ACTION::ACTION_AVOID_ATTACKER:
    case CPU_ACTION::ACTION_WANDER:
        UpdateWalkEndAction();
        break;

    case CPU_ACTION::ACTION_EVASION_JUMP:
        {
            // ジャンプステートは着地後に自分で消えるため、消えたら考え直す
            if(!owner->GetComponent<ComponentStatePlayerJump>()) {
                StartThink(RandomRange(0.1f, 0.3f));
            }
            break;
        }
    case CPU_ACTION::ACTION_DODGE:
        {
            // 起き上がり終わったら(または被弾などで回避が終わったら)素早く考え直す
            auto dodge = owner->GetComponent<ComponentStateDodge>();
            if(!dodge || dodge->GetIsFinished()) {
                StartThink(RandomRange(0.1f, 0.3f));
            }
            break;
        }
    case CPU_ACTION::ACTION_SPECIAL:
        {
            // 技のモーションが終わったら考え直す
            if(FinishSpecial() || !IsSpecialPerforming()) {
                StartThink(RandomRange(0.1f, 0.3f));
            }
            break;
        }
    default:
        break;
    }
}

//===========================================================================
// 掴みに行く行動の更新
//===========================================================================
void ComponentCPUState::UpdateGrabAction()
{
    auto owner = GetOwner();

    // 持ち上げが終わったら、少し間をおいて次の行動(投げに行く)を考える
    if(FinishGrab()) {
        StartThink(RandomRange(0.1f, 0.4f));
        return;
    }
    // 持ち上げ中は終わるまで待つ
    if(owner->GetComponent<ComponentStateGrab>()) {
        return;
    }

    auto component_walk = owner->GetComponent<ComponentStateWalkBase>();
    if(!component_walk) {
        StartThink();
        return;
    }

    // 掴みに行っている物が、誰かに取られた・投げられて飛んでいる・倒れた等で掴めなくなったら考え直す
    auto target = target_want_grab_.lock();
    if(!IsGrabTargetValid(target)) {
        target_want_grab_.reset();
        StartThink(RandomRange(0.1f, 0.4f));
        return;
    }

    // 時間がかかりすぎたら諦める(引っかかって近づけない時など)
    if(TUNING.grab_timeout < action_timer_) {
        StartThink();
        return;
    }

    // 拾いに行く途中でも、狙われたら避ける
    if(TryInterruptByThreat()) {
        return;
    }

    // 体が触れて正面に来たら(=視線判定の掴み候補になったら)持ち上げる
    // 物理で体と物がぶつかるため、歩きは物に触れるまで進み続ける
    if(IsEyeSightTargetInReach() && StartGrab()) {
        return;
    }
    // 触れたまま止まってしまって掴めないなら考え直す
    if(component_walk->GetStopped()) {
        StartThink(RandomRange(0.2f, 0.5f));
    }
}

//===========================================================================
// 投げ終わるのを待つ(投げに行く行動・中央へ投げる行動で共通)
//===========================================================================
bool ComponentCPUState::UpdateThrowing()
{
    if(auto component_throw = GetOwner()->GetComponent<ComponentStateThrow>()) {
        // 投げ終わったら手が空くので考え直す
        if(component_throw->GetIsFinished()) {
            StartThink(RandomRange(0.1f, 0.5f));
        }
        return true;
    }
    return false;
}

//===========================================================================
// 投げに行く行動の更新
//===========================================================================
void ComponentCPUState::UpdateAttackAction()
{
    auto owner = GetOwner();

    if(UpdateThrowing()) {
        return;
    }

    // 何らかの理由で手から物が無くなっていたら考え直す
    if(!IsHolding()) {
        StartThink();
        return;
    }

    // 狙っている相手が倒れた・誰かに持たれた場合は相手を選び直す
    // (相手がいなければ中央へ投げる。持ったままうろうろし続けると決着しないため)
    auto target       = attack_target_.lock();
    bool target_valid = false;
    if(auto character = std::dynamic_pointer_cast<PoittersPoint::Player>(target)) {
        target_valid = character->IsAlive();
        if(auto grabbable = character->GetComponent<ComponentGrabbable>()) {
            target_valid = target_valid && !grabbable->GetIsGrabbed();
        }
    }
    if(!target_valid) {
        StartHoldingAction();
        return;
    }

    float distance  = DistanceXZ(target->GetTranslate(), owner->GetTranslate());
    bool  in_range  = distance <= Param().throw_range;
    bool  is_facing = IsFacing(target, TUNING.aim_angle);

    // 投げられる距離で相手の方を向いたら投げる
    // 時間がかかりすぎた時は、向きが合っていなくても投げてしまう(持ったままうろうろし続けないように)
    if((in_range && is_facing) || TUNING.attack_timeout < action_timer_) {
        // 低確率で、投げの代わりにその場で真上へジャンプして回避する
        if(IsEvadeJumpTrigger()) {
            StartEvadeJump();
            return;
        }
        StartThrow(false);
    }
}

//===========================================================================
// 投げる相手がいない時に、中央へ向けて投げる行動の更新
//===========================================================================
void ComponentCPUState::UpdateThrowAwayAction()
{
    auto owner = GetOwner();

    if(UpdateThrowing()) {
        return;
    }

    if(!IsHolding()) {
        StartThink();
        return;
    }

    // 投げられる相手が現れたら、そちらを狙う
    auto target = ChooseAttackTarget();
    if(!target.expired()) {
        StartAttackAction(target);
        return;
    }

    // ステージの中央を向いたら(中央の近くにいる時・時間がかかった時はそのまま)投げる
    // 外へ向けて投げると、持っていたキャラクターや物が壁際に溜まってしまうため中央へ投げる
    float3 my_pos      = owner->GetTranslate();
    float3 center      = {0.0f, my_pos.y, 0.0f};
    bool   near_center = DistanceXZ(my_pos, center) < TUNING.grab_reach;
    if(near_center || IsFacingPosition(center, TUNING.throw_away_aim) || TUNING.throw_away_timeout < action_timer_) {
        StartThrow(false);
    }
}

//===========================================================================
// 避ける・うろうろする行動の更新
//===========================================================================
void ComponentCPUState::UpdateWalkEndAction()
{
    auto owner = GetOwner();

    auto component_walk = owner->GetComponent<ComponentStateWalkBase>();
    if(!component_walk) {
        StartThink();
        return;
    }

    // うろうろしている間に狙われたら避ける(避けている最中は除く)
    if(cur_action_ == CPU_ACTION::ACTION_WANDER && !IsHolding() && TryInterruptByThreat()) {
        return;
    }

    // 着いた・止まった・時間切れで考え直す
    if(component_walk->GetArrival() || component_walk->GetStopped() || TUNING.walk_timeout < action_timer_) {
        // 避けた直後は素早く次の行動へ
        float think_time = (cur_action_ == CPU_ACTION::ACTION_AVOID_ATTACKER) ? RandomRange(0.1f, 0.3f) : -1.0f;
        StartThink(think_time);
    }
}

//===========================================================================
// 狙われていたら避ける
//===========================================================================
bool ComponentCPUState::TryInterruptByThreat()
{
    // 毎フレーム抽選すると必ず避けてしまうため、一定間隔で判定する
    if(0.0f < threat_check_timer_ || 0.0f < avoid_cooldown_) {
        return false;
    }
    threat_check_timer_ = TUNING.threat_check_interval;

    auto threat = GetThreat();
    if(!threat) {
        return false;
    }
    // 行動の途中なので、思考後に判定する時よりは避けにくくする
    if(RandomChance(Param().avoid_chance * TUNING.interrupt_avoid_scale)) {
        StartAvoidAttacker(threat);
        return true;
    }
    return false;
}

//===========================================================================
// 飛んでくる物を飛び込んで避ける
//===========================================================================
bool ComponentCPUState::TryDodgeProjectile()
{
    // 一定間隔で調べる
    if(0.0f < projectile_check_timer_) {
        return false;
    }
    projectile_check_timer_ = TUNING.projectile_check_interval;

    // 物を持っている・モーション中・回避のクールダウン中は飛び込めない
    if(!CanStartDodge()) {
        return false;
    }

    float3 projectile_dir;
    auto   projectile = GetIncomingProjectile(projectile_dir);
    if(!projectile) {
        return false;
    }
    // 同じ物で何度も抽選すると、確率が低くてもほぼ必ず避けてしまうため、1つの物につき1回だけ抽選する
    if(reacted_projectile_.lock() == projectile) {
        return false;
    }
    reacted_projectile_ = projectile;

    if(!RandomChance(Param().dodge_chance)) {
        return false;
    }

    // すぐには飛び込まず、反応の遅れを待つ(遅れると間に合わずに当たる)
    dodge_pending_       = true;
    dodge_pending_timer_ = RandomRange(TUNING.dodge_reaction_min, TUNING.dodge_reaction_max);
    dodge_pending_dir_   = CalcProjectileDodgeDirection(projectile_dir, projectile->GetTranslate());
    return true;
}

float3 ComponentCPUState::CalcProjectileDodgeDirection(const float3& projectile_dir, const float3& projectile_pos)
{
    auto   owner  = GetOwner();
    float3 my_pos = owner->GetTranslate();

    float dodge_distance = 30.0f;
    if(auto character = dynamic_cast<PoittersPoint::Player*>(owner)) {
        dodge_distance = character->GetDodgeDistance();
    }

    //-----------------------------------------------------------
    // 正しい方向：進路に対して横(直角)の、自分がいる側(進路から離れる側)
    //-----------------------------------------------------------
    float3 side = {-projectile_dir.z, 0.0f, projectile_dir.x};
    float3 rel  = my_pos - projectile_pos;
    float  dot  = side.x * rel.x + side.z * rel.z;
    if(dot < 0.0f) {
        side = -side;
    }
    // 飛び込んだ先がステージの外側になるなら、反対側へ
    float3 dest = my_pos + side * dodge_distance;
    if(TUNING.arena_radius < sqrtf(dest.x * dest.x + dest.z * dest.z)) {
        side = -side;
    }
    float3 dir = side;

    //-----------------------------------------------------------
    // わざと間違える：進路に沿って前か後ろへ飛び込む(進路から外れないので当たる)
    // 「避けようとしたけど失敗した」ように見せて、CPU が強くなりすぎないようにする
    //-----------------------------------------------------------
    if(RandomChance(Param().dodge_miss_chance)) {
        dir = RandomChance(0.5f) ? projectile_dir : -projectile_dir;
    }

    // 方向を少しぶれさせる
    return RotateXZ(dir, RandomRange(-TUNING.dodge_direction_error, TUNING.dodge_direction_error));
}

//===========================================================================
// 必殺技を使う
//===========================================================================
bool ComponentCPUState::TrySpecial()
{
    // 一定間隔で抽選する
    if(0.0f < special_check_timer_) {
        return false;
    }
    special_check_timer_ = TUNING.special_check_interval;

    // ゲージ・技が付いているか・モーション中でないか などは CanStartSpecial で見る
    if(!CanStartSpecial()) {
        return false;
    }

    // 技の範囲内に相手がいる時だけ使う
    auto owner    = GetOwner();
    bool in_range = false;
    for(auto& character : Scene::Object::GetArray<PoittersPoint::Player>()) {
        if(character.get() == owner || !character->IsAlive()) {
            continue;
        }
        if(IsTargetInSpecialRange(character)) {
            in_range = true;
            break;
        }
    }
    if(!in_range || !RandomChance(Param().special_chance)) {
        return false;
    }
    return StartSpecialAction();
}

//===========================================================================
// 次の行動を決める
//===========================================================================
void ComponentCPUState::DecideAction()
{
    //-----------------------------------------------------------
    // 物を持っている → 投げる相手を選んで投げに行く(いなければ中央へ投げる)
    //-----------------------------------------------------------
    if(IsHolding()) {
        StartHoldingAction();
        return;
    }

    //-----------------------------------------------------------
    // 狙われている → 性格に応じた確率で避ける(たまにジャンプで避ける)
    //-----------------------------------------------------------
    if(auto threat = GetThreat()) {
        if(avoid_cooldown_ <= 0.0f && RandomChance(Param().avoid_chance)) {
            if(IsEvadeJumpTrigger()) {
                StartEvadeJump();
            }
            else {
                StartAvoidAttacker(threat);
            }
            return;
        }
    }

    //-----------------------------------------------------------
    // 手ぶら → 「物を拾う」「キャラクターを掴む」「うろうろ」を重み付きで抽選
    //-----------------------------------------------------------
    auto item      = ChooseGrabTarget(false);
    auto character = ChooseGrabTarget(true);

    float w_item      = item.expired() ? 0.0f : 1.0f;
    float w_character = character.expired() ? 0.0f : Param().grab_character_weight;
    // 拾える物が無い時はうろうろしやすく、連続でうろうろはしにくくする
    float w_wander = Param().wander_weight + (item.expired() ? 1.0f : 0.0f);
    if(prev_action_ == CPU_ACTION::ACTION_WANDER) {
        w_wander *= 0.3f;
    }

    float total = w_item + w_character + w_wander;
    float roll  = RandomRange(0.0f, total);

    if(roll < w_item) {
        StartGrabAction(item);
    }
    else if(roll < w_item + w_character) {
        StartGrabAction(character);
    }
    else {
        StartWander();
    }
}

//===========================================================================
// 行動の開始
//===========================================================================
void ComponentCPUState::StartThink(float duration)
{
    if(duration < 0.0f) {
        duration = RandomRange(Param().think_min, Param().think_max);
    }

    // 思考はprevに入れない
    if(cur_action_ != CPU_ACTION::ACTION_THINK) {
        prev_action_ = cur_action_;
    }
    cur_action_   = CPU_ACTION::ACTION_THINK;
    action_timer_ = 0.0f;

    if(auto think = ChangeState<ComponentStateThink>()) {
        think->SetThinkingFinishTime(think->GetCurThinkingTime() + duration);
        think->SetIsHolding(IsHolding());
    }
}

void ComponentCPUState::StartGrabAction(ObjectWeakPtr target)
{
    auto owner                  = GetOwner();
    auto character_casted_owner = dynamic_cast<PoittersPoint::Player*>(owner);
    if(!character_casted_owner || target.expired()) {
        StartThink();
        return;
    }
    target_want_grab_ = target;
    // 拾えるオブジェクトがあるところまで歩く
    if(auto target_walk = ChangeState<ComponentStateTargetWalk>()) {
        target_walk->SetMoveSpeed(character_casted_owner->GetMoveSpeed());
        target_walk->SetTargetPtr(target);
        // 当たり判定どうしがぶつかって中心間の距離は約9より縮まらないため、手の届く距離で「近くに来た」とする
        target_walk->SetNearbyDistance(TUNING.grab_reach);
    }

    cur_action_   = CPU_ACTION::ACTION_GRAB;
    action_timer_ = 0.0f;
}

void ComponentCPUState::StartAvoidAttacker(ObjectPtr attacker)
{
    auto owner                  = GetOwner();
    auto character_casted_owner = dynamic_cast<PoittersPoint::Player*>(owner);
    if(!character_casted_owner || !attacker) {
        StartThink();
        return;
    }

    //-----------------------------------------------------------
    // 避ける方向
    // 真後ろに逃げると投げられた物の進む方向と同じで当たりやすいため、
    // 「相手→自分」の向きに対して横(直角)方向を中心に、少し離れる向きへ逃げる
    //-----------------------------------------------------------
    float3 my_pos = owner->GetTranslate();
    float3 away   = NormalizeXZ(my_pos - attacker->GetTranslate());

    // 横方向(左右どちらか)
    float3 side = {-away.z, 0.0f, away.x};
    // ステージの中心に近づく側を選びやすくする(端に追い詰められないように)。少しランダムも混ぜる
    float to_center = -(side.x * my_pos.x + side.z * my_pos.z);
    if(to_center + RandomRange(-30.0f, 30.0f) < 0.0f) {
        side = -side;
    }

    float3 dir      = NormalizeXZ(side * 0.8f + away * 0.6f);
    float  distance = RandomRange(TUNING.avoid_walk_min, TUNING.avoid_walk_max);

    // 逃げた先がステージの外側になるなら、反対の横方向へ逃げる
    float3 dest = my_pos + dir * distance;
    if(TUNING.arena_radius < sqrtf(dest.x * dest.x + dest.z * dest.z)) {
        dir = NormalizeXZ(-side * 0.8f + away * 0.6f);
    }

    avoid_cooldown_ = TUNING.avoid_cooldown;

    // 確率で、歩いて逃げる代わりに同じ方向へ飛び込んで避ける(物を持っている時・クールダウン中は飛び込めない)
    if(RandomChance(TUNING.avoid_dodge_chance) && StartDodgeAction(dir)) {
        return;
    }

    // 指定した方向に指定した距離だけ歩く
    if(auto range_walk = ChangeState<ComponentStateSetRangeWalk>()) {
        range_walk->SetMoveSpeed(character_casted_owner->GetMoveSpeed());
        range_walk->SetWalkDirection(dir);
        range_walk->SetWalkDistance(distance);
    }

    cur_action_   = CPU_ACTION::ACTION_AVOID_ATTACKER;
    action_timer_ = 0.0f;
}

bool ComponentCPUState::StartDodgeAction(const float3& direction)
{
    if(!StartDodge(direction)) {
        return false;
    }
    if(cur_action_ != CPU_ACTION::ACTION_THINK) {
        prev_action_ = cur_action_;
    }
    avoid_cooldown_ = TUNING.avoid_cooldown;
    cur_action_     = CPU_ACTION::ACTION_DODGE;
    action_timer_   = 0.0f;
    return true;
}

bool ComponentCPUState::StartSpecialAction()
{
    if(!StartSpecial()) {
        return false;
    }
    if(cur_action_ != CPU_ACTION::ACTION_THINK) {
        prev_action_ = cur_action_;
    }
    dodge_pending_ = false;
    cur_action_    = CPU_ACTION::ACTION_SPECIAL;
    action_timer_  = 0.0f;
    return true;
}

void ComponentCPUState::StartHoldingAction()
{
    auto target = ChooseAttackTarget();
    if(!target.expired()) {
        StartAttackAction(target);
    }
    else {
        StartThrowAway();
    }
}

void ComponentCPUState::StartAttackAction(ObjectWeakPtr target)
{
    auto owner                  = GetOwner();
    auto character_casted_owner = dynamic_cast<PoittersPoint::Player*>(owner);
    if(!character_casted_owner || target.expired()) {
        StartThink();
        return;
    }

    attack_target_ = target;

    // 相手の方へ歩く(投げる距離に入って相手の方を向いたらUpdateAttackActionで投げる)
    if(auto target_walk = ChangeState<ComponentStateTargetWalk>()) {
        target_walk->SetMoveSpeed(character_casted_owner->GetMoveSpeed());
        target_walk->SetTargetPtr(target);
        target_walk->SetIsHolding(true);
    }

    cur_action_   = CPU_ACTION::ACTION_ATTACK;
    action_timer_ = 0.0f;
}

void ComponentCPUState::StartThrowAway()
{
    auto owner                  = GetOwner();
    auto character_casted_owner = dynamic_cast<PoittersPoint::Player*>(owner);
    if(!character_casted_owner) {
        StartThink();
        return;
    }

    // ステージの中央へ向かって歩き出す(歩きの向きが中央を向いたら UpdateThrowAwayAction で投げる)
    float3 center = {0.0f, owner->GetTranslate().y, 0.0f};
    if(auto target_walk = ChangeState<ComponentStateTargetWalk>()) {
        target_walk->SetMoveSpeed(character_casted_owner->GetMoveSpeed());
        target_walk->SetTargetPos(center);
        target_walk->SetNearbyDistance(TUNING.grab_reach);
        target_walk->SetIsHolding(true);
    }

    attack_target_.reset();
    cur_action_   = CPU_ACTION::ACTION_THROW_AWAY;
    action_timer_ = 0.0f;
}

void ComponentCPUState::StartWander()
{
    auto owner                  = GetOwner();
    auto character_casted_owner = dynamic_cast<PoittersPoint::Player*>(owner);
    if(!character_casted_owner) {
        return;
    }

    //-----------------------------------------------------------
    // ステージ内のランダムな地点へ歩く
    // 半径の平方根を取ると、円の中に均等に散らばる(取らないと中心に集まりすぎる)
    //-----------------------------------------------------------
    float  theta = RandomRange(0.0f, DX_TWO_PI_F);
    float  r     = sqrtf(RandomRange(0.0f, 1.0f)) * TUNING.arena_radius * 0.8f;
    float3 dest  = {cosf(theta) * r, owner->GetTranslate().y, sinf(theta) * r};

    if(auto target_walk = ChangeState<ComponentStateTargetWalk>()) {
        target_walk->SetMoveSpeed(character_casted_owner->GetMoveSpeed());
        target_walk->SetTargetPos(dest);
        target_walk->SetNearbyDistance(3.0f);
        target_walk->SetIsHolding(IsHolding());
    }

    cur_action_   = CPU_ACTION::ACTION_WANDER;
    action_timer_ = 0.0f;
}

bool ComponentCPUState::IsEvadeJumpTrigger()
{
    auto owner = GetOwner();

    // クールダウン中はジャンプしない
    if(evasion_jump_cooldown_timer_ > 0.0f) {
        return false;
    }

    // 狙っている相手が近い時に脅威とみなす
    auto attacker = GetThreat();
    if(!attacker) {
        return false;
    }
    if(TUNING.evasion_jump_threat_distance < DistanceXZ(attacker->GetTranslate(), owner->GetTranslate())) {
        return false;
    }

    // 頻発しないように低確率で抽選する
    return RandomChance(TUNING.evasion_jump_chance);
}

void ComponentCPUState::StartEvadeJump()
{
    auto owner = GetOwner();
    if(owner->GetComponent<ComponentStatePlayerJump>()) {
        return;
    }

    // 歩きステートの向きをジャンプに引き継ぐ
    float front_rot = 0.0f;
    if(auto walk = owner->GetComponent<ComponentStateWalkBase>()) {
        front_rot = walk->GetFrontRotate();
    }

    if(auto jump = ChangeState<ComponentStatePlayerJump>()) {
        jump->SetIsCPU(true);
        jump->SetIsHolding(IsHolding());
        jump->SetFrontRotate(front_rot);
    }

    evasion_jump_cooldown_timer_ = TUNING.evasion_jump_cooldown;
    cur_action_                  = CPU_ACTION::ACTION_EVASION_JUMP;
    action_timer_                = 0.0f;
}

//===========================================================================
// 周りの状況を調べる
//===========================================================================
bool ComponentCPUState::IsHolding() const
{
    // 持ち上げが終わって手に持っている(=投げられる)時だけ true
    // (基底の IsHolding() は持ち上げ中も含むため、CPU の判断では CanThrow() を使う)
    return CanThrow();
}

ObjectPtr ComponentCPUState::GetThreat()
{
    auto owner  = GetOwner();
    auto my_pos = owner->GetTranslate();

    ObjectPtr threat           = nullptr;
    float     nearest_distance = TUNING.threat_distance;

    for(auto& character : Scene::Object::GetArray<PoittersPoint::Player>()) {
        if(character.get() == owner || !character->IsAlive()) {
            continue;
        }
        // 物を持っている(持ち上げ中も含む)相手だけ
        auto state_machine = character->GetComponent<ComponentStateMachine>();
        if(!state_machine || !state_machine->GetGrabbing()) {
            continue;
        }
        float distance = DistanceXZ(character->GetTranslate(), my_pos);
        if(nearest_distance < distance) {
            continue;
        }
        // 相手がこちらを向いているか(相手の正面ベクトルと「相手→自分」の向きの角度)
        if(auto model = character->GetComponent<ComponentModel>()) {
            float3 forward = -model->GetWorldVectorAxisZ();
            float3 to_me   = my_pos - character->GetTranslate();
            forward.y      = 0.0f;
            to_me.y        = 0.0f;
            float f_len    = sqrtf(forward.x * forward.x + forward.z * forward.z);
            float t_len    = sqrtf(to_me.x * to_me.x + to_me.z * to_me.z);
            if(f_len < 0.001f || t_len < 0.001f) {
                continue;
            }
            // 単位ベクトル同士の内積 = cos(なす角)
            float cos_angle = (forward.x * to_me.x + forward.z * to_me.z) / (f_len * t_len);
            if(cos_angle < cosf(TUNING.threat_angle * DegToRad)) {
                continue;
            }
        }
        nearest_distance = distance;
        threat           = character;
    }
    return threat;
}

ObjectWeakPtr ComponentCPUState::ChooseAttackTarget()
{
    auto owner  = GetOwner();
    auto my_pos = owner->GetTranslate();

    ObjectPtr best_target = nullptr;
    float     best_score  = -FLT_MAX;

    for(auto& character : Scene::Object::GetArray<PoittersPoint::Player>()) {
        if(character.get() == owner || !character->IsAlive()) {
            continue;
        }
        // 誰かに持たれている相手は狙わない
        if(auto grabbable = character->GetComponent<ComponentGrabbable>()) {
            if(grabbable->GetIsGrabbed()) {
                continue;
            }
        }

        //-----------------------------------------------------------
        // 点数をつけて一番高い相手を狙う
        //   近いほど高い / HPが減っているほど高い / 操作プレイヤーにはおまけ / ランダムで揺らす
        //-----------------------------------------------------------
        float distance = DistanceXZ(character->GetTranslate(), my_pos);
        // HPの減り具合は「最大HPに対する割合(0〜1)」で見る(最大HPがキャラごとに違っても公平にするため)
        // ※HP5基準の頃の「減ったHP × 10」と同じ点数になるよう、割合 × 50 にしている
        float lost_hp_rate = 0.0f;
        if(auto hp = character->GetComponent<ComponentHitPoints>()) {
            if(hp->GetMaxHitPoints() > 0.0f) {
                lost_hp_rate = 1.0f - hp->GetHitPoints() / hp->GetMaxHitPoints();
            }
        }
        bool is_player = (character->GetComponent<ComponentPlayerState>() != nullptr);

        float score = -distance * Param().target_near_weight    //
                      + lost_hp_rate * 50.0f * Param().target_weak_weight + (is_player ? Param().target_player_bonus : 0.0f) + RandomRange(0.0f, 15.0f);
        // 無敵の相手(倒れている・起き上がった直後)は当たらないので後回しにする
        // (全員が無敵なら一番点数の高い相手を狙う = 無敵が切れるのを待ち構える)
        if(character->IsInvincible()) {
            score -= 1000.0f;
        }
        if(best_score < score) {
            best_score  = score;
            best_target = character;
        }
    }
    return std::weak_ptr(best_target);
}

ObjectWeakPtr ComponentCPUState::ChooseGrabTarget(bool character)
{
    auto owner  = GetOwner();
    auto my_pos = owner->GetTranslate();

    ObjectPtr best_target = nullptr;
    float     best_score  = -FLT_MAX;

    for(auto& obj : Scene::Object::GetArray<Object>()) {
        if(obj.get() == owner) {
            continue;
        }
        auto as_character = std::dynamic_pointer_cast<PoittersPoint::Player>(obj);
        if(character != (as_character != nullptr)) {
            continue;
        }
        if(!IsGrabTargetValid(obj)) {
            continue;
        }
        if(as_character) {
            // 物を持っている相手は掴みに行かない(先に投げられてしまうため)
            if(auto state_machine = as_character->GetComponent<ComponentStateMachine>()) {
                if(state_machine->GetGrabbing()) {
                    continue;
                }
            }
            // 掴んだ後に投げつける相手がいなければ掴みに行かない
            // (最後の2人で相手を持ち上げると、投げる相手がいなくて決着がつかなくなるため)
            if(CountAttackableCharacters(obj) <= 0) {
                continue;
            }
        }
        else {
            // 投げられて飛んでいる物は拾わない
            if(auto grabbable = obj->GetComponent<ComponentGrabbable>()) {
                if(grabbable->IsMoving()) {
                    continue;
                }
            }
        }

        float distance = DistanceXZ(obj->GetTranslate(), my_pos);
        // キャラクターは動き回って追いつきにくいため、近くにいる時だけ狙う
        float search_range = character ? TUNING.grab_character_range : TUNING.grab_search_range;
        if(search_range < distance) {
            continue;
        }

        // 近い物ほど選ばれやすく、ランダムで揺らして毎回同じ物に集まらないようにする
        float score = -distance + RandomRange(0.0f, 20.0f);
        if(best_score < score) {
            best_score  = score;
            best_target = obj;
        }
    }
    return std::weak_ptr(best_target);
}

int ComponentCPUState::CountAttackableCharacters(const ObjectPtr& except) const
{
    int count = 0;
    for(auto& character : Scene::Object::GetArray<PoittersPoint::Player>()) {
        if(character.get() == GetOwner() || character == except || !character->IsAlive()) {
            continue;
        }
        // 誰かに持たれている相手・自分が持ち上げている相手には投げられない
        if(auto grabbable = character->GetComponent<ComponentGrabbable>()) {
            if(grabbable->GetIsGrabbed()) {
                continue;
            }
        }
        if(IsGrabbingObject(character)) {
            continue;
        }
        ++count;
    }
    return count;
}

ObjectPtr ComponentCPUState::GetIncomingProjectile(float3& out_dir) const
{
    auto   owner  = GetOwner();
    float3 my_pos = owner->GetTranslate();

    ObjectPtr nearest          = nullptr;
    float     nearest_distance = TUNING.projectile_react_distance;

    for(auto& obj : Scene::Object::GetArray<Object>()) {
        if(obj.get() == owner) {
            continue;
        }
        // 投げられて飛んでいる物だけ(落とした物・止まりかけの物は除く)
        auto grabbable = obj->GetComponent<ComponentGrabbable>();
        if(!grabbable || !grabbable->IsThrown() || !grabbable->IsMoving()) {
            continue;
        }
        // 自分が投げた物は当たらない
        auto thrower = grabbable->GetThrower();
        if(!thrower || thrower.get() == owner) {
            continue;
        }

        // 進む向きは「投げた人→物」とみなす(投げた物はほぼまっすぐ飛ぶため)
        float3 obj_pos = obj->GetTranslate();
        float3 to_obj  = obj_pos - thrower->GetTranslate();
        float  dx      = to_obj.x;
        float  dz      = to_obj.z;
        if(dx * dx + dz * dz < 0.0001f) {
            continue;
        }
        float3 dir = NormalizeXZ(to_obj);

        // 自分が進路の前方にいて(along)、進路から近い(lateral)か
        float3 rel   = my_pos - obj_pos;
        float  along = rel.x * dir.x + rel.z * dir.z;
        if(along <= 0.0f || nearest_distance < along) {
            continue;
        }
        float lateral_x = rel.x - dir.x * along;
        float lateral_z = rel.z - dir.z * along;
        if(TUNING.projectile_hit_width < sqrtf(lateral_x * lateral_x + lateral_z * lateral_z)) {
            continue;
        }

        nearest          = obj;
        nearest_distance = along;
        out_dir          = dir;
    }
    return nearest;
}

bool ComponentCPUState::IsGrabTargetValid(const ObjectPtr& target) const
{
    if(!target) {
        return false;
    }
    auto grabbable = target->GetComponent<ComponentGrabbable>();
    // 置かれて止まっていて、誰も持ち上げ始めていない物だけ
    if(!grabbable || !grabbable->CanBeGrabbed()) {
        return false;
    }
    if(auto character = std::dynamic_pointer_cast<PoittersPoint::Player>(target)) {
        if(!character->IsAlive()) {
            return false;
        }
    }
    // 他のキャラクターが持ち上げ中なら掴めない
    for(auto& obj : Scene::Object::GetArray<PoittersPoint::Player>()) {
        if(obj.get() == GetOwner()) {
            continue;
        }
        if(auto state_machine = obj->GetComponent<ComponentStateMachine>()) {
            if(state_machine->IsGrabbingObject(target)) {
                return false;
            }
        }
    }
    return true;
}

bool ComponentCPUState::IsFacing(const ObjectPtr& target, float max_angle_deg) const
{
    if(!target) {
        return true;
    }
    return IsFacingPosition(target->GetTranslate(), max_angle_deg);
}

bool ComponentCPUState::IsFacingPosition(const float3& position, float max_angle_deg) const
{
    auto owner = GetOwner();
    auto model = owner->GetComponent<ComponentModel>();
    if(!model) {
        return true;
    }
    float3 forward   = -model->GetWorldVectorAxisZ();
    float3 to_target = position - owner->GetTranslate();
    float  f_len     = sqrtf(forward.x * forward.x + forward.z * forward.z);
    float  t_len     = sqrtf(to_target.x * to_target.x + to_target.z * to_target.z);
    if(f_len < 0.001f || t_len < 0.001f) {
        return true;
    }
    // 単位ベクトル同士の内積 = cos(なす角)。cosが大きいほど角度は小さい
    float cos_angle = (forward.x * to_target.x + forward.z * to_target.z) / (f_len * t_len);
    return cosf(max_angle_deg * DegToRad) <= cos_angle;
}

bool ComponentCPUState::IsEyeSightTargetInReach() const
{
    // 掴み候補は「体が触れていて正面にある物」だけが登録される(Player::OnEyeSight)ため、
    // 候補があれば手が届いている。丸太のように長い物は中心までの距離が遠くても端に触れていれば掴める
    return IsGrabTargetExist();
}

//===========================================================================
// ダウンからの復帰
//===========================================================================
void ComponentCPUState::OnRecover()
{
    // ダウン中は持ち物を落とし、ステートも ComponentStateDown に置き換わっているため、
    // 手ぶらの状態として思考ステートから始め直す
    target_want_grab_.reset();
    StartThink(RandomRange(0.2f, 0.6f));
}

//===========================================================================
// GUI
//===========================================================================
void ComponentCPUState::GUI()
{
    __super::GUI();

    // GUI内に出現させる
    ImGui::Begin(GetOwner()->GetName().data());
    {
        ImGui::Separator();    // 線が出てくる
        if(ImGui::TreeNode("CPU State")) {
            //-------------------------------------------------------
            // 共通部分(共通化したい)

            // 有効/無効
            bool enable = GetStatus(StatusBit::Enable);
            if(ImGui::Checkbox(u8"有効", &enable))
                SetStatus(StatusBit::Enable, enable);

            // GUI上でオーナーから自分(SampleObjectController)を削除します
            if(ImGui::Button(u8"削除"))
                GetOwner()->RemoveComponent(shared_from_this());
            //-------------------------------------------------------

            ImGui::Text(u8"性格: %s", Param().name);
            ImGui::Text(u8"行動: %s (%.1f秒)", ActionName(cur_action_), action_timer_);
            ImGui::Text(u8"持っている: %s", IsHolding() ? "Yes" : "No");
            ImGui::Text(u8"回避のクールダウン: %.1f秒%s", GetDodgeCooldown(), dodge_pending_ ? u8" (飛び込む予定)" : "");
            ImGui::Text(u8"必殺技: %s", CanStartSpecial() ? u8"使える" : (IsSpecialReady() ? u8"ゲージ満タン(技が無い/使えない状態)" : u8"ゲージ不足"));

            // 調整値(全 CPU 共通)
            if(ImGui::TreeNode(u8"調整 (全CPU共通・保存されない)")) {
                TuningGUI();
                ImGui::TreePop();
            }

            ImGui::TreePop();
        }
    }
    ImGui::End();
}

void ComponentCPUState::TuningGUI()
{
    auto& t = TUNING;

    if(ImGui::TreeNode(u8"性格ごと")) {
        for(auto& p : PERSONALITY_PARAMS) {
            if(ImGui::TreeNode(p.name)) {
                ImGui::DragFloatRange2(u8"思考時間", &p.think_min, &p.think_max, 0.01f, 0.0f, 5.0f);
                ImGui::SliderFloat(u8"狙われた時に避ける確率", &p.avoid_chance, 0.0f, 1.0f);
                ImGui::DragFloat(u8"投げる距離", &p.throw_range, 0.5f, 0.0f, 150.0f);
                ImGui::DragFloat(u8"キャラ掴みの重み", &p.grab_character_weight, 0.01f, 0.0f, 5.0f);
                ImGui::DragFloat(u8"うろうろの重み", &p.wander_weight, 0.01f, 0.0f, 5.0f);
                ImGui::DragFloat(u8"狙う相手: 近さ重視", &p.target_near_weight, 0.01f, 0.0f, 5.0f);
                ImGui::DragFloat(u8"狙う相手: HP重視", &p.target_weak_weight, 0.01f, 0.0f, 5.0f);
                ImGui::DragFloat(u8"狙う相手: プレイヤーおまけ", &p.target_player_bonus, 0.5f, 0.0f, 100.0f);
                ImGui::SliderFloat(u8"飛んでくる物を避ける確率", &p.dodge_chance, 0.0f, 1.0f);
                ImGui::SliderFloat(u8"避ける方向を間違える確率", &p.dodge_miss_chance, 0.0f, 1.0f);
                ImGui::SliderFloat(u8"必殺技を使う確率", &p.special_chance, 0.0f, 1.0f);
                ImGui::TreePop();
            }
        }
        ImGui::TreePop();
    }
    if(ImGui::TreeNode(u8"行動の制限時間・ステージ・掴む・投げる")) {
        ImGui::DragFloat(u8"掴みに行く制限時間", &t.grab_timeout, 0.1f, 0.0f, 20.0f);
        ImGui::DragFloat(u8"投げに行く制限時間", &t.attack_timeout, 0.1f, 0.0f, 20.0f);
        ImGui::DragFloat(u8"歩く行動の制限時間", &t.walk_timeout, 0.1f, 0.0f, 20.0f);
        ImGui::DragFloat(u8"動き回る範囲の半径", &t.arena_radius, 0.5f, 0.0f, 200.0f);
        ImGui::DragFloat(u8"手が届く距離", &t.grab_reach, 0.1f, 0.0f, 50.0f);
        ImGui::DragFloat(u8"物を拾いに行く範囲", &t.grab_search_range, 0.5f, 0.0f, 300.0f);
        ImGui::DragFloat(u8"キャラを掴みに行く範囲", &t.grab_character_range, 0.5f, 0.0f, 300.0f);
        ImGui::DragFloat(u8"狙いの正確さ(度)", &t.aim_angle, 0.5f, 1.0f, 180.0f);
        ImGui::DragFloat(u8"相手がいない時: 中央を向く角度", &t.throw_away_aim, 0.5f, 1.0f, 180.0f);
        ImGui::DragFloat(u8"相手がいない時: 投げるまでの最大時間", &t.throw_away_timeout, 0.05f, 0.0f, 10.0f);
        ImGui::TreePop();
    }
    if(ImGui::TreeNode(u8"狙われた時に避ける")) {
        ImGui::DragFloat(u8"脅威とみなす距離", &t.threat_distance, 0.5f, 0.0f, 200.0f);
        ImGui::DragFloat(u8"脅威とみなす角度", &t.threat_angle, 0.5f, 0.0f, 180.0f);
        ImGui::DragFloat(u8"調べる間隔", &t.threat_check_interval, 0.01f, 0.0f, 5.0f);
        ImGui::SliderFloat(u8"行動中に避ける確率の倍率", &t.interrupt_avoid_scale, 0.0f, 1.0f);
        ImGui::DragFloat(u8"避けた後のクールダウン", &t.avoid_cooldown, 0.05f, 0.0f, 10.0f);
        ImGui::DragFloatRange2(u8"歩いて避ける距離", &t.avoid_walk_min, &t.avoid_walk_max, 0.5f, 0.0f, 100.0f);
        ImGui::SliderFloat(u8"歩く代わりに飛び込む確率", &t.avoid_dodge_chance, 0.0f, 1.0f);
        ImGui::TreePop();
    }
    if(ImGui::TreeNode(u8"飛んでくる物を避ける(回避)")) {
        ImGui::DragFloat(u8"調べる間隔", &t.projectile_check_interval, 0.01f, 0.0f, 1.0f);
        ImGui::DragFloat(u8"気付く距離", &t.projectile_react_distance, 0.5f, 0.0f, 200.0f);
        ImGui::DragFloat(u8"当たるとみなす幅", &t.projectile_hit_width, 0.1f, 0.0f, 50.0f);
        ImGui::DragFloatRange2(u8"反応の遅れ(秒)", &t.dodge_reaction_min, &t.dodge_reaction_max, 0.005f, 0.0f, 1.0f);
        ImGui::DragFloat(u8"方向のぶれ(±度)", &t.dodge_direction_error, 0.5f, 0.0f, 90.0f);
        ImGui::TreePop();
    }
    if(ImGui::TreeNode(u8"回避ジャンプ・必殺技")) {
        ImGui::DragFloat(u8"ジャンプする距離", &t.evasion_jump_threat_distance, 0.5f, 0.0f, 100.0f);
        ImGui::SliderFloat(u8"ジャンプする確率", &t.evasion_jump_chance, 0.0f, 1.0f);
        ImGui::DragFloat(u8"ジャンプのクールダウン", &t.evasion_jump_cooldown, 0.05f, 0.0f, 20.0f);
        ImGui::DragFloat(u8"必殺技の抽選間隔", &t.special_check_interval, 0.01f, 0.0f, 5.0f);
        ImGui::TreePop();
    }
}

CEREAL_REGISTER_TYPE(ComponentCPUState)
CEREAL_REGISTER_POLYMORPHIC_RELATION(Component, ComponentCPUState)
