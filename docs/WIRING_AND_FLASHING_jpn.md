# EH3D-NODE-BUNGARD: 配線と書き込みのガイド

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · **日本語** · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[ユーザーマニュアル](USER_MANUAL_jpn.md)

> **ここに書かれていることは、基板、モジュール、機械のいずれでも試していません。** すべてソースコード、その設定、公開ファイルに基づきます。各ピンは基板の回路図とテスターで確認し、工具を外し、主電源スイッチに手を添えてください。これらは安全装置ではありません。

*ネイティブによる確認を受けていない翻訳です。正本は英語版です。*

このノードは Bungard CCD 機の制御ユニットの RS-232 ポートで PC の代わりを務めます。配線の詳細: [WIRING.md](WIRING.md)。

## 1. 必要なもの

- ESP32-S3 基板: **s3-eth**（Waveshare ESP32-S3-ETH、W5500、有線）または **s3-wifi**（ESP32-S3-WROOM-1 N16R8、Wi-Fi のみ）。フラッシュ 16 MB、オクタル PSRAM。イメージは基板ごとに別です。
- データ通信対応の USB ケーブルと Python が入ったコンピューター。
- 3.3 V で給電する RS-232 変換器 MAX3232 と、ストレート DB9 ケーブル（ヌルモデムではないもの）。
- ランプ用に NPN トランジスター 5 個。スピンドル用に PWM から 0-10 V への変換器と、リレーまたはフォトカプラ 2 個。

## 2. 基板と電源

USB-C または 5 V ピンから給電します。Ethernet 基板は PoE 部があれば PoE も使えます。PoE と 5 V を同時に使わないでください。

コードには `p4-eth` プロファイル（ESP32-P4）がありますが実験的で、イメージは公開していません。[BOARD.md](BOARD.md) のキャリア基板は机上の設計です。

## 3. 配線: 入力と出力

ノードはケーブルの DTE 側です。**ESP32 のピンは 3.3 V、RS-232 は約 ±12 V です。直接接続しないでください。** 以下は S3 基板の出荷時ピンで、すべてパネル（Machine ページ）で変更できます。

| DB9 ピン | 信号 | GPIO | MAX3232 経由 |
|---|---|---|---|
| 3 | TXD | 17 | T1IN → T1OUT |
| 4 | DTR | 15 | T2IN → T2OUT |
| 1 | DCD | 16 | R1OUT ← R1IN |
| 9 | RI | 21 | R2OUT ← R2IN |
| 5 | GND | GND | GND |

| 信号 | GPIO | 方向 |
|---|---|---|
| HOME X / HOME Y / HOME Z | 1 / 2 / 7 | 入力 |
| ENABLE / TOOL | 8 / 38 | 入力 |
| スピンドル速度 PWM | 4 | 出力 |
| FWD / REV | 5 / 6 | 出力 |

- DB9 の 7 と 8 は制御ユニット内で接続されています。2 と 6 は使いません。
- ランプ: ランプのアノード → 10 kΩ → NPN のベース、エミッターは GND、コレクターをピンへ。点灯するとピンは Low になります。フォトカプラの LED をランプに直接並列にしないでください。
- スピンドル: PWM（2000 Hz）を 0-10 V 変換器に入れ、出力をインバーターの VI と ACM へ。FWD と REV はリレーかフォトカプラで FOR・REV を DCM に閉じます（直結不可）。チップ起動中にオフを保つ 10 kΩ 抵抗を入れてください。
- ノード、変換器、機械の GND を接続します。スピンドルがない場合は `spindle.max_rpm` を 0 にします。
- 初回起動の前に [WIRING.md](WIRING.md) のインバーター設定値をその説明書と照合してください。周波数を誤るとスピンドルを壊すことがあります。

## 4. 物理停止

**停止入力は出荷時に無効です**（`machine.estop.enabled` はオフで、S3 基板ではピンも未選択）。有効にするまでノードはボタンを読まず、機械ピンが有効な間は自己診断が `BND-E01` を出します。使う場合:

1. 空いている GPIO と GND の間に **常時閉（NC）** 接点を、フォトカプラか保護された入力を介して配線します。
2. パネルの Machine ページで非常停止を有効にし、ピンを選び、*Low で有効* はオフのままにします。
3. 保存して再起動します。押下または断線で停止です。ボタンを戻し、プログラムから再度アームします。

- 常時開（NO）接点の場合は `estop.active_low` をオンにします。この場合、断線は検出**されません**。
- GND への短絡は検出されません。
- ボタンは 2 つ目の接点で、マイコンを介さず**それ自体で**インバーターと制御ユニットも遮断する必要があります。ノードの入力を唯一の停止にしないでください。

## 5. ファームウェアの書き込み

以下のコマンドは `s3-eth` のファイルを使います。Wi-Fi 基板では `s3-eth` を `s3-wifi` に置き換えます。

[最新リリース](https://github.com/JuanenRac/EH3D-NODE-BUNGARD/releases/latest)から `eh3d-node-bungard-0.1.6-s3-eth-complete.bin` と `eh3d-node-bungard-0.1.6-s3-eth-complete.bin.sha256` を同じフォルダーにダウンロードします（執筆時点は 0.1.6。最新のファイル名を使ってください）。

PowerShell でダウンロードを確認します。2 つの値が一致しない場合、そのファイルは使わないでください。

```powershell
(Get-FileHash .\eh3d-node-bungard-0.1.6-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-bungard-0.1.6-s3-eth-complete.bin.sha256
```

esptool を入れ、データ通信対応の USB ケーブルで接続し、デバイスマネージャーでポートを調べます（`COM5` は例です）。ポートが現れない場合は BOOT を押したまま RESET を押し、BOOT を離します。書き込む前に `flash_id` が応答することを確認します。

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 flash_id
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 eh3d-node-bungard-0.1.6-s3-eth-complete.bin
```

`-complete.bin` はアドレス `0x0` に書き込み、**保存された設定とユーザーを上書きします**。`-app.bin` はノード稼働後にパネルの Firmware ページで使うものです。

`.sig` はファームウェアが自身の更新時に検証する署名です。ケーブル書き込みでは検証されないため、SHA-256 を確認してください。

## 6. 初回起動

ログとセットアップコードはチップの**ネイティブ USB ポート**（GPIO 19/20）に 115200 ボーで出力されます。USB が 2 つある基板では、USB シリアル変換側ではなくネイティブ側を使います。

1. シリアルモニターを開いて基板をリセットします。ユーザーがいない間、コードは 15 秒ごとに表示されます。
2. Wi-Fi ネットワーク `EH3D-SETUP-xxxxxx` に接続します。パスワードはそのコードです。
3. `http://192.168.4.1/` を開き、コードを入力して管理者を作成します。
4. 接続方法（有線または参加する Wi-Fi）とノード名を選びます。
5. Machine ページで制御リンクのアクセストークン（印字可能な 8〜64 文字）を設定します。未設定ではノードは制御を拒否します。

電源投入後 30 秒以内に BOOT を 8 秒間押し続けると、設定とユーザーが消去されます。

## 7. 確認方法

- シリアルログに `EH3D-NODE-BUNGARD` とバージョンが出て、Firmware ページも同じ版を示します。
- 機械を接続する前に: DB9 で待機時の TXD が負電圧であること。
- Status ページ: 軸がリミットスイッチに当たると HOME ランプが変化します。
- 停止を有効にした場合: ボタンを押し、次に線を 1 本外します。どちらも停止になり、アームが拒否されること。
- リポジトリのコピーを使い、コンピューターから読み取り専用の自己テスト:

```powershell
python tools/selftest.py --host NODE --token TOKEN --user admin --password PASS
```

`--active` を付けるとスピンドルが回り停止時間を測ります。工具を外して行ってください。[HARDWARE_CHECKLIST.md](HARDWARE_CHECKLIST.md) に従い、停止の項目が失敗したらジョブを実行しないでください。

## 8. 分かっていないこと

- ユーロカード型制御ユニットとそのインターフェースカードの全ピン配置（上記の DB9 信号とランプのアノード以外）。
- インバーター Huanyang HY02D223B の RS-485 フレーム: 公開情報から書いたもので未確認です。`spindle.drive = analog` のままにしてください。
- これらのピンが基板のヘッダーで空いているか、筐体の 5 V 電源がどれだけ供給できるか。
