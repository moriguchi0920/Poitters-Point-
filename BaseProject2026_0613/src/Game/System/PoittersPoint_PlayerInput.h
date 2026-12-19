#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_PlayerInput.h
//! @brief  枠(1P〜4P)ごとの操作の入力
//! @details キャラクターは自分の枠の入力だけを読む(人間が何人いても、別々に動く)。
//!          枠ごとの入力元は決まっている(パッドの割り当ての画面ができるまでの仮。ToDo A4)。
//!
//!          | 枠 | 入力元                         |
//!          |----|--------------------------------|
//!          | 1P | キーボード左側 + パッド1       |
//!          | 2P | キーボード右側 + パッド2       |
//!          | 3P | パッド3                        |
//!          | 4P | パッド4                        |
//!
//!          キーボード左側: W A S D 移動 / Space ジャンプ / E 持つ・投げる
//!          キーボード右側: ↑ ← ↓ → 移動 / 右Shift ジャンプ / Enter 持つ・投げる
//!          パッド        : 左スティック・十字キー 移動 / A ジャンプ / B・X 持つ・投げる
//!
//!          パッドが無くても、キーボードの左右を2人で使えば 1P と 2P を別々に動かして確かめられる。
//!          パッドはゲームを起動した時につながっているものだけ使える(途中でつないでも認識しない)。
//---------------------------------------------------------------------------
#include <System/Scene.h>

namespace PoittersPoint {
namespace PlayerInput {

constexpr int SLOT_COUNT = 4;    //!< 枠の数

//! @brief 1フレーム分の入力を読み取る(ステージの Update で毎フレーム1回呼ぶ)
void Update();

//! @brief 移動の向き(ワールドの向き。長さは 0 か 1)
//! @note  キーボードの上(W / ↑)が奥(-Z)、右(D / →)が -X(今までの歩きの向きと同じ)
float3 GetMoveDir(int slot);

//! @brief ジャンプを押した瞬間か
bool IsJumpDown(int slot);

//! @brief 持つ・投げるを押した瞬間か
bool IsActionDown(int slot);

//! @brief そのキャラクターの枠の番号(枠の入力を読むキャラクターでなければ -1)
//! @note  -1 の時は、今までどおりコンポーネントに設定したキーで動かす
int GetSlotOf(const Object* owner);

//! @brief 画面にデバッグ表示を出す(枠ごとの入力元と、今押している入力)
//! @param font     文字のフォント(UTF-8 の文字列を受け取る設定のもの)
//! @param is_human 枠ごとに人間か(人間の枠だけを出す)
void DrawDebug(int font, const bool (&is_human)[SLOT_COUNT]);

//! @brief 枠の入力元の説明("キーボード左 / パッド1" など)
const char* GetDeviceText(int slot);

}    // namespace PlayerInput
}    // namespace PoittersPoint
