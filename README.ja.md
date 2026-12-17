# Khaki Synth

Akai MPC で動く、Synth1 の形のシンセサイザーのプラグイン（VST2・楽器）です。Synth1 の音色ファイル（`.sy1`）を鳴らせます。
音を作る部分は [Oxo Synth2](https://github.com/chab/oxo_synth2) から持ってきました。Oxo Synth2 は、Francois Chabloz さんが Synth1 を再現した、公開されているソフトです（MIT ライセンス）。
このプラグインは、私が個人で MPC に移したものです。Oxo Synth2 の作者や Synth1 の作者が作ったものではなく、問い合わせ先でもありません。
「Oxo」「Oxo Synth2」という名前は元の作者のものなので、別の名前を付けました。

## マニュアル

画面の写真つきの使い方は [docs/manual/MANUAL.ja.md](docs/manual/MANUAL.ja.md) にあります。

## 入れ方

[Releases](https://github.com/veltrea/khaki-synth/releases) から zip を落として展開します。
中の `veltrea - VST - Khaki Synth` フォルダを、MPC のドライブ（SD カード・USB メモリ・内蔵ドライブ）の `VST2 Plugins` フォルダへ入れます。
MPC OS 3.10.1 以降で、外部プラグインの対応を有効にする必要があります。MPC Sample では動きません。

## 中身

- 音を作る部分は、元の `EngineCore` のコードを書き換えずに `src/engine/` へ写したものです（元のコミット `5a7765b`）。
- `src/KhakiSynth.cpp` が、エンジンと MPC の枠組みをつなぎます。元の 99 個のパラメータに、音量・Bank・Patch を足しました。
- 画面は MPC 用に描き直しました。色と形は元の画面に合わせました（黄土色の地、暗い見出しの帯、赤い指針の黒いつまみ、水色の文字の音色の表示）。
- 音色は 186 個です。「Madame Eljay」の 128 個と、「Synth2 Factory」の 58 個（最初が元の INIT）を、`.sy1` ファイルから読みます。

## ページ

つまみは Synth1 と同じです。一つ一つの働きは、[Synth1 のマニュアル](https://daichilab.sakura.ne.jp/softsynth/synmanu/readme.html)を見てください。

| ボタン | 1 回目 | 2 回目 |
|---|---|---|
| 1 | PATCH（バンクと音色の名前、音量） | |
| 2 | OSC | OSC MOD |
| 3 | FILTER | AMP |
| 4 | LFO | |
| 5 | FX/EQ | DLY/CHO |
| 6 | VOICE | ARP/MIDI |

PATCH のページで Bank と Patch のつまみを回すと、音色が変わります。MPC 本来のプログラムの一覧から選んでも、同じ音色になります。

## 自分の音色を足す

Khaki Synth を入れたドライブの `VST2 Plugins` フォルダの中に、`Presets` フォルダを作ります。
その中に、Khaki Synth 本体と同じ名前の `veltrea - VST - Khaki Synth` フォルダを作り、`.sy1` ファイルを置きます。

```
（ドライブのいちばん上）
└ VST2 Plugins
   ├ veltrea - VST - Khaki Synth      ← Khaki Synth 本体（入れたときのフォルダ）
   └ Presets                          ← 自分で作る
      └ veltrea - VST - Khaki Synth   ← 自分で作る。本体と同じ名前にする
         ├ My Pads                    ← 好きな名前のフォルダ。1 つが 1 つのバンクになる
         │  ├ 音色1.sy1
         │  └ 音色2.sy1
         └ My Leads
            └ 音色3.sy1
```

`veltrea - VST - Khaki Synth` の中のフォルダ 1 つが 1 つのバンクになります。フォルダに入れないファイルは、まとめて「User」というバンクになります。
プラグインを読み込むときに読みます。バンクは 128 個、音色は全部で 1024 個までです。それを超えた分は読みません。

## バンクを MPC の Load の画面にフォルダとして出す

MPC の PRESET メニューは、音色を 1 列に並べます（フォルダが出るのは MPC に組み込まれた純正のシンセだけです）。
PRESET の名前の横のフォルダの絵を押すと、Load の画面が開きます。この画面は
`MPC Documents/Plugin Presets/Instruments/veltrea - VST - Khaki Synth/` を表示します。
プラグインは読み込まれるたびに、すべての音色をそこへ `<バンク>/NNN <名前>.xpl` として書き出します。そのため、バンクがフォルダとして出ます。
書くのは、無いファイルと中身が変わったファイルだけです。書いたファイルの一覧（`.khaki-synth-written`）を残し、
自分で保存したプリセットは書き換えも削除もしません。
`tools/test_user_banks.py` で、パソコンの上に MPC と同じフォルダを作って試せます。

## 組み立て方

[MPC Plugin SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk) を、このフォルダの隣の `../sdk` に置きます。
このプラグインが使う SDK の部品（`mpc_plugin.h` など）は `src/` に写してあります。公開版の SDK にまだ無い機能（`.sy1` のフォルダとユーザーのプリセットのフォルダを読む機能）を足したものです。そのため、公開版の SDK だけで組み立てられます。
このフォルダで次を実行します。

```
python3 art/make_art.py          # 絵と ui.json を作る
python3 art/make_skins.py        # skins/ とページのボタンの割り当てを作る
sh tools/package.sh              # 組み立てる（Mac 用の試験版、32 ビット ARM、64 ビット ARM）
```

できあがるのは `build/veltrea - VST - Khaki Synth/` です。MPC OS 3.10.1 以降で、外部プラグインの対応を有効にしたものが要ります。MPC Sample では動きません。

## 確かめたこと

- Mac 用・32 ビット ARM 用・64 ビット ARM 用の 3 つとも、警告なしで組み立てられました。
- `host_sim` の試験は 19 項目すべて合格しました（状態の保存と復元、全音停止のあと無音になる、NaN 無し、音割れ無し、極小の値無し）。
- MPC One（OS 3.10.1.12）で動きました。Bank と Patch のつまみ、PRESET メニュー、Load の画面のどれからでも音色を選べ、パソコンと同じ音で鳴ります。
- `tests/compare/run.sh` で、すべての音色を組み立てたプラグインで鳴らし、元のエンジンと比べました。元のエンジンは、元の VST3 版と同じ手順で鳴らしています。すべて一致しました（最後に全部を試したときは、187 個のうち 170 個が 1 サンプルも違わず、残りの 17 個も差は 1e-30 以下でした。プラグインが 1e-30 未満の値をゼロにしているためです）。

## まだ確かめていないこと

- **MPC での処理の重さは測っていません。** MPC One で鳴らした感じでは、軽く動きます。 M1 Max で 3 音を鳴らすと、INIT は 1 コアの 0.22%、いちばん重い音色（One Finger Phazed Pad、ユニゾン入り）は 3.4% でした。SDK の資料では、古い MPC（X・Live・One、Cortex-A17）はこの 15〜25 倍遅く、プラグインは 15% 以下に収めるのが目安です。ユニゾンを使う重い音色は、古い機種では重すぎる見込みです。
- 自分用のバンクと大量の音色は、パソコンの上でしか試していません。

## 分かっている不具合

- Bank の欄に、前の版のプラグインのバンク名（「000: Init」など）が出ることがあります。プラグインは正しい名前を返しています。MPC が古い一覧を覚えているようです。解決していません。
- 壊れた `.sy1` も、知らせずに音色として読み込みます。

## ライセンス

- 音を作るコード（`src/engine/`）：MIT。Copyright (c) 2026 Francois Chabloz, sl23, Eufex。`src/engine/LICENSE` を見てください。
- `tests/compare/Jobs.hpp`：同じリポジトリのもの。MIT。
- `Content/Presets/` の音色：同じリポジトリ（`Shared/Resources`）のもの。
- Synth1 は、その作者の作品です。Synth1 の音色集は入っていません。
- `src/mpc_plugin.h`・`src/mpc_resources.h`・`src/mpc_levellog.h`・`src/mpc_vst2_abi.h`：MPC Plugin SDK のもの。MIT。Copyright (c) 2026 inMusic Brands, Inc.。veltrea が機能を足しています（MIT）。
- このフォルダのつなぎのコード・絵・スクリプト：MIT。Copyright (c) 2026 veltrea。
