#pragma once
// generate.mjs が作る(手で書き換えない)。Library[] と同じ並び
namespace TsubuNova {
enum class ClipId : int
{
    KnightCharge = 0,
    KnightSlash  = 1,
    KnightHit    = 2,
};
inline constexpr const char* kClipNames[] = {"KnightCharge", "KnightSlash", "KnightHit"};
}    // namespace TsubuNova
