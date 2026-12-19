#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_Slime.h
//! @brief  PoittersPoint_Slime (投げ物：スライム)
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include <System/Object.h>
#include <Game/Object/PoittersPoint_ItemSize.h>

namespace PoittersPoint {

class Slime;
USING_PTR(Slime);

class Slime : public Object
{
public:
    BP_OBJECT_DECL(Slime, u8"スライム");

    //! @brief 大きさを指定してスライムを作成する
    //! @details 大きさは Init でモデルと物理ボディを作る時に使うため、Init より前に渡してから初期化する
    //!          (Scene::Object::Create<Slime>() で作ると「小」になる)
    static SlimePtr Spawn(ItemSize size);

    //! @brief 大きさ
    ItemSize GetSize() const { return size_; }

    //! @brief 初期化
    bool Init() override;

    //! @brief 更新(爆発要求の処理)
    void Update() override;

    //! @brief GUI
    void GUI() override;

private:
    //! @brief 爆発処理
    void Explode();

    ItemSize size_ = ItemSize::Small;    //!< 大きさ(Spawn で決める)

    bool explode_requested_ = false;    //!< 投げられて何かに当たった(次の Update で爆発する)

    float radius_  = 5.0f;      //!< 物理形状の半径(モデルの大きさから自動計算。取得できない時の既定値)
    float density_ = 300.0f;    //!< 密度(軽い)

    // 爆発の性能は大きさごとの表(PoittersPoint_Slime.cpp)から Init で入れる
    float explosion_radius_ = 0.0f;    //!< 爆発範囲(広すぎると投げた本人も含めて全員が倒れる)
    float explosion_damage_ = 0.0f;    //!< 爆発ダメージ
    float explosion_power_  = 0.0f;    //!< 爆風で吹き飛ばす強さ
    float effect_scale_     = 1.0f;    //!< 爆発エフェクトの大きさの倍率
};

}    // namespace PoittersPoint

CEREAL_REGISTER_TYPE(PoittersPoint::Slime);
CEREAL_REGISTER_POLYMORPHIC_RELATION(Object, PoittersPoint::Slime);
