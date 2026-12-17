//----------------------------------------------------------------------------
//!	@file	ps_model.fx
//!	@brief	MV1モデルピクセルシェーダー
//----------------------------------------------------------------------------
#include "dxlib_ps.h"

// 頂点シェーダーの出力
struct VS_OUTPUT_MODEL
{
	float4	position_       : SV_Position;      //!< 座標       (スクリーン空間)
    float4  curr_position_  : CURR_POSITION;    //!< 現在の座標 (スクリーン空間)
	float3	world_position_ : WORLD_POSITION;   //!< ワールド座標
	float3	normal_         : NORMAL0;          //!< 法線
	float4	diffuse_        : COLOR0;           //!< Diffuseカラー
	float2	uv0_            : TEXCOORD0;        //!< テクスチャ座標
    float4  prev_position_  : PREV_POSITION;    //!< 1フレーム前の座標 (スクリーン空間) ※末尾に追加されているため注意
};

typedef	VS_OUTPUT_MODEL	PS_INPUT_MODEL;

//----------------------------------------------------------------------------
// ライティング(ステージの見た目)
//  ・太陽: 少し暖かい光を斜め上から。half-lambert で影側も真っ黒にしない
//  ・環境光: 上を向いた面は空の色、下を向いた面は地面の照り返しの色
//  ・縁の光(リム): カメラから見て輪郭になる所を少し明るくし、キャラクターを床から浮かせる
// 数値を変える時は下の定数を書き換える(シェーダーは起動時に読み込まれる)
//----------------------------------------------------------------------------
static const float3 SUN_DIR       = normalize(float3(-0.45, 0.80, -0.40));    // 光が来る方向(ワールド)
static const float3 SUN_COLOR     = float3(1.00, 0.90, 0.76);                   // 太陽の色
static const float  SUN_POWER     = 0.50;
static const float3 SKY_COLOR     = float3(0.62, 0.70, 0.86);                   // 空からの環境光
static const float3 GROUND_COLOR  = float3(0.42, 0.36, 0.30);                   // 地面からの照り返し
static const float  AMBIENT_POWER = 0.42;
static const float3 VIEW_DIR      = normalize(float3(0.0, 0.62, -0.78));        // ゲームのカメラのおおよその向き(カメラへ向かう方向)
static const float3 RIM_COLOR     = float3(1.00, 0.92, 0.80);
static const float  RIM_POWER     = 0.55;

float3 ApplyLighting(float3 albedo, float3 N)
{
    // 太陽(half-lambert を2乗して少し締める)
    float  ndl  = dot(N, SUN_DIR) * 0.5 + 0.5;
    float3 sun  = SUN_COLOR * (ndl * ndl) * SUN_POWER;

    // 空と地面の環境光
    float3 hemi = lerp(GROUND_COLOR, SKY_COLOR, N.y * 0.5 + 0.5) * AMBIENT_POWER;

    // 縁の光(上を向いた床には出さない)
    float  rim  = pow(saturate(1.0 - abs(dot(N, VIEW_DIR))), 3.0) * saturate(1.0 - N.y);

    return albedo * (sun + hemi) + RIM_COLOR * rim * RIM_POWER;
}

//----------------------------------------------------------------------------
// メイン関数
//----------------------------------------------------------------------------
PS_OUTPUT main(PS_INPUT_MODEL input)
{
	PS_OUTPUT	output;

	float2	uv = input.uv0_;
	// 法線(法線を持たないモデルは上向きとみなす。0 の長さを normalize すると色が壊れて真っ黒になるため)
	float3	N = (dot(input.normal_, input.normal_) > 1e-6) ? normalize(input.normal_) : float3(0, 1, 0);

	//------------------------------------------------------------
	// 法線マップ
	//------------------------------------------------------------
	float3 mapped = Normalmap(N, input.world_position_, uv);
	if(all(mapped == mapped)) {    // NaN(UV が無いモデルなど)の時は法線マップを使わない
		N = mapped;
	}

	//------------------------------------------------------------
	// テクスチャカラーを読み込み
	//------------------------------------------------------------
	float4	textureColor = DiffuseTexture.Sample(DiffuseSampler, uv);

    // アルファテスト
	if(textureColor.a < 0.5) discard;

	//これ元のやつ
	//output.color0_ = textureColor; // * input.diffuse_;
	
	//  丸太（テクスチャが無くて色情報を持っているモデル）だけを特定する判定 
	// 1. テクスチャが白（テクスチャなし）
	// 2. input.diffuse_ のアルファ（透明度）が 0 より大きい（色が設定されている）
    bool isNoTexture = (textureColor.r >= 0.99f && textureColor.g >= 0.99f && textureColor.b >= 0.99f);
    bool hasVertexColor = (input.diffuse_.a > 0.0f && (input.diffuse_.r > 0.0f || input.diffuse_.g > 0.0f || input.diffuse_.b > 0.0f));

    // 【丸太など】テクスチャが無くモデル自身の色がある時はその色、それ以外はテクスチャの色
    float4 baseColor = (isNoTexture && hasVertexColor) ? input.diffuse_ : textureColor;

    // 光を当てる(ApplyLighting)
    output.color0_ = float4(ApplyLighting(baseColor.rgb, N), baseColor.a);

	// 出力パラメータを返す
	return output;
}
