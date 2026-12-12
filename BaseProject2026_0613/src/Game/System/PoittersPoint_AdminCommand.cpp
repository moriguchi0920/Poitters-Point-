//---------------------------------------------------------------------------
//! @file   PoittersPoint_AdminCommand.cpp
//! @brief  管理者コマンド (展示中に不具合が起きた時に、スタッフが使う操作)
//---------------------------------------------------------------------------
#include "PoittersPoint_AdminCommand.h"

#include "Game/Scene/PoittersPoint_Title.h"

#include <System/Debug/DebugCamera.h>

namespace PoittersPoint::AdminCommand {

namespace {

//! @brief Ctrl + Shift を押しながら、指定のキーを押した瞬間か
bool IsCommandDown(int key)
{
    const bool ctrl  = Input::IsKey(KEY_INPUT_LCONTROL) || Input::IsKey(KEY_INPUT_RCONTROL);
    const bool shift = Input::IsKey(KEY_INPUT_LSHIFT) || Input::IsKey(KEY_INPUT_RSHIFT);
    return ctrl && shift && Input::IsKeyDown(key);
}

//! @brief 初期化 : タイトルを起動した時と同じ状態に戻す
//! @note  オプション(ボリューム・明るさ)は会場に合わせた設定なので変えない
void ResetGame()
{
    DebugCamera::Use(false);

    // 今のタイトルを捨ててから取得すると、新しいタイトルが作られる
    Scene::ReleaseScene(Scene::GetScene<PoittersPoint_Title>());
    Scene::Change(Scene::GetScene<PoittersPoint_Title>());
}

}    // namespace

void Update()
{
    if(IsCommandDown(KEY_INPUT_R))
        ResetGame();
}

}    // namespace PoittersPoint::AdminCommand
