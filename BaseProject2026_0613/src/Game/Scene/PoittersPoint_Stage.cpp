//---------------------------------------------------------------------------
//! @file   PoittersPoint_Stage.cpp
//! @brief  PoittersPointステージシーン
//---------------------------------------------------------------------------
#include "PoittersPoint_Stage.h"
#include "Game/System/PoittersPoint_Vfx.h"
#include "PoittersPoint_GameOver.h"
#include "PoittersPoint_Clear.h"
#include "PoittersPoint_GameSet.h"
#include "Game/Object/PoittersPoint_Player.h"
#include "Game/Object/PoittersPoint_Ground.h"
#include "Game/Object/PoittersPoint_Camera.h"
#include "Game/Object/PoittersPoint_Enemy.h"
#include "Game/Object/PoittersPoint_Rock.h"
#include "Game/System/PoittersPoint_Timer.h"
#include "Game/Object/PoittersPoint_Slime.h"
#include "Game/Object/PoittersPoint_Log.h"
#include "Game/System/PoittersPoint_PhysicsHelper.h"

#include <System/Scene.h>
#include <System/Component/Component.h>
#include <System/Component/ComponentModel.h>
#include <System/Component/ComponentCollisionModel.h>
#include <System/Component/ComponentCollisionCapsule.h>
#include <System/Component/ComponentSpringArm.h>
#include <System/Component/ComponentObjectController.h>
#include <Game/Component/ComponentPlayerState.h>
#include <Game/Component/ComponentCPUState.h>

#include <Game/Component/ComponentStateMachine.h>
#include <Game/Component/ComponentGrabbable.h>
#include <Game/Component/ComponentHitPoints.h>
#include <Game/Component/ComponentMagicPoint.h>
#include <Game/Component/ComponentItemSpawner.h>

#include <algorithm>

namespace PoittersPoint {

// namespace PoittersPoint

//! @brief 初期化
//! @return 初期化済み
bool PoittersPoint_Stage::Init()
{
    // 画面表示(体力の枠など)の画像・フォントを読み込む
    hud_.Init();

    // 最初に1回動作する
    // ただし trueを返さなければ Initに何回も来る仕様。

    // create<>(名前、transformがいるか、更新の優先順位、描画の優先順位);

    //---------------------------------------------------------------
    // 試合の初期化
    // ※タイトル → キャラセレ → ステージ と2周目以降に来た時のため、ここで必ず戻す
    //---------------------------------------------------------------
    game_state_   = GameState::Countdown;    // 3, 2, 1, GO! から始める
    result_timer_ = 0.0f;
    countdown_    = COUNTDOWN_TIME;
    play_time_    = 0.0f;
    cpu_count_    = 0;
    last_standing_.clear();
    last_result_ = {};
    tracks_.clear();    // 順位決めに使う追跡記録(前回試合の分を消す)
    timer_.SetMaxTime(MATCH_TIME);
    timer_.Init();    // 残り時間を制限時間にする

    // エフェクトを先に読み込んでおく(初めて出た時に一瞬止まらないように)
    Vfx::Preload();

#if 1
    // 地面(物理の静的メッシュ + 外周の壁)
    ground_ = Scene::Object::Create<Ground>();
#else
    // 地面生成(Component: モデル、モデルコリジョン)
    {
        auto ground = Scene::Object::Create<Object>("Ground");
        Scene::Object::Create<PoittersPoint_Timer>();
        ground->AddComponent<ComponentModel>("data/Sample/SwordBout/Stage/Stage00.mv1");
        ground->AddComponent<ComponentCollisionModel>();
        if(auto collision = ground->GetComponent<ComponentCollisionModel>()) {
            // 所属するグループを「GROUND」とします
            collision->SetCollisionGroup(ComponentCollision::CollisionGroup::GROUND);
            collision->AttachToModel();    // コリジョンをモデルに合わせる
        }
    }
#endif
#if 1    //プレイヤー作成
    // キャラクターのデータ(モデル・性能)は PoittersPoint_CharacterData.cpp にまとめてある
    // @todo キャラクターセレクトで選んだキャラクターを使う (ToDo A6)
    auto player = Player::Spawn(CharacterType::Knight, "", {0.0f, 8.0f, 0.0f});
    // プレイヤー入力用のステートマシンをここで付与する(Player::Initでは付与しない)
    player->AddComponent<ComponentPlayerState>();
    // HUD の並び・色(1P は 0 番の枠)と頭上の表示名
    // @todo 4人対戦(ToDo A4)で人間が複数になったら、何P かをここで割り当てる
    player->SetEntry(0, "1P", true);
    // 勝敗判定のために操作プレイヤーを覚えておく
    player_ = player;

    //Scene::Object::Create<Player>();
#else
    // プレイヤー生成(Component: モデル、カプセルコリジョン、オブジェクトコントローラ)
    {
        auto player = Scene::Object::Create<Object>("Player");
        player->SetTranslate({0, 5, 0});
        player->AddComponent<ComponentModel>("data/Sample/Player/Model.mv1");
        if(auto model = player->GetComponent<ComponentModel>()) {
            model->SetAnimation({
                {"idle", "data/Sample/Player/Anim/Idle.mv1", 1, 1.0f}, // Idle
                {"walk", "data/Sample/Player/Anim/Walk.mv1", 1, 1.0f}  // Walk
            });
        }
        player->AddComponent<ComponentCollisionCapsule>();
        if(auto collision = player->GetComponent<ComponentCollisionCapsule>()) {
            // 所属するグループを「PLAYER」とします
            collision->SetCollisionGroup(ComponentCollision::CollisionGroup::PLAYER);
            // Collisionの重力を有効にします
            collision->UseGravity();
            collision->SetRadius(3.0f);     // コリジョンの半径を3.0 にする
            collision->SetHeight(13.0f);    // コリジョンの高さを13.0 にする
        }
        player->AddComponent<ComponentObjectController>();
        if(auto ctl = player->GetComponent<ComponentObjectController>()) {
            ctl->SetMoveSpeed(0.3f);
            ctl->SetRotateSpeed(20.0f);
        }
    }
#endif

#if 1
    Scene::Object::Create<Camera>();
#else
    // カメラ生成(Component: モデル、カプセルコリジョン、オブジェクトコントローラ)
    {
        auto camera = Scene::Object::Create<Object>("Camera");    //オブジェクトをカメラという名前で生成
        camera->AddComponent<ComponentCamera>();                  //カメラコンポーネントを付ける
        if(auto c = camera->GetComponent<ComponentCamera>()) {
            c->SetPositionAndTarget({0, 20, -50}, {0, 10, 0});
        }
        camera->AddComponent<ComponentSpringArm>();
        if(auto c = camera->GetComponent<ComponentSpringArm>()) {
            c->SetSpringArmObject("Player");
        }
    }
#endif
    //for(int i = 0; i < MAX_ENEMIES; i++) {
    //    Scene::Object::Create<Enemy>();
    //}

    // CPUキャラクター(操作プレイヤーと合わせて4人対戦)
    // 4キャラクターの性能の違いが分かるよう、CPU は操作プレイヤー(騎士)以外の3種類にする
    // @todo キャラクターセレクト(ToDo A6)ができたら、操作プレイヤーの選んだキャラクター以外から決める
    createCPU({40.0f, 8.0f, -30.0f}, CharacterType::Wizard);
    createCPU({-45.0f, 8.0f, 25.0f}, CharacterType::Power);
    createCPU({10.0f, 8.0f, 55.0f}, CharacterType::Ninja);

    //for(int i = 0; i < 5; i++) {
    //    Scene::Object::Create<Bullet>();
    //}
    // 外周の壁は Ground が物理(Jolt)の静的ボディとして作る
    // (以前の Wall は SetTranslate で押し戻す方式で、物理で動くキャラクターには効かなかったため使わない)

    Scene::Object::Create<Rock>();
    Scene::Object::Create<Log>();

    Scene::Object::Create<Slime>();

    // --------------------------------------------------
    // アイテムスポナー(ドラゴン)の生成
    //  ステージ上のマスを巡回して投げ物を補充する
    // --------------------------------------------------
    {
        auto spawner_obj = Scene::Object::Create<Object>("ItemSpawner");
        // スポナーを置く位置(Init で最初に向かうマスの上空へ移動する)
        spawner_obj->SetTranslate({0.0f, 10.0f, 0.0f});
        // のちにモデルの変更をする際に使います
        // spawner_obj->AddComponent<ComponentModel>("data/Game/Models/UFO/.mv1");

        // アイテムスポナーコンポーネントを追加
        spawner_obj->AddComponent<ComponentItemSpawner>();
    }
    return true;
}

//! @brief 更新
void PoittersPoint_Stage::Update()
{
    // HUD の演出(被弾で揺れる・体力バーが遅れて減る など)
    hud_.Update(GetDeltaTime());

    // ステージ外へ落ちた物・キャラクターを中央へ戻す
    RespawnFallenObjects();

    //---------------------------------------------------------------
    // デバッグ操作
    //  F3 : 操作プレイヤーを倒す / F7 : CPUを追加 / F8 : CPUを1体倒す / F9 : カメラの図形・中心点表示切替
    //---------------------------------------------------------------
    if(Input::IsKeyDown(KEY_INPUT_F3)) {
        defeatPlayer();
    }
    if(Input::IsKeyDown(KEY_INPUT_F7)) {
        auto  randomRange = [](float start, float end) { return start + (end - start) * ((float)rand() / RAND_MAX); };
        float theta       = randomRange(0.0f, DX_TWO_PI_F);
        float r           = randomRange(10.0f, 90.0f);
        createCPU({cosf(theta) * r, 30.0f, sinf(theta) * r});
    }
    if(Input::IsKeyDown(KEY_INPUT_F8)) {
        defeatCPU();
    }
    if(Input::IsKeyDown(KEY_INPUT_F9)) {
        if(auto camera = Scene::Object::Get<Camera>()) {
            camera->SetDebugDraw(!camera->IsDebugDraw());
        }
    }

    //---------------------------------------------------------------
    // 試合の進行
    //---------------------------------------------------------------
    switch(game_state_) {
    case GameState::Countdown:
        // カウントダウン中は誰も動けない(残り時間も減らさない)
        setCharactersLocked(true);
        countdown_ -= GetDeltaTime();
        if(countdown_ <= 0.0f) {
            setCharactersLocked(false);
            game_state_ = GameState::Playing;
            play_time_  = 0.0f;
        }
        break;

    case GameState::Playing:
        // 残り時間を減らし、勝敗を判定する
        play_time_ += GetDeltaTime();
        timer_.Update();
        // 必殺ゲージは試合中だけ、時間とともに溜まる(当てた時・当てられた時の分は Player::TakeHit)
        addSpecialGaugeOverTime(GetDeltaTime());
        updateJudge();
        break;

    case GameState::Result:
        // 倒れる演出や勝敗の表示を見せてからシーンを切り替える
        result_timer_ += GetDeltaTime();
        if(RESULT_WAIT_TIME <= result_timer_) {
            Scene::Change(Scene::GetScene<PoittersPoint_GameSet>());
            game_state_ = GameState::Finished;    // シーン切り替えの要求は1回だけ
        }
        break;

    case GameState::Finished:
        break;
    }

    //// 毎フレーム動作する
    //counter2++;

    ////テスト用
    //if(auto obj = Scene::Object::Get<Object>("OBJ")) {
    //    obj->AddTranslate({0.001, 0, 0});
    //}

    //printfDx("\nDEAD ENEMY: %d", enemy_dead_count);

    //{
    //    // Enemyという名前がついたObjectをVectorで複数取得
    //    auto enemies = Scene::Base::GetObjectsPtr<Object>("Enemy");

    //    // Vectorのメソッドでサイズを取得
    //    auto enemy_num = enemies.size();

    //    // エネミーの上限数から先ほど取得したサイズを引いてリリース済みのエネミー数を求める
    //    auto released_enemy_num = MAX_ENEMIES - enemy_num;
    //    // 死亡カウントの中身に代入する
    //    enemy_dead_count = released_enemy_num;

    //    // もし死亡カウントがエネミーの上限数以上なら
    //    if(MAX_ENEMIES <= released_enemy_num) {
    //        //Scene::Change(Scene::GetScene<TutorialX_GameOver>());

    //        bool canCreateEnemy = true;
    //        auto objs           = Scene::Object::GetArray<Enemy>();
    //        for(int i = 0; i < objs.size(); i++) {
    //            if(objs[i]->GetName() == "Enemy" || objs[i]->is_dead == false) {
    //                canCreateEnemy = false;
    //            }
    //        }

    //        if(canCreateEnemy) {
    //            // エネミーを生成する
    //            createEnemy();

    //            for(int i = 0; i < objs.size(); i++) {
    //                Scene::Object::Release(objs[i]);
    //            }
    //        }
    //    }
    //}
}

//! @brief ステージ外へ落ちた物・キャラクターを中央へ戻す
void PoittersPoint_Stage::RespawnFallenObjects()
{
    auto ground = ground_.lock();
    if(!ground)
        return;

    const float fall_out_y = ground->GetFallOutHeight();
    for(auto& obj : Scene::Object::GetArray<Object>()) {
        // 物理で動く物(投げ物・キャラクター)だけが対象。持たれている物は持ち主が落ちれば一緒に戻る
        auto grabbable = obj->GetComponent<ComponentGrabbable>();
        if(!grabbable || grabbable->IsHeld())
            continue;

        if((float)obj->GetTranslate().y < fall_out_y)
            PhysicsHelper::Warp(obj.get(), ground->GetRespawnPosition());
    }
}

//! @brief GUI表示
void PoittersPoint_Stage::GUI()
{
    // 入力(Int)で、privateにある counter を指定
    ImGui::InputInt("Counter", &counter);

    ImGui::InputInt("(Test)Counter2", &counter2);
    ImGui::InputInt("(Test)Counter3", &counter3);

    // 試合の状態
    ImGui::Separator();
    ImGui::Text(u8"残り時間: %.1f 秒 / 生存者: %d 人", timer_.GetTimer(), countAlive());

    // デバッグ操作
    ImGui::Text(u8"F3:自分を倒す / F7:CPU追加 / F8:CPUを倒す / F9:カメラ図形表示");
    if(ImGui::Button(u8"CPUを追加")) {
        createCPU({0.0f, 30.0f, -40.0f});
    }
    ImGui::SameLine();
    if(ImGui::Button(u8"CPUを1体倒す")) {
        defeatCPU();
    }
    ImGui::SameLine();
    if(ImGui::Button(u8"自分を倒す")) {
        defeatPlayer();
    }
    if(ImGui::Button(u8"残り時間を5秒にする")) {
        timer_.SetTime(5.0f);
    }
}

//! @brief 勝敗の判定
//!
//! ルール(仕様: 生存者が1人になるまで投げ合う。操作プレイヤーが倒れても試合は続く)
//!  - まだ戦えるキャラクターが1人になった                → その1人が勝ち
//!  - 最後の数人が同じフレームに倒れた(爆発など)        → 直前まで戦えていた全員が同列1位
//!  - 時間切れ: まだ戦えるキャラクターの中で残り体力が一番多い人が勝ち。同点なら全員が同列1位(仕様 Q1)
void PoittersPoint_Stage::updateJudge()
{
    auto standing = getStandingCharacters();

    // 順位決めに使う記録を、今戦えているキャラクター分更新する(倒れた後の記録はそのまま残す)
    updateResultTracks(standing);

    std::vector<PlayerPtr> winners;
    MatchResult::Reason    reason = MatchResult::Reason::LastOne;

    if(standing.size() <= 1) {
        if(standing.size() == 1) {
            winners = standing;
        }
        else {
            // 全員が同時に倒れた: 前のフレームまで戦えていた全員を同列1位にする
            for(auto& weak : last_standing_) {
                if(auto character = std::dynamic_pointer_cast<Player>(weak.lock())) {
                    winners.push_back(character);
                }
            }
        }
    }
    else if(timer_.IsTimeUp()) {
        // 時間切れ: 残り体力で比べる
        // 画面に表示している整数の値で比べる(見た目が同じHPなら同点として扱う)
        reason    = MatchResult::Reason::TimeUp;
        auto hpOf = [](const PlayerPtr& character) {
            auto hp = character->GetComponent<ComponentHitPoints>();
            return hp ? static_cast<int>(ceilf(hp->GetHitPoints())) : 0;
        };
        int max_hp = 0;
        for(auto& character : standing) {
            max_hp = std::max(max_hp, hpOf(character));
        }
        for(auto& character : standing) {
            if(hpOf(character) == max_hp) {
                winners.push_back(character);
            }
        }
    }
    else {
        // 試合続行。同時に倒れた時のために、今戦えているキャラクターを覚えておく
        last_standing_.assign(standing.begin(), standing.end());
        return;
    }

    // 決着
    last_result_ = makeResult(reason, winners);

    // auto player = player_.lock();
    // is_win_     = std::any_of(winners.begin(), winners.end(), [&](const PlayerPtr& w) { return w == player; });

    game_state_   = GameState::Result;
    result_timer_ = 0.0f;
    timer_.SetPause(true);
}

//! @brief まだ戦えるキャラクターの一覧を取得する
std::vector<PlayerPtr> PoittersPoint_Stage::getStandingCharacters()
{
    std::vector<PlayerPtr> standing;
    for(auto& character : Scene::Object::GetArray<Player>()) {
        if(!character->IsAlive()) {
            continue;    // 脱落処理が始まっている
        }
        auto hp = character->GetComponent<ComponentHitPoints>();
        if(hp && hp->IsDead()) {
            continue;    // HPが0になり、脱落処理を待っている
        }
        standing.push_back(character);
    }
    return standing;
}

//! @brief 生存しているキャラクターの数を数える
int PoittersPoint_Stage::countAlive() const
{
    return static_cast<int>(getStandingCharacters().size());
}

//! @brief 勝者の一覧から試合結果を作る
MatchResult PoittersPoint_Stage::makeResult(MatchResult::Reason reason, const std::vector<PlayerPtr>& winners) const
{
    MatchResult result;
    result.reason_ = reason;
    for(auto& character : winners) {
        MatchResult::Winner winner;
        winner.label_    = getCharacterLabel(character);
        winner.slot_     = character->GetSlot();
        winner.type_     = character->GetCharacterType();
        winner.is_human_ = (character == player_.lock());
        result.winners_.push_back(winner);
    }

    // 枠の番号の組み替えなど、記録に残らなかった勝者は結果から補う
    auto ordered = tracks_;
    for(const auto& winner : result.winners_) {
        bool recorded = false;
        for(const auto& track : ordered) {
            if(track.slot_ == winner.slot_) {
                recorded = true;
                break;
            }
        }
        if(!recorded) {
            ResultTrack track;
            track.label_    = winner.label_;
            track.slot_     = winner.slot_;
            track.type_     = winner.type_;
            track.is_human_ = winner.is_human_;
            track.survive_  = play_time_;
            ordered.push_back(track);
        }
    }

    // 順位を決める並び: 勝者を先頭に、その後は 戦えていた時間 → 残り体力 → 枠の番号
    auto is_winner_slot = [&result](int slot) {
        for(const auto& winner : result.winners_) {
            if(winner.slot_ == slot) {
                return true;
            }
        }
        return false;
    };
    std::stable_sort(ordered.begin(), ordered.end(), [&](const ResultTrack& a, const ResultTrack& b) {
        const bool win_a = is_winner_slot(a.slot_);
        const bool win_b = is_winner_slot(b.slot_);
        if(win_a != win_b)
            return win_a;    // 勝者は何人来ても先頭(同列1位)
        if(a.survive_ != b.survive_)
            return a.survive_ > b.survive_;    // 最後まで戦えた人が上
        if(a.hp_ != b.hp_)
            return a.hp_ > b.hp_;    // 時間切れでまだ戦えていた人の並び
        return a.slot_ < b.slot_;
    });

    // 並んだ位置をそのまま順位にする(先頭の k 人が同列1位なら、次は k+1 位)
    for(size_t i = 0; i < ordered.size(); ++i) {
        MatchResult::Participant participant;
        participant.label_    = ordered[i].label_;
        participant.slot_     = ordered[i].slot_;
        participant.type_     = ordered[i].type_;
        participant.is_human_ = ordered[i].is_human_;
        participant.survive_  = ordered[i].survive_;
        participant.rank_     = is_winner_slot(ordered[i].slot_) ? 1 : static_cast<int>(i) + 1;
        result.participants_.push_back(participant);
    }
    return result;
}

//! @brief 参加したキャラクターの順位に使う記録を、今戦えているキャラクター分更新する
void PoittersPoint_Stage::updateResultTracks(const std::vector<PlayerPtr>& standing)
{
    for(auto& character : standing) {
        const int slot = character->GetSlot();
        if(slot < 0) {
            continue;    // 枠が割り当てられていないキャラクターは結果に載せない
        }

        // 表示と同じ整数のHPで比べる(時間切れの時に見た目と同じHPなら同点として扱う)
        auto      hp       = character->GetComponent<ComponentHitPoints>();
        const int hp_value = hp ? static_cast<int>(ceilf(hp->GetHitPoints())) : 0;

        bool recorded = false;
        for(auto& track : tracks_) {
            if(track.slot_ != slot) {
                continue;
            }
            track.label_    = character->GetLabel();
            track.type_     = character->GetCharacterType();
            track.is_human_ = character->IsHuman();
            track.survive_  = play_time_;    // 今も戦えている = ここまで生き残った
            track.hp_       = hp_value;
            recorded        = true;
            break;
        }
        if(!recorded) {
            ResultTrack track;
            track.label_    = character->GetLabel();
            track.slot_     = slot;
            track.type_     = character->GetCharacterType();
            track.is_human_ = character->IsHuman();
            track.survive_  = play_time_;
            track.hp_       = hp_value;
            tracks_.push_back(track);
        }
    }

    // 枠の番号順に保つ(表示の並び・比較を見やすくする)
    std::sort(tracks_.begin(), tracks_.end(), [](const ResultTrack& a, const ResultTrack& b) { return a.slot_ < b.slot_; });
}

//! @brief キャラクターの表示名
//! @note  脱落処理で ComponentPlayerState が外されることがあるため、操作プレイヤーかどうかは player_ と比べて判断する
//! @todo  4人対戦(ToDo A4)で人間が複数になったら、何Pかをキャラクターに持たせて "1P"〜"4P" にする
std::string PoittersPoint_Stage::getCharacterLabel(const PlayerPtr& character) const
{
    // 表示名はキャラクターが持っている(Player::SetEntry)
    return character->GetLabel();
}

//! @brief 終了
void PoittersPoint_Stage::Exit()
{
    hud_.Exit();
}

//! @brief 描画(UI)
//! 表示はすべて HUD にまとめている(残り時間・体力の枠・頭上の表示・開始と決着の演出)
void PoittersPoint_Stage::LateDraw()
{
    HUD::Frame frame;
    switch(game_state_) {
    case GameState::Countdown:
        frame.phase_ = HUD::Phase::Countdown;
        break;
    case GameState::Playing:
        frame.phase_ = HUD::Phase::Playing;
        break;
    default:
        frame.phase_ = HUD::Phase::Result;
        break;
    }
    frame.countdown_   = countdown_;
    frame.play_time_   = play_time_;
    frame.remain_time_ = timer_.GetTimer();
    frame.result_      = &last_result_;
    frame.result_time_ = result_timer_;
    hud_.Draw(frame);
}

//! @brief まだ戦えるキャラクターの必殺ゲージを、時間の分だけ溜める
void PoittersPoint_Stage::addSpecialGaugeOverTime(float delta_time)
{
    for(auto& character : getStandingCharacters()) {
        if(auto gauge = character->GetComponent<ComponentMagicPoint>()) {
            gauge->AddGauge(SpecialGauge::PER_SECOND * delta_time);
        }
    }
}

//! @brief キャラクターを動けなくする / 動けるようにする
void PoittersPoint_Stage::setCharactersLocked(bool locked)
{
    for(auto& character : Scene::Object::GetArray<Player>()) {
        for(auto& machine : character->GetComponents<ComponentStateMachine>()) {
            machine->SetStatus(Component::StatusBit::Enable, !locked);
        }
        for(auto& state : character->GetComponents<ComponentState>()) {
            state->SetStatus(Component::StatusBit::Enable, !locked);
        }
    }
}

void PoittersPoint_Stage::createCPU(const float3& position, CharacterType type)
{
    cpu_count_++;
    const std::string name          = "CPU" + std::to_string(cpu_count_);
    auto              cpu_character = Player::Spawn(type, name, position);
    // HUD の枠は 1P の後ろに並べる(CPU1 は 1 番の枠)
    cpu_character->SetEntry(cpu_count_, name, false);
    // CPU用のステートマシンをここで付与する(Player::Initでは付与しない)
    cpu_character->AddComponent<ComponentCPUState>();
}

void PoittersPoint_Stage::defeatCPU()
{
    // 生存している最後のCPUのHPを0にする
    // 脱落処理(倒れる演出・持ち物を手放す等)は通常の被弾と同じくPlayer側で行われる
    auto players = Scene::Object::GetArray<Player>();
    for(auto it = players.rbegin(); it != players.rend(); ++it) {
        auto& p = *it;
        if(!p || !p->IsAlive() || !p->GetComponent<ComponentCPUState>()) {
            continue;
        }
        if(auto hp = p->GetComponent<ComponentHitPoints>()) {
            if(hp->IsDead()) {
                continue;    // 既にHP0で脱落待ち
            }
            hp->TakeDamage(hp->GetMaxHitPoints());
            break;
        }
    }
}

void PoittersPoint_Stage::defeatPlayer()
{
    if(auto player = player_.lock()) {
        if(auto hp = player->GetComponent<ComponentHitPoints>()) {
            hp->TakeDamage(hp->GetMaxHitPoints());
        }
    }
}

void PoittersPoint_Stage::AddDeadEnemy()
{
    enemy_dead_count++;
    if(MAX_ENEMIES <= enemy_dead_count) {
        createEnemy();
        enemy_dead_count = 0;
    }
}

void PoittersPoint_Stage::createEnemy()
{
    for(int i = 0; i < MAX_ENEMIES; i++) {
        Scene::Object::Create<Enemy>();
    }
}

}    // namespace PoittersPoint
