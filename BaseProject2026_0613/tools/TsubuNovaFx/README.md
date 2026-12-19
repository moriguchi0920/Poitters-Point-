# 必殺技のエフェクト(TsubuNova)

必殺技のエフェクトは TsubuNova(ブラウザで動く 3D エフェクトエディタ、MIT)で作り、TsubuNovaTool の kit で再生している。
このフォルダには、エフェクトの元になるレシピ(`make_knight_fx.mjs`)を置く。

| エフェクト | 使う所 |
|---|---|
| `KnightCharge` | 騎士の必殺技「円形の斬撃」の溜め(周りから光が集まる・範囲の輪) |
| `KnightSlash` | 斬った瞬間の火花と、回り終わった後に光の弧に沿ってきらめく粒 |
| `KnightHit` | 斬られた相手の火花 |

光の剣・剣の軌跡・斬撃の残光(光の弧)・範囲の表示は、ゲームのコードで描いている
(`src/Game/System/PoittersPoint_Sword`、`PoittersPoint_LightFx`、`ComponentSpecialCircleSlash`)。

## 作り直す手順

TsubuNovaTool(`F:\tabata\TsubuNovaTool`)の node を使う。

1. レシピから `.tsubunova.json` を作る(TsubuNovaTool の `effects/` に書き出す)
   `F:\tabata\TsubuNovaTool\tools\node\node.exe make_knight_fx.mjs F:/tabata/TsubuNovaTool`
2. kit を作る(TsubuNovaTool のフォルダで)
   `tools\node\node.exe kit\make_kit.mjs KnightCharge KnightSlash KnightHit`
3. `kit\BaseProject\` の `src\TsubuNova\` と `data\TsubuNova\` を、このプロジェクトの同じ場所へコピーする
   (`SceneTsubuFx.h/.cpp` は確認用のシーンなのでコピーしない)
4. 新しいファイルを足した時は premake でプロジェクトを作り直してからビルドする

エフェクトの番号は手順 2 に渡した順(`TsubuNovaNames.h` の `TsubuFx::Clip`)。

## 気を付けること

- 霧の粒(`shape: 'mist'`)と `wave`(面)は、DxLib では縁の硬い四角い板に見えるので使わない
- 大きさはキャラクター(身長 180cm)を基準に cm で作り、ゲームでは 0.11 倍で出す(技の範囲 290cm = 半径 32)
- 床が明るい石なので、光は白に近い芯と濃い金のふちにしている
