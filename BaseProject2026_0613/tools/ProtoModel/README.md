# ProtoModel: 魔女・武闘家の仮モデルを作るツール

本番モデルが届くまでの間に使う、魔女(`ProtoWitch`)と武闘家(`ProtoPower`)の仮モデルを作ります。
今の仮モデル(`Player.mv1`)を土台にしているので、質感と骨はそのままで、色と小物だけが違います。

| キャラクター | 体の色 | 小物 |
|---|---|---|
| 魔女 (`data/Game/Models/ProtoWitch/`) | 紫 | とんがり帽子(光る帯つき)、マント |
| 武闘家 (`data/Game/Models/ProtoPower/`) | 赤茶 | はちまき、帯(結び目と垂れ)、金のリストバンド |

## 作り直し方

`make.cmd` を実行します。作ったものはそのまま `data/Game/Models` に置かれ、確認用の画像が `out/` に出ます。

必要なもの:

- Blender 4.3 以降。別の場所に入れている時は、環境変数 `BLENDER` に `blender.exe` の場所を指定します。
- Visual Studio 2026。`xtool` のビルドに使います。

色や小物の形を変えたい時は、`build_model.py` の `build_witch()` / `build_power()` を書き換えて、もう一度 `make.cmd` を実行します。

## 中でやっていること

1. 仮モデルの `Player.fbx` の本体を LFS から取ります。`.fbx` は普段はダウンロードしない設定(`.lfsconfig`)になっているためです。
2. `build_model.py`(Blender)で次の作業をします。
   - `Player.fbx` を読み込みます。
   - テクスチャの色を塗り替えます(2048 に縮小)。
   - 小物を骨1本に固定して付けます(帽子は頭、マントは背中、帯は腰)。
   - `export_x.py` で DirectX `.x` 形式に書き出します。
   - 骨の基本姿勢には `tools/AnimMaker/skeleton_rest.json`(`Player.mv1` から取り出した値)をそのまま使います。
3. `xtool conv`(DxLib)で `.x` を `.mv1` にします。
   - `.x` は色のテクスチャしか持てません。そこで、光沢・法線のテクスチャは見えないダミー材質に入れて一緒に読み込ませ、ここで本体の材質に付け直します。このため、仮モデルと同じ質感になります。
4. `xtool bake` で、`Player/Anims` のアニメーションを骨ごとの行列に焼き直し、`Player/AnimsBaked` に置きます。
   - 元のアニメーションは、FBX の骨が持つ初期回転(PreRotation)を前提にしています。そのため、`.x` から作ったモデルにそのまま当てると崩れます。
   - 焼き直したものは、骨ごとの行列をそのまま持ちます。仮モデル・魔女・武闘家のどれにも当てはまります。
   - 倒れる・起き上がる・回避(`tools/AnimMaker` で作ったもの)は、もともと行列で持っているので焼き直しは要りません。

## メモ

- この DxLib は FBX を直接読めません(`DX_LOAD_FBX_MODEL` が無効)。そのため `.x` を経由しています。
- 本番モデルが届いたら、`PoittersPoint_CharacterData.cpp` の `model_path_` / `anims_` を差し替えるだけで済みます。
