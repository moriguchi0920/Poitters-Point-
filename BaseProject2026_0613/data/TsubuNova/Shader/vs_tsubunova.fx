// make_kit.mjs が eval/ から作る(手で書き換えない)。BOM なしで保存すること
// TsubuNova の Unity 用シェーダー(TsubuNovaParticle.shader)を DxLib(D3D11)へ写したもの
// 頂点の詰め方: POSITION0 = 位置, NORMAL0 = 色(rgb), POSITION1 = (energy, style, slope, 0), TEXCOORD0 = uv
#include "../../Shader/dxlib_vs.h"

struct VS_OUT
{
    float4 pos  : SV_Position;
    float2 uv   : TEXCOORD0;
    float2 info : TEXCOORD1;
    float4 tint : COLOR0;
    float  slope: TEXCOORD2;
};

VS_OUT main(VS_INPUT_3D v)
{
    VS_OUT o;
    float3 wp = mul(DxLib_Base.WorldMatrix, float4(v.position_, 1.0));
    float3 vp = mul(DxLib_Base.ViewMatrix, float4(wp, 1.0));
    o.pos   = mul(DxLib_Base.ProjectionMatrix, float4(vp, 1.0));
    o.uv    = v.uv0_;
    o.info  = v.position1_.xy;
    o.slope = v.position1_.z;
    o.tint  = float4(v.normal_, 1.0);
    return o;
}
