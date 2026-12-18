# Khaki Synth マニュアル（MPC 用シンセのプラグイン）

[English](MANUAL.md)

この文書の画面は、すべて MPC One（MPC OS 3.11.0）の実機で撮ったものです。

この文書では、次の 2 つの言葉を分けて使います。

- **インストール**：Khaki Synth のフォルダを、ドライブの `VST2 Plugins` フォルダへコピーすること。最初に 1 回だけ行います
- **トラックに読み込む**：MPC の画面で、トラックのプラグインの欄から Khaki Synth を選ぶこと。Khaki Synth を使うトラックごとに行います

## Khaki Synth は、Synth1 の音色ファイルを MPC で鳴らすシンセです

Khaki Synth は、Akai MPC の中で動くシンセサイザーのプラグイン（VST2・楽器）です。
Synth1 の形のシンセで、Synth1 の音色ファイル（`.sy1`）を読んで鳴らせます。

音を作る部分は、[Oxo Synth2](https://github.com/chab/oxo_synth2) のソースコードをそのまま使っています。
Oxo Synth2 は、Francois Chabloz さんが Synth1 を再現して公開しているソフトです（MIT ライセンス）。
Khaki Synth は、veltrea が個人で MPC に移したものです。
Oxo Synth2 の作者や Synth1 の作者に、Khaki Synth のことを問い合わせないでください。

- 無料です。ソースコードも公開しています（MIT ライセンス）
- 音色は 186 個入っています
- 自分で集めた `.sy1` ファイルを足せます

## 使えるのは MPC OS 3.10.1 以降の MPC です

- MPC OS 3.10.1 以降が要ります。古い OS は、プラグインのフォルダを読みません
- MPC Sample では動きません
- 作者が動作を確かめたのは MPC One だけです

**Akai（inMusic）は、ほかの人が作ったプラグインをサポートしていません。**
Khaki Synth に問題が起きても、Akai のサポートには相談できません。
プラグインに不具合があると、MPC が止まることがあります。こまめに保存してください。

## インストールするには、フォルダを `VST2 Plugins` にコピーして、MPC の設定を 2 つオンにします

1. [Releases](https://github.com/veltrea/khaki-synth/releases) から zip をダウンロードして、展開します。
2. 中の `veltrea - VST - Khaki Synth` フォルダを、MPC のドライブの `VST2 Plugins` フォルダへコピーします。
   - ドライブは、SD カード・USB メモリ・MPC の内蔵ドライブのどれでも構いません
   - `VST2 Plugins` フォルダは、ドライブのいちばん上に置きます。無ければ作ります
   - フォルダの名前は変えないでください。MPC はこの名前でプラグインを探します

   ```
   （ドライブのいちばん上）
   └ VST2 Plugins
      └ veltrea - VST - Khaki Synth
         ├ plugin.json
         ├ version.xml
         └ VST
   ```

3. MPC で **Preferences → ENHANCEMENTS** を開き、次の 2 つにチェックを入れます。
   - **ENABLE ENHANCEMENTS**
   - **EXTERNAL PLUGIN SUPPORT**
4. ドライブを MPC に差します。プラグインが出てこないときは、MPC を再起動します。

MPC の OS の版の確かめ方と、この設定の画面は、[MPC で外部プラグインを使えるようにする準備](https://veltrea.github.io/mpc-plugin-setup-guide/README.ja.html)に画像付きで書いてあります。

## トラックに読み込むには、トラックミキサーでトラックの名前をダブルタップし、PLUGIN の欄で Khaki Synth を選びます

Khaki Synth は音源プラグインなので、プラグイントラックに読み込みます。

先にプロジェクト（曲のデータ）を開いておいてください。プロジェクトが開いていないと、トラックミキサーでトラックを編集できません。

- 今あるプロジェクトで Khaki Synth を使いたいときは、先にそのプロジェクトを開きます
- 新しく始めるときは、メニューの 1 ページ目の右下にある **NEW PROJECT** で作ります

1. 本体の **Menu** ボタンを押し、**TRACK MIXER** を押します

   ![メニューの画面。TRACK MIXER を赤い枠で囲んである](images/17_menu_track_mixer.png)

2. トラックミキサーが開きます。Khaki Synth を読み込むトラックの名前の所（下の画面では 4 番の「Plugin 001」。白い枠）をダブルタップします

   ![トラックミキサー。4 番のトラック Plugin 001 の名前の所を白い枠で囲んである](images/18_track_mixer.png)

3. 上に **TRACK SETTINGS** と書かれたウィンドウが開きます。ウィンドウの中ほどに、左上に小さく **PLUGIN** と書かれた欄があります（右隣は **PRESET** の欄です）。この欄をダブルタップします（1 回だけタップしたときは、欄に赤い枠が付くだけで一覧は開きません）
   - PLUGIN の欄が見えないときは、ウィンドウの中を指で上下にスクロールして探してください

   ![TRACK SETTINGS のウィンドウ。PLUGIN の欄に赤い枠が付いている](images/19_track_settings.png)

4. プラグインの一覧が開きます。**External Plugins → veltrea → Khaki Synth** を選び、**SELECT** を押します

   ![プラグインの一覧。External Plugins → veltrea の中で Khaki Synth が選ばれ、右下の SELECT が押されて明るくなっている](images/20_plugin_list_select.png)

5. Khaki Synth がトラックに読み込まれ、トラックミキサーの画面に戻ります。戻るのは、TRACK SETTINGS を開く前に選んでいたタブ（VOLUME・SENDS・EFFECTS など）です

   ![SELECT を押したあとのトラックミキサー。下のタブは EFFECTS が選ばれている](images/21_track_mixer_after_select.png)

### Track View からも読み込めます

Track View（トラックの一覧の画面）で、トラックのプラグインの欄をダブルタップしても、同じプラグインの一覧が開きます。
下の画面では、4 番目のトラックで Khaki Synth を使っています。

![Track View。4 番目のトラック Plugin 001 に、Khaki Synth と音色 Soundtrack が出ている](images/15_track_view.png)

![プラグインの一覧。External Plugins の中の veltrea の中に Khaki Synth がある](images/16_plugin_list.png)

## プラグインの画面は、MPC One では Prog Edit ボタンで開きます

Khaki Synth のトラックを選んで、本体の **Prog Edit** ボタンを押すと、Khaki Synth の画面が開きます。
ボタンの名前は「Prog」ですが、プラグインのトラックではプラグインの画面が開きます。

ほかの開き方もあります。

- Menu → Track Edit
- メイン画面で、トラックの欄のプラグイン名の右にある、丸い右向きの矢印の絵を押す

MPC One 以外の機種では、Track Edit ボタンで開くと MPC の説明書に書かれています。作者は MPC One でしか確かめていません。

## 画面は 10 ページあり、画面の下の 6 つのボタンで切り替えます

同じボタンをもう一度押すと、2 つ目のページに切り替わります。
ボタンの下に小さな四角が 2 つ並んでいるものは、2 ページあるボタンです。

| ボタン | 1 回目 | 2 回目 |
|---|---|---|
| PATCH | PATCH | — |
| OSC | OSC | OSC MOD |
| FILTER | FILTER | AMP |
| LFO | LFO | — |
| FX/EQ | FX/EQ | DLY/CHO |
| VOICE | VOICE | ARP/MIDI |

画面のつまみに触れると、そのつまみを含む 4 つの組がオレンジの枠で囲まれます。
枠の中のつまみは、本体の Q-Link つまみで動かせます。

つまみの名前は Synth1 と同じです。
一つ一つの働きは、[Synth1 のマニュアル](https://daichilab.sakura.ne.jp/softsynth/synmanu/readme.html)を見てください。

### PATCH ページで、バンクと音色を選び、全体の音量を決めます

![PATCH ページ。Bank に 000: Madame Eljay、Patch に 001: Soundtrack と出ている](images/02_patch.png)

- **Bank**：音色のバンク（音色をまとめたもの）です。回すとバンクが変わります
- **Patch**：バンクの中の音色です。回すと音色が変わります
- **Volume**：Khaki Synth 全体の音量です。Synth1 には無い、Khaki Synth で足したつまみです

### OSC ページは、2 つのオシレーター（音のもと）とサブオシレーターです

![OSC ページ](images/03_osc.png)

Osc1 Wave・Osc1 Det・Osc1 FM・Tune・Sub Wave・Sub Level・Sub Oct・Key Shift・Osc2 Wave・Osc2 Pitch・Osc2 Fine・Osc2 Track・Osc Mix・P/W・Ring・Sync

### OSC MOD ページは、オシレーターにかけるエンベロープです

![OSC MOD ページ](images/04_osc_mod.png)

M.Env・M.Env A・M.Env D・M.Env Amt・M.Env Dest・Osc Phase

### FILTER ページは、フィルターとフィルターのエンベロープです

![FILTER ページ](images/05_filter.png)

Cutoff・Reso・Sat・Flt Track・Flt Type・Flt Amt・Flt Vel・Flt A・Flt D・Flt S・Flt R

### AMP ページは、音量のエンベロープです

![AMP ページ](images/06_amp.png)

Amp A・Amp D・Amp S・Amp R・Gain・Amp Vel

### LFO ページは、2 つの LFO（音をゆらす仕組み）です

![LFO ページ](images/07_lfo.png)

LFO1・LFO1 Wave・LFO1 Speed・LFO1 Amt・LFO1 Dest・LFO1 Tempo・LFO1 Key、LFO2 も同じ並びです。

### FX/EQ ページは、エフェクト・イコライザー・パンです

![FX/EQ ページ](images/08_fx_eq.png)

Effect・FX Type・FX Ctrl1・FX Ctrl2・FX Level・EQ Freq・EQ Level・EQ Q・EQ Tone・Pan

### DLY/CHO ページは、ディレイとコーラスです

![DLY/CHO ページ](images/09_dly_cho.png)

Delay・Dly Type・Dly Time・Dly Spread・Dly Fdbk・Dly Tone・Dly D/W・Chorus・Cho Type・Cho Time・Cho Depth・Cho Rate・Cho Fdbk・Cho Level

### VOICE ページは、発音の仕方とユニゾンです

![VOICE ページ](images/10_voice.png)

Play Mode・Poly・Porta・Porta Auto・Unison・Uni Voices・Uni Detune・Uni Phase・Uni Spread・Uni Pitch

ユニゾン（同じ音を何重にも重ねる機能）は処理が重くなります。MPC で音が途切れるときは、Uni Voices を減らしてください。

### ARP/MIDI ページは、アルペジエーターとホイールの割り当てです

![ARP/MIDI ページ](images/11_arp_midi.png)

Arp・Arp Type・Arp Range・Arp Beat・Arp Gate・Src1・Assign1・Sens1・Bend Range・Src2・Assign2・Sens2

## 音色は 3 つの方法で選べます。どれで選んでも同じ音になります

### 1. PATCH ページの Bank と Patch のつまみを回します

上の「PATCH ページ」を見てください。

### 2. 画面の上の PRESET の欄をダブルタップすると、音色の一覧が出ます

![PRESET の一覧。Soundtrack・Analog Strings・DX7 Tubular Bells などが 1 列に並ぶ](images/12_preset_menu.png)

この一覧では、すべての音色が 1 列に並びます。バンクごとのフォルダには分かれません。
外部のプラグインの音色をフォルダに分けて出すことは、MPC の PRESET の一覧ではできないためです。

### 3. PRESET の右のフォルダの絵を押すと、バンクごとのフォルダから選べます

Load の画面が開き、バンクがフォルダとして並びます。

![Load の画面。Madame Eljay と Synth2 Factory の 2 つのフォルダが並ぶ](images/13_load_banks.png)

フォルダを開くと、音色が番号順に並びます。選んで **LOAD** を押します。

![Madame Eljay のフォルダの中。001 Soundtrack.xpl から順に並ぶ](images/14_load_bank_contents.png)

Khaki Synth は、トラックに読み込まれるたびに、この画面用のファイル（`.xpl`）を次の場所へ書き出します。

```
MPC Documents/Plugin Presets/Instruments/veltrea - VST - Khaki Synth/
```

書くのは、まだ無いファイルと、中身が変わったファイルだけです。
自分で保存したプリセットは、書き換えも削除もしません。

## 付属の音色は 186 個です

- **Madame Eljay**：128 個
- **Synth2 Factory**：58 個（最初の 1 つは、まっさらな音色の INIT です）

どちらも Oxo Synth2 に入っている音色です。Synth1 に付いている音色集は入っていません。

## 自分の `.sy1` ファイルは、`VST2 Plugins/Presets` の中に置くと、Khaki Synth の音色に加わります

ドライブをパソコンにつないで、次の形にフォルダを作ります。

1. Khaki Synth をインストールしたドライブの `VST2 Plugins` フォルダの中に、`Presets` フォルダを作ります
2. `Presets` の中に、`veltrea - VST - Khaki Synth` フォルダを作ります。Khaki Synth 本体のフォルダと同じ名前です
3. その中に好きな名前のフォルダを作り、`.sy1` ファイルを入れます。フォルダ 1 つが 1 つのバンクになります

```
（ドライブのいちばん上）
└ VST2 Plugins
   ├ veltrea - VST - Khaki Synth      ← Khaki Synth 本体
   └ Presets                          ← 自分で作る
      └ veltrea - VST - Khaki Synth   ← 自分で作る。本体と同じ名前にする
         ├ My Pads                    ← 好きな名前。1 つが 1 つのバンクになる
         │  ├ 音色1.sy1
         │  └ 音色2.sy1
         └ My Leads
            └ 音色3.sy1
```

- フォルダに入れずに置いた `.sy1` ファイルは、まとめて「User」というバンクになります
- バンクは 128 個まで、音色は全部で 1024 個までです。それを超えた分は読みません
- Khaki Synth は、トラックに読み込まれたときに `.sy1` ファイルを読みます。ファイルを足したら、トラックのプラグインの欄で一度 [NONE]（プラグイン無し）を選び、もう一度 Khaki Synth を選んでください

MPC の画面では、内蔵ドライブは「User」、SD カードや USB メモリはそのカードやメモリの名前で出ます（上の Load の画面の左の欄）。

## アンインストールするには、`VST2 Plugins` から Khaki Synth のフォルダを消します

`VST2 Plugins` の中の `veltrea - VST - Khaki Synth` フォルダを消します。
Khaki Synth を使っていたプロジェクトは開けますが、Khaki Synth の音は出なくなります。

MPC が止まる、プラグインが一覧に出ない、といったときも、このフォルダを消して MPC を再起動してください。

## 分かっている不具合と、まだ確かめていないことがあります

- Bank の欄に、前の版のバンク名（「000: Init」など）が出ることがあります。Khaki Synth は正しい名前を返しています。MPC が古い一覧を覚えているようです。まだ直っていません
- 壊れた `.sy1` ファイルも、知らせずに音色として読み込みます
- SOUNDS ボタンで開く INSTRUMENTS の一覧に、Khaki Synth が表示されます。ですが、Khaki Synth の絵をダブルタップしても、Khaki Synth の画面は開きません。画面の右下の **EDIT INSTRUMENT** を押すと開きます。トラックに読み込むときは、トラックミキサーから読み込む方法を使ってください

![SOUNDS の INSTRUMENTS の一覧。下の段に Khaki Synth が並び、右下に EDIT INSTRUMENT のボタンがある](images/22_sounds_instruments.png)

- MPC の上での処理の重さは、まだ測っていません。MPC One で鳴らした感じでは軽く動きます。ユニゾンを使う重い音色は、古い機種では重すぎるかもしれません

## ライセンス

- Khaki Synth：MIT ライセンス。Copyright (c) 2026 veltrea
- 音を作る部分（Oxo Synth2 の EngineCore）：MIT ライセンス。Copyright (c) 2026 Francois Chabloz, sl23, Eufex
- 付属の音色：Oxo Synth2 のリポジトリに入っているものです
- Synth1 は、Daichi Laboratory さんの作品です

ソースコード：https://github.com/veltrea/khaki-synth
