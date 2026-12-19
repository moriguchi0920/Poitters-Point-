#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_Stage.h
//! @brief  PoittersPointのステージシーンのヘッダ
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include "Game/System/PoittersPoint_Timer.h"
#include "Game/System/PoittersPoint_CharacterData.h"
#include "Game/System/PoittersPoint_HUD.h"
#include "Game/System/PoittersPoint_ConfirmPopup.h"
#include "Game/System/PoittersPoint_MatchResult.h"

#include <string>
#include <vector>

namespace PoittersPoint {
class Ground;
USING_PTR(Player);

//-----------------------------------------------------------------------
// BPでは
// Sceneクラスを作成する必要がある( Scene::Baseから継承する )
// ●何も表示しないシーン( Tutorial_01 )を作成しています
//
// Game.ini を以下の設定にすると初期で実行されます
// ; シーン
// [Scene]
// ; 初期に読み込むシーン
// Start = Tutorial_01
//-----------------------------------------------------------------------
// ここから
// ↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓
//! シーンクラス
class PoittersPoint_Stage : public Scene::Base
{
    static constexpr int MAX_ENEMIES = 5;

public:
    //publicでこの記述をクラスに入れておけばGUIでオブジェクト生成が可能になる
    BP_CLASS_DECL(PoittersPoint_Stage, u8"(stage)ポイッターズポイント ステージシーン");

    //! @brief 初期化
    //! @return 初期化済み
    bool Init() override;

    //! @brief 更新
    void Update() override;

    //! @brief 終了(HUD の画像・フォントを解放する)
    void Exit() override;

    //! @brief 描画(UI)
    //! 残り時間・HUD(体力の枠・頭上の表示・操作の案内)・勝敗の表示
    void LateDraw() override;

    //! @brief GUI表示
    void GUI() override;

    void AddDeadEnemy();

    //! @brief 最後に終わった試合の結果を取得する(ゲームセット画面用)
    static const MatchResult& GetLastResult() { return last_result_; }

private:
    void createEnemy();

    //! @brief ステージ外へ落ちた物・キャラクターを中央へ戻す
    void RespawnFallenObjects();

    std::weak_ptr<Ground> ground_;    //!< ステージ(範囲・地面の高さの取得用)

    //! @brief 人間が操作するキャラクターを生成する
    //! @param position 出現位置
    //! @param type     キャラクターの種類
    //! @param slot     枠の番号(0〜3。HUD の並び・色と、1P〜4P の表示に使う)
    void createHuman(const float3& position, CharacterType type, int slot);

    //! @brief CPUキャラクターを生成する
    //! @param position 出現位置
    //! @param type     キャラクターの種類
    //! @param slot     枠の番号(HUD の並び・色と CPU1〜 の表示に使う)。-1 なら4人の後ろの番号(デバッグの CPU 追加用)
    void createCPU(const float3& position, CharacterType type = CharacterType::Knight, int slot = -1);

    //! @brief (デバッグ用)CPUを1体倒す(HPを0にして脱落させる)
    void defeatCPU();

    //! @brief (デバッグ用)操作プレイヤーを倒す
    void defeatPlayer();

    //! @brief 勝敗の判定(試合中に毎フレーム呼ぶ)
    void updateJudge();

    //! @brief まだ戦えるキャラクター(脱落しておらず、HPが残っている)の一覧を取得する
    //! @details HPが0になってから脱落処理が始まるまで少し待つため、IsAlive だけでなくHPも見る
    static std::vector<PlayerPtr> getStandingCharacters();

    //! @brief 生存しているキャラクターの数を数える
    int countAlive() const;

    //! @brief 勝者の一覧から試合結果を作る
    MatchResult makeResult(MatchResult::Reason reason, const std::vector<PlayerPtr>& winners) const;

    //! @brief 勝敗表示などに使うキャラクターの表示名("1P" / "CPU1" など)
    std::string getCharacterLabel(const PlayerPtr& character) const;

    int cpu_count_   = 0;    //!< これまでに生成したCPUの数(デバッグで追加した CPU の枠の番号に使う)
    int human_count_ = 0;    //!< 生成した人間のキャラクターの数

    bool show_input_debug_ = false;    //!< 枠ごとの入力のデバッグ表示を出すか(F11。人間が2人以上の時は最初から出す)
    int  font_debug_       = -1;       //!< デバッグ表示の文字

    HUD hud_;    //!< 試合中の画面表示(体力の枠・頭上の 1P / CPU 表示・操作の案内)

    //! 試合を中断してキャラクターセレクトに戻るかの確認(BackSpace で開く。開いている間は試合を一時停止する)
    ConfirmPopup pause_popup_;

    //! @brief 中断の確認を進める
    //! @return 確認を開いている間は true(その間、試合は進めない)
    bool updatePausePopup();

    //---------------------------------------------------------------
    // 試合の進行
    //  Playing(試合中) → Result(勝敗表示) → Finished(Clear / GameOver シーンへ切り替え済み)
    //---------------------------------------------------------------
    enum class GameState
    {
        Countdown,    //!< 開始前のカウントダウン(3, 2, 1, GO!)。キャラクターは動けない
        Playing,      //!< 試合中
        Result,       //!< 勝敗が決まり、結果を表示中
        Finished,     //!< シーン切り替えを要求済み
    };
    GameState game_state_   = GameState::Playing;
    bool      is_win_       = false;    //!< 操作プレイヤーが勝者に入っているか(Clear / GameOver の切り替え用。A11 で1つの画面にまとめる)
    float     result_timer_ = 0.0f;     //!< 結果表示を始めてからの時間(秒)
    float     countdown_    = 0.0f;     //!< 開始までの残り時間(秒)
    float     play_time_    = 0.0f;     //!< 試合が始まってからの時間(秒。HUD の「GO!」表示に使う)

    //! @brief キャラクターを動けなくする / 動けるようにする(開始前のカウントダウン用)
    //! @details ステートマシンとステートを止める。カウントダウン中にステートが追加されることもあるため毎フレーム呼ぶ
    static void setCharactersLocked(bool locked);

    //! 前のフレームでまだ戦えたキャラクター
    //! 最後の数人が同じフレームに倒れた時(爆発など)、この全員を同列1位にするために覚えておく
    std::vector<ObjectWeakPtr> last_standing_;

    inline static MatchResult last_result_;    //!< 最後に終わった試合の結果(シーンをまたいで残す)

    static constexpr float RESULT_WAIT_TIME = 4.0f;      //!< 結果表示からシーン遷移までの時間(秒。決着の演出を見せる)
    static constexpr float COUNTDOWN_TIME   = 3.0f;      //!< 開始前のカウントダウンの時間(秒)
    static constexpr float MATCH_TIME       = 120.0f;    //!< 制限時間(秒)

    PoittersPoint_Timer timer_;     //!< 制限時間タイマー
    ObjectWeakPtr       player_;    //!< 操作プレイヤー

    int enemy_dead_count = 0;

    // GUIで表示している(int)
    int counter = 0;

    // テスト用変数
    int counter2 = 1000;
    int counter3 = 2000;
};
// ↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑
// ここまでがシーンクラス
//-----------------------------------------------------------------------

//-----------------------------------------------------------------------
// 問題1
// Tutorial_01は、.h/.cppに分けることができない。
// .h/.cppに分けることができるように記述してみましょう
// 「Tutorial_01B」をこの下に作成してください
//-----------------------------------------------------------------------
// ここから
// ↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓↓

// ↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑↑
// ここまでに記述すること
//-----------------------------------------------------------------------

}    // namespace PoittersPoint

//! @mainpage チュートリアル
//!
//! @ref tutorial01
//!

//! @subpage tutorial01 チュートリアル01
//!
//! class を ヘッダと実行メソッドに分けて書きましょう
//!
//! ヘッダ部分は以下のようになります
//!
//! @code
//!	class Tutorial_01 : public Scene::Base
//!	{
//!	public:
//!		BP_CLASS_DECL(Tutorial_01, u8"(1)Tutorial カラのシーン");
//!
//!		//! @brief 初期化
//!		//! @return 初期化済み
//!		bool Init() override;
//!
//!		//! @brief 更新
//!		void Update() override;
//!
//!		//! @brief GUI表示
//!		void GUI() override;
//!
//!	private:
//!		// GUIで表示している(int)
//!		int counter = 0;
//!	};
//! @endcode
