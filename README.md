# Poitters-Point-
ポイッターズポイントガワ借り制作

## クローンと素材ファイル(Git LFS)について

モデルや画像などの大きなファイルは Git LFS で管理しています。クローンの前に、各PCで一度だけ `git lfs install` を実行してください。

### .fbx は自動ではダウンロードされません

`.fbx`(モデル・アニメーションの元データ)はゲームの実行に使わない(ゲームは `.mv1` を読み込む)ため、
クローンやプルを軽くする目的で、本体を自動ではダウンロードしない設定にしています(`.lfsconfig`)。

- ビルド・実行・普段の開発では、何もする必要はありません。
- `.fbx` は 130 バイトほどの小さなテキストファイル(LFSのポインタ)として置かれます。ファイル名や場所は同じですが、中身はモデルではありません。

### .fbx を開く・変換する人(Blender で編集する、`.mv1` に変換し直す など)

作業の前に、そのPCで次のコマンドを実行して `.fbx` の本体を取得してください(SourceTree なら右上の「ターミナル」から実行できます)。

```
git lfs pull -I "*.fbx" -X ""
```

特定のファイルだけ取得する場合は、`-I` にそのファイルのパスを指定します。

```
git lfs pull -I "BaseProject2026_0613/data/Game/Models/Enemy/Enemy.fbx" -X ""
```

- 取得せずにポインタのまま開くと「ファイルが壊れている」「読み込めない」といったエラーになります。その場合は上のコマンドを実行してください。
- `.fbx` の追加・更新は、今までどおりコミットしてプッシュすれば本体もアップロードされます。既存の `.fbx` を上書きする場合は、先に本体を取得してから作業してください。

## ゲームの起動手順

1. `BaseProject2026_0613/@open.cmd` をダブルクリックして Visual Studio でプロジェクトを開く
   - PowerShell から `@build.cmd` を呼ぶと途中で止まります。エクスプローラーからダブルクリックするか、`BaseProject2026_0613/.build` で `bin\premake5.exe vs2026` を実行してから Visual Studio / MSBuild でビルドしてください
2. `BaseProject2026_0613/data/Game.ini.setting` をコピーして、同じフォルダに `Game.ini` という名前で置く(`Game.ini` は各自の設定なのでコミットしない)
3. `Game.ini` の `[Scene]` の `Start` で最初のシーンを指定する
   - 通しで遊ぶ: `Start = "PoittersPoint_Title"`
   - ステージだけ確認する: `Start = "PoittersPoint_Stage"`
   - `Game.ini` が無いとサンプルのシーンが起動します
4. ビルドして実行する

### ビルドで困った時

- 「`ComponentKnockBack.cpp` が開けない」などファイルが見つからないエラー → 生成済みのプロジェクトファイルが古いだけです。`@make.cmd` を実行し直してください
- リンクで `LNK1168`(exe に書き込めない) → ゲームが起動したままです。閉じてからビルドしてください

## チームの運用ルール

### 作業を始める前(各PCで一度だけ)

```
git lfs install
git config --local user.name  "自分の名前"
git config --local user.email "自分のメールアドレス"
```

- 学校の共用PCは `--local`(このリポジトリだけ)で設定してください。設定しないと作者名が `502-22\cre` のようなPC名になり、誰のコミットか分からなくなります

### ブランチ

- ブランチは**最新の `develop`** から切る
- 名前は次の形にする(`#` は使わない。PowerShell でコメント扱いになり切り替えられなくなる)
  - 新しい機能: `feature/develop/<タスク番号>_<内容>`(例 `feature/develop/0080_CharacterData`)
  - 既にある物の調整: `feature/develop/tune_<内容>`(例 `feature/develop/tune_HP100`)
  - 不具合の修正: `feature/develop/debug_<内容>`(例 `feature/develop/debug_StateFix`)
- 1つのブランチには1つの目的だけを入れ、数日で `develop` に戻す

### コミット

- エディタの保存時に clang-format が他のファイルも整形することがあります。`git status` と `git diff -w` で中身を確認し、**意図したファイルだけを `git add`** する(フォルダごと add しない)
- コミットメッセージには「何をどう変えたか」を書く

### プルリクエスト(PR)を出す前

1. 最新の `develop` を自分のブランチにマージする
2. ビルドが通り、`src/Game` に警告が出ないことを確認する
3. ゲームを起動して、変更した所が動くことを確認する

### やってはいけないこと

- 履歴の書き換え(rebase・push --force・ブランチの作り直し・手作業でのコピー)
- `opensource` などの外部ライブラリを直接書き換えること(必要な時は理由を README に残す)
