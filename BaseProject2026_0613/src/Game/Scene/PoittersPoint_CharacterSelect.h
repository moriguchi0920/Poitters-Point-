#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_CharacterSelect.h
//! @brief  PoittersPoint のキャラクターセレクトシーン
//! @details 1P〜4P の4つの枠が横に並び、枠ごとに ↑↓ でキャラクターを切り替える。
//!          今は人間がキーボードの1人だけなので、2〜4 番目の枠は CPU(最初はランダム)。
//!          ←→ で枠を選ぶと CPU のキャラクターも変えられる。
//!          パッドで4人対戦にする時(ToDo A4)は、枠ごとにそのパッドの ↑↓ で選ぶ形にする。
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include <Game/System/PoittersPoint_CharacterData.h>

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

    //! @brief 最後に決定した、枠ごとのキャラクター(0 番目が 1P)
    //! @note  Stage の Init でここを読み、1P と CPU のキャラクターにする
    static const std::array<CharacterType, SLOT_COUNT>& GetLastSelection();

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
        SelectCharacter,     // キャラ選択中
        FocusDecideButton    // 決定ボタン選択中
    };

    //! 枠1つ分の状態
    struct Slot
    {
        int           chara_       = 0;        // 選んでいるキャラクター(CharacterType の番号)
        bool          is_human_    = false;    // 人間が操作する枠か(false なら CPU)
        float         change_time_ = 10.0f;    // キャラクターを切り替えてからの時間(切り替え演出用)
        int           change_dir_  = 0;        // 最後に切り替えた向き(-1:↑ / +1:↓)
        ObjectWeakPtr model_;                  // 枠の上に立たせるモデル
        std::string   model_path_;             // 今読み込んでいるモデルのパス
    };

    //! 操作案内に出すキー(画像は試合中の HUD と同じ data/Game/Image/Key/Key_<名前>.png)
    enum class GuideKey
    {
        W,
        A,
        S,
        D,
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
    void createSlotModel(int slot);             //!< 枠のキャラクターのモデルを作る(作り直す)
    void updateSlotModels();                    //!< モデルを枠の位置に合わせる・切り替え演出
    void playCursorSE();

    SelectState state_ = SelectState::SelectCharacter;    // 現在の状態

    std::array<Slot, SLOT_COUNT> slots_;
    int                          focus_slot_ = 0;    // ←→ で選んでいる枠

    int Background_image_ = -1;    //背景

    std::array<KeyImage, GUIDE_KEY_COUNT> guide_keys_;    // 操作案内のキーの画像

    int se_cursor_ = -1;    // キャラ選択SE
    int se_decide_ = -1;    // 決定SE

    int font_button_  = -1;    // 決定ボタンの文字
    int font_guide_   = -1;    // 操作案内の文字
    int font_slot_    = -1;    // 枠の上の 1P / CPU1 表示
    int font_name_    = -1;    // キャラクター名
    int font_tag_     = -1;    // 名前の下のタイプ表示(MAGIC など)
    int font_info_    = -1;    // 性能・特性の説明
    int font_special_ = -1;    // 必殺技の名前

    float time_ = 0.0f;    // 演出用の経過時間(秒)
};

}    // namespace PoittersPoint
