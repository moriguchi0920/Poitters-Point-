//---------------------------------------------------------------------------
//! @file   PoittersPoint_Stage.cpp
//! @brief  PoittersPointステージシーン
//---------------------------------------------------------------------------
#include "PoittersPoint_Stage.h"
#include "PoittersPoint_GameOver.h"
#include "PoittersPoint_Clear.h"
#include "PoittersPoint_CharacterSelect.h"
#include "Game/Object/PoittersPoint_Player.h"
#include "Game/Object/PoittersPoint_Ground.h"
#include "Game/Object/PoittersPoint_Camera.h"
#include "Game/Object/PoittersPoint_Enemy.h"
#include "Game/Object/PoittersPoint_Rock.h"
#include "Game/System/PoittersPoint_Timer.h"
#include "Game/Object/PoittersPoint_Slime.h"
#include "Game/Object/PoittersPoint_Log.h"
#include "Game/System/PoittersPoint_PhysicsHelper.h"
#include "Game/System/PoittersPoint_PlayerInput.h"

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
    pause_popup_.Init();

    // 枠ごとの入力のデバッグ表示の文字(日本語を出すので UTF-8)
    {
        const float scale = std::min(WINDOW_W / 1280.0f, WINDOW_H / 720.0f);
        font_debug_       = CreateFontToHandle("Meiryo UI", static_cast<int>(14 * scale), 4, DX_FONTTYPE_ANTIALIASING_EDGE_8X8, -1, 1);
        if(font_debug_ != -1) {
            SetFontCharCodeFormatToHandle(DX_CHARCODEFORMAT_UTF8, font_debug_);
        }
    }

    // 最初に1回動作する
    // ただし trueを返さなければ Initに何回も来る仕様。

    // create<>(名前、transformがいるか、更新の優先順位、描画の優先順位);

    //---------------------------------------------------------------
    // 試合の初期化
    // ※タイトル → キャラセレ → ステージ と2周目以降に来た時のため、ここで必ず戻す
    //---------------------------------------------------------------
    game_state_   = GameState::Countdown;    // 3, 2, 1, GO! から始める
    is_win_       = false;
    result_timer_ = 0.0f;
    countdown_    = COUNTDOWN_TIME;
    play_time_    = 0.0f;
    cpu_count_    = 0;
    human_count_  = 0;
    player_.reset();
    last_standing_.clear();
    last_result_ = {};
    timer_.SetMaxTime(MATCH_TIME);
    timer_.Init();    // 残り時間を制限時間にする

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
    // キャラクターセレクトで決めた内容(枠ごとのキャラクターと、人間 / CPU)のとおりに4人を作る
    //  人間の枠 → キーボードで操作するプレイヤー(表示は 1P〜4P)
    //  CPU の枠 → CPU(表示は CPU1〜CPU3)
    {
        // 枠ごとの出現位置(0 番目の枠が真ん中)
        static const float3 SPAWN_POSITIONS[PoittersPoint_CharacterSelect::SLOT_COUNT] = {
            {  0.0f, 8.0f,   0.0f},
            { 40.0f, 8.0f, -30.0f},
            {-45.0f, 8.0f,  25.0f},
            { 10.0f, 8.0f,  55.0f},
        };
        const auto& entries = PoittersPoint_CharacterSelect::GetLastEntries();
        for(int slot = 0; slot < PoittersPoint_CharacterSelect::SLOT_COUNT; ++slot) {
            if(entries[slot].is_human_) {
                createHuman(SPAWN_POSITIONS[slot], entries[slot].type_, slot);
            }
            else {
                createCPU(SPAWN_POSITIONS[slot], entries[slot].type_, slot);
            }
        }
        // 人間が2人以上の時は、枠ごとの入力のデバッグ表示を最初から出す(F11 で消せる)
        show_input_debug_ = (human_count_ >= 2);
    }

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
    // 枠(1P〜4P)ごとの入力を読む(キャラクターは自分の枠の入力だけで動く)
    PlayerInput::Update();

    // 中断の確認を開いている間は、試合(残り時間・HUD の演出・キャラクター・物理)を止める
    if(updatePausePopup()) {
        return;
    }

    // HUD の演出(被弾で揺れる・体力バーが遅れて減る など)
    hud_.Update(GetDeltaTime());

    // ステージ外へ落ちた物・キャラクターを中央へ戻す
    RespawnFallenObjects();

    //---------------------------------------------------------------
    // デバッグ操作
    //  F3 : 操作プレイヤーを倒す / F7 : CPUを追加 / F8 : CPUを1体倒す / F9 : カメラの図形・中心点表示切替
    //  F11 : 枠ごとの入力のデバッグ表示切替
    //---------------------------------------------------------------
    if(Input::IsKeyDown(KEY_INPUT_F11)) {
        show_input_debug_ = !show_input_debug_;
    }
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
        updateJudge();
        break;

    case GameState::Result:
        // 倒れる演出や勝敗の表示を見せてからシーンを切り替える
        result_timer_ += GetDeltaTime();
        if(RESULT_WAIT_TIME <= result_timer_) {
            if(is_win_) {
                Scene::Change(Scene::GetScene<PoittersPoint_Clear>());
            }
            else {
                Scene::Change(Scene::GetScene<PoittersPoint_GameOver>());
            }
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

    auto player = player_.lock();
    is_win_     = std::any_of(winners.begin(), winners.end(), [&](const PlayerPtr& w) { return w == player; });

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
    return result;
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
    if(font_debug_ != -1) {
        DeleteFontToHandle(font_debug_);
        font_debug_ = -1;
    }
    hud_.Exit();
    pause_popup_.Exit();
    Scene::SetGamePause(false);
}

bool PoittersPoint_Stage::updatePausePopup()
{
    // BackSpace で開く(決着がついた後は、結果の画面へ自動で進むので開かない)
    if(!pause_popup_.IsOpen()) {
        const bool can_pause = (game_state_ == GameState::Countdown || game_state_ == GameState::Playing);
        if(!can_pause || !Input::IsKeyDown(KEY_INPUT_BACK)) {
            return false;
        }
        pause_popup_.Open(u8"試合を中断しますか？", u8"キャラクター選択に戻ります", GetColor(240, 190, 60));
        Scene::SetGamePause(true);
    }

    switch(pause_popup_.Update(GetDeltaTime())) {
    case ConfirmPopup::Result::Yes:
        // 中断してキャラクターセレクトへ(一時停止はシーンの切り替えで解除される)
        game_state_ = GameState::Finished;
        Scene::Change(Scene::GetScene<PoittersPoint_CharacterSelect>());
        break;
    case ConfirmPopup::Result::No:
        // 試合に戻る
        Scene::SetGamePause(false);
        return false;
    default:
        break;
    }
    return true;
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

    // 枠ごとの入力のデバッグ表示(F11)
    if(show_input_debug_) {
        const auto& entries = PoittersPoint_CharacterSelect::GetLastEntries();
        bool        is_human[PlayerInput::SLOT_COUNT];
        for(int i = 0; i < PlayerInput::SLOT_COUNT; ++i) {
            is_human[i] = entries[i].is_human_;
        }
        PlayerInput::DrawDebug(font_debug_, is_human);
    }

    // 中断の案内(右上)と確認ポップアップ(一番手前)
    if(game_state_ == GameState::Countdown || game_state_ == GameState::Playing) {
        pause_popup_.DrawBackHint(u8"中断");
    }
    pause_popup_.Draw();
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

void PoittersPoint_Stage::createHuman(const float3& position, CharacterType type, int slot)
{
    human_count_++;
    const std::string label  = PoittersPoint_CharacterSelect::GetSlotLabel(slot, true);
    auto              player = Player::Spawn(type, "", position);
    // プレイヤー入力用のステートマシンをここで付与する(Player::Initでは付与しない)
    // @todo パッドで4人対戦にする時(ToDo A4)は、その枠のパッドで操作するようにする(今はどの人間もキーボード)
    player->AddComponent<ComponentPlayerState>();
    // HUD の並び・色(枠の番号)と頭上の表示名(1P〜4P)
    player->SetEntry(slot, label, true);
    // 勝敗判定のために操作プレイヤーを覚えておく(一番若い番号の人間)
    // @todo 人間が複数になったら、勝敗の判定と結果の画面を人間ごとにする(ToDo A4 / A11)
    if(player_.expired()) {
        player_ = player;
    }
}

void PoittersPoint_Stage::createCPU(const float3& position, CharacterType type, int slot)
{
    cpu_count_++;
    // 枠の番号が無い時(デバッグの CPU 追加)は、4人の後ろの番号を使う
    if(slot < 0) {
        slot = cpu_count_ + human_count_ - 1;
    }
    const std::string name          = PoittersPoint_CharacterSelect::GetSlotLabel(slot, false);
    auto              cpu_character = Player::Spawn(type, name, position);
    // HUD の並び・色(枠の番号)と頭上の表示名(CPU1〜)
    cpu_character->SetEntry(slot, name, false);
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
