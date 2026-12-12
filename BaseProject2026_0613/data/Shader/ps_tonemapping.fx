//----------------------------------------------------------------------------
//!	@file	ps_tonemapping.fx
//!	@brief	HDRトーンマッピング
//----------------------------------------------------------------------------
#include "dxlib_ps.h"

// DxLibでは定数バッファはb4以降が自由に利用できる
cbuffer TonemappingParameter : register(b4)
{
	float	scale_;		//!< 色に掛ける倍率 (暗くする時に使う)
	float	gamma_;		//!< 色の累乗 (明るくする時に使う。小さいほど明るい)
	float2	padding_;
};

float3 ACESFilm(float3 x)
{
	float a = 2.51f;
	float b = 0.03f;
	float c = 2.43f;
	float d = 0.59f;
	float e = 0.14f;
	return saturate((x * (a * x + b)) / (x * (c * x + d) + e));
}

//----------------------------------------------------------------------------
// メイン関数
//----------------------------------------------------------------------------
PS_OUTPUT main(PS_INPUT input)
{
	PS_OUTPUT	output;

	// テクスチャカラーの読み込み
	float4	color = DiffuseTexture.Sample(DiffuseSampler, input.uv0_);

	// トーンマッピング適用
//	color.rgb = ACESFilm(color.rgb);

	// sRGBへ変換
//	color.rgb = pow(color.rgb, 1.0 / 2.2);

	// 画面の明るさ (標準の時は元の色のまま)
	color.rgb = pow(max(color.rgb, 0.0), gamma_) * scale_;

	output.color0_ = color;

	// 出力パラメータを返す
	return output;
}
