#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_Rock.h
//! @brief  PoittersPoint_Rock
//---------------------------------------------------------------------------
#include <System/Scene.h>
#include <Game/Object/PoittersPoint_ItemSize.h>

namespace PoittersPoint {
// namespace PoittersPoint

USING_PTR(Rock);
class Rock : public Object
{
public:
    BP_OBJECT_DECL(Rock, "PoittersPoint::Rock");

    //! @brief 大きさを指定して岩を作成する
    //! @details 大きさは Init でモデルと物理ボディを作る時に使うため、Init より前に渡してから初期化する
    //!          (Scene::Object::Create<Rock>() で作ると「小」になる)
    static RockPtr Spawn(ItemSize size);

    //! @brief 大きさ
    ItemSize GetSize() const { return size_; }

    //! @brief 初期化
    //! @return 初期化終了
    bool Init() override;

    //! @brief 更新
    void Update() override;

    //! @brief GUI
    void GUI() override;

private:
    ItemSize size_ = ItemSize::Small;    //!< 大きさ(Spawn で決める)

    float radius_  = 5.0f;       //!< 物理形状の半径(モデルの大きさから自動計算)
    float density_ = 1000.0f;    //!< 密度(重さ)
};

}    // namespace PoittersPoint

CEREAL_REGISTER_TYPE(PoittersPoint::Rock);
CEREAL_REGISTER_POLYMORPHIC_RELATION(Object, PoittersPoint::Rock);
