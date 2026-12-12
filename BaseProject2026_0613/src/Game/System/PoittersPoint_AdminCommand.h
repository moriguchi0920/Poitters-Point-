#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_AdminCommand.h
//! @brief  管理者コマンド (展示中に不具合が起きた時に、スタッフが使う操作)
//! @details タイトルのオプション画面を開いている間だけ使える
//!          Ctrl + Shift + R : 初期化。タイトルを起動した時と同じ状態に戻す
//!
//!          コマンドを増やす時は Update() に条件を足す。
//!          来場者が偶然押さないように、必ず Ctrl + Shift と組み合わせること。
//---------------------------------------------------------------------------

namespace PoittersPoint::AdminCommand {

//! @brief キーを調べて、押されていたら実行する
//! @note  オプション画面を開いている間、毎フレーム呼ぶ
void Update();

}    // namespace PoittersPoint::AdminCommand
