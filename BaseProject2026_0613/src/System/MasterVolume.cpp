//---------------------------------------------------------------------------
//! @file   MasterVolume.cpp
//! @brief  ゲーム全体の音量
//---------------------------------------------------------------------------
#include "MasterVolume.h"

#include <objbase.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>

namespace {

//! COMの初期化と終了をセットで行う
struct ComScope
{
    HRESULT hr_ = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    ~ComScope()
    {
        // 別の方式で初期化済み(RPC_E_CHANGED_MODE)の場合は終了を呼んではいけない
        if(SUCCEEDED(hr_))
            CoUninitialize();
    }
};

}    // namespace

//---------------------------------------------------------------------------
//! ゲーム全体の音量を設定します
//---------------------------------------------------------------------------
bool SetMasterVolume(f32 volume)
{
    using Microsoft::WRL::ComPtr;

    ComScope com;    // ComPtrより先に宣言して、最後に終了させる

    // 音を出す機器(既定のデバイス)を取得
    ComPtr<IMMDeviceEnumerator> enumerator;
    if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator))))
        return false;

    ComPtr<IMMDevice> device;
    if(FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device)))
        return false;

    ComPtr<IAudioSessionManager> session_manager;
    if(FAILED(device->Activate(__uuidof(IAudioSessionManager), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(session_manager.GetAddressOf()))))
        return false;

    // このゲームの音量を変更
    ComPtr<ISimpleAudioVolume> audio_volume;
    if(FAILED(session_manager->GetSimpleAudioVolume(nullptr, FALSE, &audio_volume)))
        return false;

    return SUCCEEDED(audio_volume->SetMasterVolume(std::clamp(volume, 0.0f, 1.0f), nullptr));
}
