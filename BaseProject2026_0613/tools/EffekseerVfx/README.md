# エフェクト(Effekseer)の作り方

ゲームのエフェクトは `data/Game/Effects/VFX_PP_*.efkefc` にあり、`src/Game/System/PoittersPoint_Vfx.h` の `Vfx::Play` で名前(`Vfx::Id`)を指定して再生する。

エフェクトは Effekseer のエディタではなく、Claude Code のプラグイン **effekseer-vfx**(https://github.com/kanaworksai-hue/effekseer-vfx-skill)で、Python のレシピから作っている。

- レシピ: `vfx/src/VFX_PP_*.py`(1ファイル = 1エフェクト)
- 使う画像: `vfx/textures/processed/`
- 書き出し先: `vfx/effects/`(コミットしない) → `sync_to_game.py` で `data/Game/Effects/` へコピーする

## 作り直す手順

1. Claude Code で `/plugin marketplace add kanaworksai-hue/effekseer-vfx-skill` と `/plugin install effekseer-vfx@effekseer-vfx`
2. 最初の1回だけ準備(約250MB をダウンロード。Python 3.11 以上が必要)
   `powershell -NoProfile -ExecutionPolicy Bypass -File <プラグインの場所>\scripts\setup.ps1`
3. このフォルダで `vfx.cmd --project tools/EffekseerVfx init`(Godot 用のファイルも作られるが、コミットしない)
4. レシピを書き換えて `vfx.cmd --project tools/EffekseerVfx build --ids VFX_PP_HitRock`
5. `python tools/EffekseerVfx/sync_to_game.py` でゲームのフォルダへコピー

## 気を付けること

- 書き出されるのは **Effekseer 1.8 形式**。DxLib に入っている Effekseer も 1.80.7 にしてある(古い 1.7 では読み込んだ瞬間に落ちる)
- 大きさはキャラクター(身長 1.8m)を基準に作り、ゲームでは `Vfx::WORLD_SCALE`(11倍)で再生している
- 床が明るい石なので、光を足すだけ(加算)の色は見えにくい。土煙や輪は濃い色・`blend='Blend'` にしている
- 歪み(heat_haze / distortion_ring)は DxLib 側で歪みの準備をしていないので使わない
