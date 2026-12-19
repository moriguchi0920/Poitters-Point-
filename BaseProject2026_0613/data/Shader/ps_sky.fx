//----------------------------------------------------------------------------
//!	@file	ps_sky.fx
//!	@brief	空のモデル用ピクセルシェーダー(光を当てず、テクスチャの色をそのまま出す)
//----------------------------------------------------------------------------
#include "dxlib_ps.h"

// 頂点シェーダーの出力(ps_model.fx と同じ並び)
struct VS_OUTPUT_MODEL
{
	float4	position_       : SV_Position;
	float4	curr_position_  : CURR_POSITION;
	float3	world_position_ : WORLD_POSITION;
	float3	normal_         : NORMAL0;
	float4	diffuse_        : COLOR0;
	float2	uv0_            : TEXCOORD0;
	float4	prev_position_  : PREV_POSITION;
};

// 空の明るさ(1.0 で元のテクスチャのまま)
static const float SKY_BRIGHTNESS = 0.95;

PS_OUTPUT main(VS_OUTPUT_MODEL input)
{
	PS_OUTPUT output;
	float4 color   = DiffuseTexture.Sample(DiffuseSampler, input.uv0_);
	output.color0_ = float4(color.rgb * SKY_BRIGHTNESS, 1.0);
	return output;
}
