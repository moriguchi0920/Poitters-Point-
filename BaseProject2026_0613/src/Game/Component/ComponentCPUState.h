#pragma once
#include <System/Scene.h>
#include <System/Component/Component.h>
#include <Game/Component/ComponentStateMachine.h>

USING_PTR(ComponentCPUState);

//! @brief CPUの行動を決めるステートマシン
//!
//! ■ 行動の流れ
//!   思考(THINK) → 状況と性格から次の行動を重み付き抽選 → 行動 → 思考 → ...
//!
//!   手ぶらの時   : 物を拾いに行く / キャラクターを掴みに行く / うろうろする / 狙われていたら避ける
//!   持っている時 : 狙う相手を選んで、投げられる距離まで近づき、相手の方を向いたら投げる
//!                  投げる相手がいない時(最後の2人で相手を持ち上げた時など)は、ステージの中央へ向けて投げる
//!   いつでも     : 必殺ゲージが満タンで、相手が技の範囲内なら必殺技を使う(技の中身は ToDo B2)
//!                  飛んでくる物に気付いたら、低い確率で飛び込んで避ける(わざと方向を間違えることもある)
//!
//! ■ 自然に見せるための工夫
//!   - 性格(攻撃的/慎重/バランス)ごとに思考時間・避けやすさ・投げる距離・狙う相手の選び方が違う
//!   - 思考時間は毎回ランダム(全員が同時に動き出さない)
//!   - 行動中も周りを見て、拾う物を取られた・狙う相手が倒れた・狙われた時は行動を切り替える
//!   - 行動ごとに制限時間があり、詰まって動けなくなっても考え直す
//!
//! ■ 調整(レベルデザイン)
//!   - 全員共通の値は Tuning (TUNING)、性格ごとの値は PersonalityParam (PERSONALITY_PARAMS) にまとめている
//!   - どちらも実行中に GUI(F5) の「CPU State」→「調整」から変えられる(全 CPU に効く。保存はされないので、
//!     良い値が決まったら ComponentCPUState.cpp の初期値を書き換える)
class ComponentCPUState : public ComponentStateMachine
{
public:
    BP_COMPONENT_DECL(ComponentCPUState, u8"CPU状態制御コンポーネント");

    void Init() override;

    void Update() override;

    void GUI() override;

private:
    //---------------------------------------------------------------
    // 行動
    //---------------------------------------------------------------
    // CPUの行動定数
    enum class CPU_ACTION
    {
        ACTION_THINK = 0,
        // ものを掴みに行く動き(物・キャラクター)
        ACTION_GRAB,
        // ものを持っている相手を避ける動き
        ACTION_AVOID_ATTACKER,
        // ものを持っている場合、相手に投げに行く動き
        ACTION_ATTACK,
        // 低確率で回避のためにその場で真上にジャンプする動き
        ACTION_EVASION_JUMP,
        // やることが無い時に場所を変える動き
        ACTION_WANDER,
        // ものを持っている相手・飛んでくる物から、横へ飛び込んで避ける動き(回避)
        ACTION_DODGE,
        // 投げる相手がいない時に、ステージの中央を向いて投げる動き(持ったままうろうろし続けないように)
        ACTION_THROW_AWAY,
        // 必殺技(技のモーションが終わるまで待つ)
        ACTION_SPECIAL,
        ACTION_NUM
    };

    //! @brief GUI 表示用の行動の名前
    static const char* ActionName(CPU_ACTION action);

    CPU_ACTION cur_action_  = CPU_ACTION::ACTION_THINK;
    CPU_ACTION prev_action_ = CPU_ACTION::ACTION_ATTACK;

    //---------------------------------------------------------------
    // 性格
    //---------------------------------------------------------------
    enum class CPU_PERSONALITY
    {
        AGGRESSIVE = 0,    //!< 攻撃的: すぐ動き、近い相手を遠くからでもどんどん狙う。あまり避けない
        CAUTIOUS,          //!< 慎重  : よく考え、よく避ける。弱っている相手を近くまで寄って確実に狙う
        BALANCED,          //!< バランス: その中間。操作プレイヤーを少し狙いやすい
        NUM
    };

    //! @brief 性格ごとのパラメータ
    struct PersonalityParam
    {
        const char* name;                     //!< GUI表示用の名前
        float       think_min;                //!< 思考時間の最小(秒)
        float       think_max;                //!< 思考時間の最大(秒)
        float       avoid_chance;             //!< 狙われた時に避ける確率(0～1)
        float       throw_range;              //!< この距離まで近づいたら投げる
        float       grab_character_weight;    //!< キャラクターを掴みに行く重み(物を拾う重みを1とした時)
        float       wander_weight;            //!< うろうろする重み(物を拾う重みを1とした時)
        float       target_near_weight;       //!< 狙う相手を選ぶ時、近さをどれだけ重視するか
        float       target_weak_weight;       //!< 狙う相手を選ぶ時、HPの少なさをどれだけ重視するか
        float       target_player_bonus;      //!< 狙う相手を選ぶ時、操作プレイヤーへのおまけ点
        float       dodge_chance;             //!< 飛んでくる物に気付いた時に、飛び込んで避けようとする確率(0～1)
        float       dodge_miss_chance;        //!< 避けようとした時に、方向を間違える確率(0～1。進路の前後へ飛んでしまう)
        float       special_chance;           //!< 必殺技を使える時に使う確率(0～1。Tuning::special_check_interval ごとに抽選)
    };
    //! 性格ごとのパラメータ(GUI から調整できるよう const にしていない)
    static PersonalityParam PERSONALITY_PARAMS[static_cast<int>(CPU_PERSONALITY::NUM)];

    //! @brief 全員共通の調整値 (単位：距離はステージの単位、時間は秒、角度は度、確率は 0～1)
    struct Tuning
    {
        // 行動の制限時間(これを過ぎたら考え直す)
        float grab_timeout   = 6.0f;    //!< 掴みに行く行動
        float attack_timeout = 7.0f;    //!< 投げに行く行動(過ぎたら向きが合っていなくても投げる)
        float walk_timeout   = 4.0f;    //!< 避ける・うろうろする行動

        // ステージ
        float arena_radius = 95.0f;    //!< うろうろ・避ける時にこの半径の外へ出ないようにする(ステージ半径は約120)

        // 掴む
        float grab_reach           = 12.0f;     //!< 手が届くとみなす距離
        float grab_search_range    = 150.0f;    //!< この距離以内の物を拾いに行く
        float grab_character_range = 60.0f;     //!< この距離以内のキャラクターを掴みに行く(動き回って追いつきにくいため短め)

        // 投げる
        float aim_angle          = 25.0f;    //!< 投げる前に相手の方向をどれだけ正確に向くか
        float throw_away_aim     = 30.0f;    //!< 投げる相手がいない時、ステージの中央をこの角度以内に向いたら投げる
        float throw_away_timeout = 1.5f;     //!< 投げる相手がいない時、中央を向けなくてもこの時間で投げる

        // 狙われた時に避ける(物を持ってこちらを向いている相手)
        float threat_distance       = 40.0f;    //!< この距離以内の相手を脅威とみなす
        float threat_angle          = 35.0f;    //!< 相手の正面からこの角度以内にいたら狙われているとみなす
        float threat_check_interval = 0.4f;     //!< 行動中に狙われているかを調べる間隔
        float interrupt_avoid_scale = 0.6f;     //!< 行動中に避ける確率の倍率(思考の後より避けにくくする)
        float avoid_cooldown        = 2.5f;     //!< 避けた後、次に避けるまでの時間
        float avoid_walk_min        = 18.0f;    //!< 歩いて避ける距離の最小
        float avoid_walk_max        = 28.0f;    //!< 歩いて避ける距離の最大
        float avoid_dodge_chance    = 0.3f;     //!< 避ける時に、歩く代わりに飛び込む確率

        // 飛んでくる物を飛び込んで避ける(回避)
        float projectile_check_interval = 0.1f;     //!< 飛んでくる物を調べる間隔
        float projectile_react_distance = 60.0f;    //!< 飛んでくる物がこの距離に入ったら気付く(投げた物の速さは約160/秒)
        float projectile_hit_width      = 10.0f;    //!< 飛んでくる物の進路からこの距離以内にいたら当たるとみなす
        float dodge_reaction_min        = 0.03f;    //!< 気付いてから飛び込むまでの時間の最小(遅れると間に合わない)
        float dodge_reaction_max        = 0.15f;    //!< 気付いてから飛び込むまでの時間の最大
        float dodge_direction_error     = 20.0f;    //!< 飛び込む方向のぶれ(±この角度)

        // 回避ジャンプ(その場で真上に跳ぶ)
        float evasion_jump_threat_distance = 10.0f;    //!< この距離以内に狙っている相手がいたら跳ぶことがある
        float evasion_jump_chance          = 0.3f;     //!< 跳ぶ確率
        float evasion_jump_cooldown        = 4.0f;     //!< 跳んだ後、次に跳ぶまでの時間

        // 必殺技
        float special_check_interval = 0.5f;    //!< 必殺技を使うかを抽選する間隔
    };
    static Tuning TUNING;

    //! @brief 調整値の GUI
    static void TuningGUI();

    CPU_PERSONALITY personality_ = CPU_PERSONALITY::BALANCED;

    //! @brief 自分の性格のパラメータ
    const PersonalityParam& Param() const;

    //---------------------------------------------------------------
    // 行動の開始(ACTIONを追加する場合は開始関数とDecideActionの抽選を追加する)
    //---------------------------------------------------------------
    //! @brief 思考を始める
    //! @param duration 思考時間(秒)。負の値なら性格に合わせてランダムに決める
    void StartThink(float duration = -1.0f);
    void StartGrabAction(ObjectWeakPtr target);
    void StartAvoidAttacker(ObjectPtr attacker);
    void StartAttackAction(ObjectWeakPtr target);
    void StartEvadeJump();
    void StartWander();
    //! @brief 投げる相手がいない時に、ステージの中央を向いて投げに行く
    void StartThrowAway();
    //! @brief 飛び込んで避ける
    //! @return 飛び込めたら true (物を持っている時・クールダウン中などは false)
    bool StartDodgeAction(const float3& direction);
    //! @brief 必殺技を使う
    //! @return 発動したら true
    bool StartSpecialAction();

    //! @brief 物を持っている時の次の行動(相手がいれば投げに行く、いなければ中央へ投げる)
    void StartHoldingAction();

    //! @brief 思考が終わった時に、状況と性格から次の行動を決める
    void DecideAction();

    //---------------------------------------------------------------
    // 行動中の更新
    //---------------------------------------------------------------
    void UpdateGrabAction();
    void UpdateAttackAction();
    void UpdateThrowAwayAction();
    void UpdateWalkEndAction();    //!< 歩き終わったら考え直すだけの行動(避ける・うろうろ)

    //! @brief 投げ終わったら考え直す(投げに行く行動・中央へ投げる行動で共通)
    //! @return 投げステート中なら true (投げ終わるまで他の処理をしない)
    bool UpdateThrowing();

    //! @brief 狙われていたら、確率で今の行動をやめて避ける
    //! @return 避ける行動に切り替えたらtrue
    bool TryInterruptByThreat();

    //! @brief 飛んでくる物に気付いたら、確率で飛び込んで避ける(どの行動中でも呼ぶ)
    //! @return 飛び込んだら true
    bool TryDodgeProjectile();

    //! @brief 必殺技が使えて相手が範囲内なら、確率で使う(どの行動中でも呼ぶ)
    //! @return 発動したら true
    bool TrySpecial();

    //! @brief 回避ジャンプを発動するか(低確率・クールダウンあり)
    bool IsEvadeJumpTrigger();

    //---------------------------------------------------------------
    // 周りの状況を調べる
    //---------------------------------------------------------------
    //! @brief 物を持ち上げ終わって手に持っているか(持ち上げ中は含まない)
    bool IsHolding() const;

    //! @brief 自分を狙っている(物を持ってこちらを向いている)一番近い相手
    ObjectPtr GetThreat();

    //! @brief 自分に向かって飛んでくる物(投げられた物)を探す
    //! @param[out] out_dir 飛んでくる向き(XZ 平面の単位ベクトル)
    //! @return 一番近い物(無ければ nullptr)
    ObjectPtr GetIncomingProjectile(float3& out_dir) const;

    //! @brief 飛んでくる物を避ける方向を決める(確率でわざと間違える)
    //! @param projectile_dir 飛んでくる向き
    //! @param projectile_pos 飛んでくる物の位置
    float3 CalcProjectileDodgeDirection(const float3& projectile_dir, const float3& projectile_pos);

    //! @brief 投げる相手を選ぶ(近さ・HP・操作プレイヤーかどうか・ランダムで点数をつける)
    ObjectWeakPtr ChooseAttackTarget();

    //! @brief 生きていて誰にも持たれていない相手(自分以外)の人数
    //! @param except この相手は数えない(掴みに行こうとしている相手など)
    int CountAttackableCharacters(const ObjectPtr& except = nullptr) const;

    //! @brief 掴みに行く対象を選ぶ
    //! @param character true: キャラクターから選ぶ / false: 岩・丸太・スライムなどの物から選ぶ
    ObjectWeakPtr ChooseGrabTarget(bool character);

    //! @brief 掴みに行く対象がまだ掴める状態か
    bool IsGrabTargetValid(const ObjectPtr& target) const;

    //! @brief 自分の正面が対象の方向を向いているか
    //! @param max_angle_deg この角度以内なら向いているとみなす(度)
    bool IsFacing(const ObjectPtr& target, float max_angle_deg) const;
    //! @brief 自分の正面が指定の位置の方向を向いているか
    bool IsFacingPosition(const float3& position, float max_angle_deg) const;

    //! @brief 視線判定で捉えた掴み対象に手が届いているか(体が触れていて正面にある物だけが候補になる)
    bool IsEyeSightTargetInReach() const;

    //! @brief ダウンから復帰した(ComponentStateMachine から呼ばれる)
    void OnRecover() override;

    //! @brief 2点間のXZ平面上の距離
    static float DistanceXZ(const float3& a, const float3& b);

    //! @brief a～bのランダムな値
    static float RandomRange(float a, float b);

    //! @brief 確率 chance(0～1)で true
    static bool RandomChance(float chance);

    //! @brief XZ 平面で正規化したベクトル(長さがほぼ 0 なら fallback)
    static float3 NormalizeXZ(const float3& v, const float3& fallback = {0.0f, 0.0f, 1.0f});

    //! @brief XZ 平面でベクトルを回転する
    static float3 RotateXZ(const float3& v, float degree);

    //---------------------------------------------------------------
    // 状態
    //---------------------------------------------------------------
    ObjectWeakPtr target_want_grab_;    //!< 掴みに行っている対象
    ObjectWeakPtr attack_target_;       //!< 投げようとしている相手

    float action_timer_       = 0.0f;    //!< 今の行動を始めてからの時間(秒)
    float threat_check_timer_ = 0.0f;    //!< 狙われているかを次に調べるまでの時間(秒)
    float avoid_cooldown_     = 0.0f;    //!< 避けた後、次に避けられるまでの時間(秒)

    float evasion_jump_cooldown_timer_ = 0.0f;    //!< 回避ジャンプの残りクールダウン(秒)

    // 飛んでくる物の回避
    float         projectile_check_timer_ = 0.0f;               //!< 飛んでくる物を次に調べるまでの時間(秒)
    ObjectWeakPtr reacted_projectile_;                          //!< 抽選済みの飛んでくる物(同じ物で何度も抽選しない)
    bool          dodge_pending_       = false;                 //!< 飛び込む予定がある(反応の遅れを待っている)
    float         dodge_pending_timer_ = 0.0f;                  //!< 飛び込むまでの残り時間(秒)
    float3        dodge_pending_dir_   = {0.0f, 0.0f, 0.0f};    //!< 飛び込む方向

    float special_check_timer_ = 0.0f;    //!< 必殺技を使うかを次に抽選するまでの時間(秒)

    //--------------------------------------------------------------------
    //! @name Cereal処理
    //--------------------------------------------------------------------
    //@{

    //! @brief セーブ
    // @param arc アーカイバ
    // @param ver バージョン
    CEREAL_SAVELOAD(arc, ver) { arc(cereal::make_nvp("Component", cereal::base_class<Component>(this))); }
};

CEREAL_CLASS_VERSION(ComponentCPUState, 1);
