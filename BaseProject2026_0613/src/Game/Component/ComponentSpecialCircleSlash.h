#pragma once
//---------------------------------------------------------------------------
//! @file   ComponentSpecialCircleSlash.h
//! @brief  必殺技「円形の斬撃」(騎士の技。ToDo B2)
//! @details 光から剣を出し、その場で回転斬り。自分の周り(円形)にいる全員を斬って外側へ吹き飛ばす。
//!          流れ(全部で1.6秒。この間は無敵で、その場から動かない)
//!            1. 溜め     : 沈んで剣を掲げる。剣が光から形になり、周りから光が集まる。足元に技の範囲が浮かぶ
//!            2. 回転斬り : 腕を真横へ伸ばし、その場で2回転する。回り始めに当たり、外へ火花が散る。
//!                          剣の先が通った所に、細く鋭い光の弧(斬撃の残光)が3本描かれていく
//!            3. 戻り     : 剣を下へ払って止める。光の弧は少し残ってから、広がりながら細くなって消え、
//!                          弧に沿って光の粒がきらめく。剣も消える
//!          アニメーション: special_slash(tools/AnimMaker)。体全体の回転はここでモデルを Y 軸で回す
//!          エフェクト: TsubuNova の KnightCharge / KnightSlash / KnightHit(tools/TsubuNovaFx)
//!          ・物を持っている時は使えない(ComponentSpecial の既定)
//!          ・高く跳んでいる相手には当たらない(ジャンプでかわせる)
//!          ダメージは PoittersPoint::ApplyHit で当てるので、相手のパッシブ・無敵・必殺ゲージが効く
//!          数値は仮。GUI の「必殺技(円形の斬撃)」の欄で調整できる(調整は ToDo A10)
//---------------------------------------------------------------------------
#include <Game/Component/ComponentSpecial.h>
#include <Game/System/PoittersPoint_Sword.h>

#include <vector>

USING_PTR(ComponentSpecialCircleSlash);

class ComponentSpecialCircleSlash : public ComponentSpecial
{
public:
    BP_COMPONENT_DECL(ComponentSpecialCircleSlash, u8"必殺技(円形の斬撃)");

    void Init() override;
    void Update() override;
    void Draw() override;
    void GUI() override;

    void        UpdateModel(ComponentModel& model, const matrix& base_matrix) override;
    const char* GetAnimationName() const override { return "special_slash"; }

    //! @brief CPU は、斬撃が確実に届く距離(半径の 8割)に相手がいたら使う
    float GetAIRange() const override { return radius_ * 0.8f; }

    //! @brief 溜めの時間(秒)。この後に回り始めて斬る
    static constexpr float CHARGE_TIME = 0.6f;
    //! @brief 回転斬りの時間(秒)
    static constexpr float SPIN_TIME = 0.5f;
    //! @brief 回転斬りで回る回数
    static constexpr float SPIN_TURNS = 2.0f;
    //! @brief 回った後、剣が消えるまで動けない時間(秒)
    static constexpr float RECOVER_TIME = 0.5f;
    //! @brief 溜めで逆にひねる角度(度。アニメーションでも胴体をひねっている)
    static constexpr float WINDUP_ANGLE = -25.0f;

protected:
    float GetMotionDuration() const override { return CHARGE_TIME + SPIN_TIME + RECOVER_TIME; }
    bool  OnActivate() override;
    void  OnUpdateMotion(float time, float delta_time) override;
    void  OnCancel() override;

private:
    //! @brief 周りを斬る(回り始めに1回)
    void Strike();

    //! @brief 剣の現れ具合(0〜1)と光の強さ(0〜1)
    void CalcSwordLook(float& reveal, float& power) const;

    //! @brief 剣を持つ手から剣の向きを作る
    //! @return 手のボーンが無ければ false
    bool CalcSwordFrame(PoittersPoint::Sword::SwordFrame& frame) const;

    //! @brief 斬撃の残光(光の弧)を描く
    void DrawSlashArcs() const;

    //! @brief 剣の軌跡の点
    struct TrailPoint
    {
        float3 root;
        float3 tip;
        float  age;    //!< 残してからの時間(秒)
    };

    float  radius_       = 32.0f;                   //!< 斬撃の半径(スライムの爆発は 30)
    float  height_       = 18.0f;                   //!< 足元からこの高さまでに当たる(これより高く跳んでいればかわせる)
    float  damage_       = 30.0f;                   //!< ダメージ(岩 20・丸太 40)
    float  knockback_    = 150.0f;                  //!< 外側へ吹き飛ばす水平速度(投げ物は 120)
    float  knockback_up_ = 80.0f;                   //!< 浮かせる上向き速度(投げ物は 70)
    float  blade_length_ = 11.0f;                   //!< 剣の刃の長さ
    float  fx_scale_     = 0.11f;                   //!< TsubuNova のエフェクトの大きさ(cm → ゲームの長さ。技の範囲 290cm が半径 32 になる)
    float3 color_        = {1.0f, 0.78f, 0.35f};    //!< 光の色(金色)

    bool                    struck_ = false;                         //!< この技でもう斬ったか
    std::vector<TrailPoint> trail_;                                  //!< 剣の軌跡
    std::vector<float>      spin_angles_;                            //!< 回転斬りの間の剣の先の向き(ラジアン。回った分だけ増え続ける)
    float                   arc_height_     = 10.0f;                 //!< 光の弧の高さ(剣の先の高さの平均)
    float                   slash_time_     = -1.0f;                 //!< 斬ってからの時間(斬っていなければマイナス。光の弧に使う)
    float3                  strike_center_  = {0.0f, 0.0f, 0.0f};    //!< 斬った時の足元
    int                     last_hit_count_ = 0;                     //!< 最後に斬った時に当たった人数(GUI の確認用)

    //--------------------------------------------------------------------
    //! @name Cereal処理
    //--------------------------------------------------------------------
    //@{
    CEREAL_SAVELOAD(arc, ver) { arc(cereal::make_nvp("ComponentSpecial", cereal::base_class<ComponentSpecial>(this))); }
    //@}
};

CEREAL_CLASS_VERSION(ComponentSpecialCircleSlash, 1);
