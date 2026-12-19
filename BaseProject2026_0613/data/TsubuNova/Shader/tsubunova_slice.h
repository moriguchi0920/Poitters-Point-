// make_kit.mjs が eval/ から作る(手で書き換えない)。BOM なしで保存すること
// 上流の TsubuNovaSlice.cginc(Unity 用、sampler2D / tex2Dlod)を D3D11 でそのまま include するための読み替え
// テクスチャは DxLib の SetUseTextureToShader で付ける。DxLib のサンプラーの状態(線形・ニアレスト、ラップ)に
// 左右されないよう、Load で 4 点を取って自前で線形補間・端の切り詰めをする(Unity の Bilinear + Clamp と同じ)
// 前提: 先に TsubuNovaOptics.cginc(fxNoise)を include しておく

float4 TnBilinear(Texture2D<float4> t, float2 uv)
{
    uint w, h;
    t.GetDimensions(w, h);
    float2 p  = uv * float2(w, h) - 0.5;
    float2 fl = floor(p);
    float2 f  = p - fl;
    int2   mx = int2(w, h) - 1;
    int2   i0 = clamp(int2(fl), 0, mx);
    int2   i1 = clamp(int2(fl) + 1, 0, mx);
    float4 a  = t.Load(int3(i0.x, i0.y, 0));
    float4 b  = t.Load(int3(i1.x, i0.y, 0));
    float4 c  = t.Load(int3(i0.x, i1.y, 0));
    float4 d  = t.Load(int3(i1.x, i1.y, 0));
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

#define sampler2D Texture2D<float4>
#define tex2Dlod(t, c) TnBilinear(t, (c).xy)
#include "TsubuNovaSlice.cginc"
#undef tex2Dlod
#undef sampler2D
