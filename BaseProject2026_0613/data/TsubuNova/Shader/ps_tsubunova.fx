// make_kit.mjs が eval/ から作る(手で書き換えない)。BOM なしで保存すること
// TsubuNova/Particle の frag(Unity の TsubuNovaParticle.shader)を DxLib(D3D11)用に写したもの
//   style >= 62 … 焼き込んだ体積(fxSlice)
//   style >= 8  … 面(fxSurface)。8〜9(horizon の層)は周りで後ろの景色を歪める(Unity の GrabPass)
//   それ以外    … 粒(fxSprite)
// 生成した光の式に「初期化していないかもしれない変数」の警告(X4000)がある。警告でもメッセージボックスを出すエンジン(BaseProject)があるので止める
#pragma warning(disable : 4000)
#include "TsubuNovaOptics.cginc"
#include "tsubunova_slice.h"
#include "TsubuNovaSprite.cginc"

// t0 は 1 つを使い分ける(DxLib はステージ 1 以上が届かないため。TsubuNovaDx::DrawQuads が四角の続きごとに付け替える)
//   style >= 62 の四角 … 焼き込んだ体積(N×N² の RGBA。TsubuNovaDx::VolumeCache が毎フレーム書く)
//   style 8〜9 の四角 … エフェクトを描く前の画面の写し(TsubuNovaDx::SceneGrab。描画先と同じ大きさ)。付いていなければ歪みは出さない
Texture2D<float4> TsubuNovaTexture : register(t0);

struct PS_IN
{
    float4 pos  : SV_Position;
    float2 uv   : TEXCOORD0;
    float2 info : TEXCOORD1;
    float4 tint : COLOR0;
    float  slope: TEXCOORD2;
};

// Unity の frag の GrabPass の所と同じ。offset.y の向きは D3D(画面の上が v=0)に合わせる(UNITY_UV_STARTS_AT_TOP と同じ)
float4 TnLens(float4 f, float2 uv, float2 screen)
{
    uint w, h;
    TsubuNovaTexture.GetDimensions(w, h);
    if(w == 0) return f;    // 画面の写しが付いていない
    float d = length(uv);
    float k = (1. - smoothstep(.33, 1., d)) * smoothstep(.20, .26, d);
    if(k <= 0.) return f;
    float2 offset = -uv * .056 * k / max(.25, d);
    offset.y = -offset.y;
    float3 scene = TnBilinear(TsubuNovaTexture, screen / float2(w, h) + offset).rgb;
    f.rgb += scene * k * (1. - f.a);
    f.a   += k * (1. - f.a);
    return f;
}

float4 main(PS_IN i) : SV_Target0
{
#ifdef TN_DEBUG
    if(i.info.y >= 62.) return float4(0, 0.05, 0.3, 0.3);
    return float4(0.3, 0.05, 0, 0.3);
#endif
    if(i.info.y >= 62.) return fxSlice(float3(i.uv, i.info.x), i.tint.rgb, (i.info.y - 62.) * (30. / .875), TsubuNovaTexture);
    if(i.info.y >= 8.) {
        float4 f = fxSurface(i.uv.x, i.uv.y, i.info.y, i.info.x, i.tint.r, i.tint.g, i.tint.b, i.slope);
        if(i.info.y < 9.) f = TnLens(f, i.uv, i.pos.xy);
        return f;
    }
    return fxSprite(i.uv, i.info, i.tint.rgb);
}
