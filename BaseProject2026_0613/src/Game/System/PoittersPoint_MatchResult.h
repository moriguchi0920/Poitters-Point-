#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_MatchResult.h
//! @brief  試合の結果
//! @details ステージ(勝敗の判定)・HUD(決着の演出)・ゲームセット画面(ToDo A11)で使う。
//!          シーンが変わるとキャラクターのオブジェクトは消えるので、表示に必要な値をコピーして持つ
//---------------------------------------------------------------------------
#include "Game/System/PoittersPoint_CharacterData.h"

#include <string>
#include <vector>

namespace PoittersPoint {

//! @brief 試合の結果(勝者の一覧)
struct MatchResult
{
    //! @brief 決着の理由
    enum class Reason
    {
        LastOne,    //!< 生存者が1人になった(最後の数人が同時に倒れた場合も含む)
        TimeUp,     //!< 時間切れ(残り体力が一番多い人の勝ち)
    };

    //! @brief 勝者1人分の情報
    struct Winner
    {
        std::string   label_;                               //!< 表示名("1P" / "CPU1" など)
        int           slot_     = -1;                       //!< 参加枠の番号(HUD の枠・色)
        CharacterType type_     = CharacterType::Knight;    //!< キャラクターの種類
        bool          is_human_ = false;                    //!< 人間が操作していたか
    };

    //! @brief 参加したキャラクター1人分の結果(ゲームセット画面のレーン1列ぶん)
    struct Participant
    {
        std::string   label_;                               //!< 表示名("1P" / "CPU1" など)
        int           slot_     = -1;                       //!< 参加枠の番号(HUD の枠・色)
        CharacterType type_     = CharacterType::Knight;    //!< キャラクターの種類
        bool          is_human_ = false;                    //!< 人間が操作していたか
        int           rank_     = 0;                        //!< 順位(1が1位。同列1位は同じ順位で、その次の順位は人数ぶん飛ぶ)
        float         survive_  = 0.0f;                     //!< 倒れる(または決着する)まで戦えていた時間(秒)
    };

    Reason                   reason_ = Reason::LastOne;    //!< 決着の理由
    std::vector<Winner>      winners_;                     //!< 勝者。同列1位なら複数人(仕様 Q1)
    std::vector<Participant> participants_;                //!< 参加した全キャラクター(順位順。同列1位は並んで同じ順位)

    //! @brief 指定の枠のキャラクターが勝者に入っているか
    bool IsWinner(int slot) const
    {
        for(auto& winner : winners_) {
            if(winner.slot_ == slot) {
                return true;
            }
        }
        return false;
    }
};

}    // namespace PoittersPoint
