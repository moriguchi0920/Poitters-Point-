#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_CharacterSelect.h
//! @brief  PoittersPoint のキャラクターセレクトシーン
//! @details 1P〜4P の4つの枠が横に並び、枠ごとに ↑↓ でキャラクターを切り替える。
//!          キャラクターの最後に「ランダム」があり、選ぶと READY にしても「？」のまま。
//!          START した時に本当のキャラクターが決まり、試合が始まって初めて分かる。
//!          キャラクターを決めた枠は「READY!」になり(キャラクターは変えられなくなる)、
//!          全部の枠が READY になると「START」ボタンが押せるようになる。
//!          今は人間がキーボードの1人だけなので、2〜4 番目の枠は CPU(最初はランダム)。
//!          CPU の枠も 1P が1つずつ決定する。決めてもカーソルは他の枠へ移らない(4人で遊ぶ時に、それぞれが自分の枠を決めるため)。
//!          デバッグ用に、1〜4 キーでその枠を操作でき、F7 で選んでいる枠を 人間 ⇔ CPU に切り替えられる(1P の枠は必ず人間)。
//!          ←→ で決めた枠に戻り、BackSpace で READY を取り消せば、またキャラクターを変えられる。
//!          パッドで4人対戦にする時(ToDo A4)は、枠ごとにそのパッドで選んで決定し、全員の READY を待つ形にする。
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include <Game/System/PoittersPoint_CharacterData.h>
#include <Game/System/PoittersPoint_ConfirmPopup.h>

#include <array>
#include <string>
#include <vector>

namespace PoittersPoint {

//! シーンクラス
class PoittersPoint_CharacterSelect : public Scene::Base
{
public:
    //publicでこの記述をクラスに入れておけばGUIでオブジェクト生成が可能になる
    BP_CLASS_DECL(PoittersPoint_CharacterSelect, u8"ポイッターズポイント キャラクターセレクトシーン");

    //! 枠の数(最大プレイ人数)
    static constexpr int SLOT_COUNT = 4;

    //! @brief 枠1つ分の、ステージに渡す決定内容
    struct SlotEntry
    {
        CharacterType type_     = CharacterType::Knight;    //!< 選んだキャラクター
        bool          is_human_ = false;                    //!< 人間が操作する枠か(false なら CPU)
        // @todo パッドで4人対戦にする時(ToDo A4)は、どのパッドで操作するかもここに入れる
    };

    //! @brief 最後に START した時の、枠ごとの決定内容(0 番目が 1P の枠)
    //! @note  Stage の Init でここを読み、人間の枠はプレイヤー、それ以外は CPU として作る。
    //!        キャラクターセレクトを通らずに Stage を開いた時は、1P が人間で全員が騎士
    static const std::array<SlotEntry, SLOT_COUNT>& GetLastEntries();

    //! @brief 枠の表示名(人間は 1P〜4P、CPU は CPU1〜CPU3。枠の番号で決まる)
    //! @note  キャラクターセレクトとステージ(HUD・頭上の表示)で同じ名前にするため、ここにまとめる
    static std::string GetSlotLabel(int slot, bool is_human);

    //! @brief 初期化
    //! @return 初期化済み
    bool Init() override;

    void Update() override;

    void Draw() override;

    void LateDraw() override;

    void Exit() override;

    void GUI() override;

private:
    enum class SelectState
    {
        SelectCharacter,     // キャラ選択中(枠ごとに決定して READY にする)
        FocusBackButton,     // キャラクター選択の途中で「戻る」ボタンを選んでいる(1P の枠で ← / CPU3 の枠で → を押した時)
        FocusDecideButton    // 全員 READY になり、下のボタン(戻る / START)を選んでいる
    };

    //! 下のボタン
    enum class BottomButton
    {
        Back,      // 戻る(タイトルに戻るかの確認を開く)
        Decide,    // START(全員 READY の時だけ押せる。ゲーム開始)
    };

    //! 枠1つ分の状態
    struct Slot
    {
        int           chara_       = 0;        // 選んでいるキャラクター(CharacterType の番号。CharacterType::Count の時はランダム)
        bool          is_human_    = false;    // 人間が操作する枠か(false なら CPU)
        float         change_time_ = 10.0f;    // キャラクターを切り替えてからの時間(切り替え演出用)
        int           change_dir_  = 0;        // 最後に切り替えた向き(-1:↑ / +1:↓)
        bool          ready_       = false;    // キャラクターを決定したか(READY!)
        float         ready_time_  = 10.0f;    // READY にした / 取り消してからの時間(演出用)
        ObjectWeakPtr model_;                  // 枠の上に立たせるモデル
        std::string   model_path_;             // 今読み込んでいるモデルのパス
    };

    //! 操作案内に出すキー(矢印キーと Space。画像は data/Game/Image/Key/Key_<名前>.png)
    enum class GuideKey
    {
        Up,
        Left,
        Down,
        Right,
        Space,
    };
    static constexpr int GUIDE_KEY_COUNT = 5;

    //! キーの画像(通常 / 押した形)
    struct KeyImage
    {
        int up_   = -1;
        int down_ = -1;
    };

    void drawGuide();                           //!< 枠の上の操作案内
    bool isGuideKeyHeld(GuideKey key) const;    //!< そのキー(または同じ働きの矢印キー)を押しているか

    void changeCharacter(int slot, int dir);    //!< 枠のキャラクターを ↑(-1) / ↓(+1) に切り替える
    void setReady(int slot, bool ready);        //!< 枠を READY にする / 取り消す(演出と音も出す)
    int  readyCount() const;                    //!< READY の枠の数
    bool isAllReady() const { return readyCount() == SLOT_COUNT; }
    void drawReadyStamp(int slot) const;    //!< READY の枠に押すスタンプと、決めた瞬間の光
    void drawAllReadyBanner() const;        //!< 全員 READY になった時に画面を横切る帯
    void createSlotModel(int slot);         //!< 枠のキャラクターのモデルを作る(作り直す)
    void updateSlotModels();                //!< モデルを枠の位置に合わせる・切り替え演出
    void playCursorSE();

    SelectState state_ = SelectState::SelectCharacter;    // 現在の状態

    std::array<Slot, SLOT_COUNT> slots_;
    int                          focus_slot_   = 0;                       // ←→ で選んでいる枠
    BottomButton                 focus_button_ = BottomButton::Decide;    // 下のボタンのどちらを選んでいるか

    ConfirmPopup back_popup_;    // タイトルに戻るかの確認(BackSpace か「戻る」ボタンで開く)

    void openBackPopup();                                                                                          //!< タイトルに戻るかの確認を開く
    void drawBottomButton(float x, float y, float w, float h, const char* text, bool focused, bool back, bool enabled) const;    //!< 下のボタンを1つ描く

    int Background_image_ = -1;    //背景

    std::array<KeyImage, GUIDE_KEY_COUNT> guide_keys_;    // 操作案内のキーの画像

    int se_cursor_ = -1;    // キャラ選択SE
    int se_decide_ = -1;    // 決定SE

    int font_button_   = -1;    // 決定ボタンの文字
    int font_guide_    = -1;    // 操作案内の文字
    int font_slot_     = -1;    // 枠の上の 1P / CPU1 表示
    int font_name_     = -1;    // キャラクター名
    int font_tag_      = -1;    // 名前の下のタイプ表示(MAGIC など)
    int font_info_     = -1;    // 性能・特性の説明
    int font_special_  = -1;    // 必殺技の名前
    int font_stamp_    = -1;    // READY! のスタンプ
    int font_banner_   = -1;    // ALL READY! の帯
    int font_random_   = -1;    // ランダムの枠の真ん中の大きな「？」
    int font_random_s_ = -1;    // ランダムの枠で昇っていく小さな「？」

    float time_           = 0.0f;     // 演出用の経過時間(秒)
    float all_ready_time_ = 10.0f;    // 全員 READY になってからの時間(帯の演出用)
};

}    // namespace PoittersPoint
