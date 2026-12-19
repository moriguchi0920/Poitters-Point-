#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_ItemSize.h
//! @brief  投げ物の大きさ(岩・スライム共通)
//! @details 大きさごとの性能(ダメージ・持ち上げ時間など)は各アイテムの .cpp の上の方にある表で決める
//---------------------------------------------------------------------------

namespace PoittersPoint {

//! @brief 投げ物の大きさ
enum class ItemSize
{
    Small,    //!< 小(基準の大きさ)
    Large,    //!< 大(強いが、持ち上げるのが遅く、投げる速さも遅い)
};

}    // namespace PoittersPoint
