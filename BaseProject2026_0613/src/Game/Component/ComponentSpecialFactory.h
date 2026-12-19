#pragma once
//---------------------------------------------------------------------------
//! @file   ComponentSpecialFactory.h
//! @brief  必殺技の種類(SpecialType)から、技のコンポーネントを付ける
//! @details 技はキャラクターの種類と切り離してある。キャラセレクトで技を選ぶ時は、
//!          Player::SetSpecialType(選んだ技) を呼ぶだけでよい(中でここを使う)
//!          新しい技を作ったら、ComponentSpecialFactory.cpp の AttachSpecial に1行足す
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include <Game/Component/ComponentSpecial.h>
#include <Game/System/PoittersPoint_CharacterData.h>

namespace PoittersPoint {

//! @brief 技のコンポーネントを付け替える(付いていた技は外す)
//! @return 付けた技。None やまだ作っていない技なら何も付けず nullptr
ComponentSpecialPtr AttachSpecial(Object& owner, SpecialType type);

//! @brief もう作ってあって、選べる技か(キャラセレクトの一覧に使う)
bool IsSpecialAvailable(SpecialType type);

}    // namespace PoittersPoint
