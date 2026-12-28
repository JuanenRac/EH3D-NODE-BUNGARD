# EH3D-NODE-BUNGARD: 製造パイロット

[English](FABRICATION_PILOT.md) · [Español](FABRICATION_PILOT_spa.md) · [Deutsch](FABRICATION_PILOT_deu.md) · [Français](FABRICATION_PILOT_fra.md) · [Italiano](FABRICATION_PILOT_ita.md) · **日本語** · [中文](FABRICATION_PILOT_zho.md) · [Português](FABRICATION_PILOT_por.md)

> **ここに書かれた内容は、基板でも機械でも一切試していません。返ってくるロットはシミュレーションです。**

1 つの `.eh3d` プロジェクトが、このノードをソースからロットの結果まで運びます。ブランチは `code` (リリースのソース)、`firmware` (ビルド済みイメージ、アドレス、esptool コマンド)、`assembly`、`test` (自己診断とハードウェア確認表)、`product` です。

## 1. パッケージを作る

Python 3.12 以降、git、リリースタグを含むこのリポジトリ、ビルド済みリリースのフォルダー (`dist/release-0.2.0`)、[EH3D-COMMON](https://github.com/JuanenRac/EH3D-COMMON) の `eh3d-project` プログラムが必要です。パイロットの対象は `s3-eth` 基板のみです。リポジトリのルートで実行します:

```powershell
py -3 -I tools\fabrication_pilot.py --project-tool C:\path\eh3d-project.exe --dist dist\release-0.2.0 --out ..\bungard-pilot
```

スクリプトはビルドも書き込みも送信もしません。出力フォルダーは空で、リポジトリの外になければなりません。パッケージ内のイメージの SHA-256 が `dist/` のファイルと一致しない場合は停止します。

| ファイル | 内容 |
|---|---|
| `pilot.eh3d` | シミュレーションしたロットの結果を取り込んだ所有者のプロジェクト |
| `factory.eh3d` | `ems` プロファイルの署名済みパッケージ: `firmware`、`assembly`、`test`、`product`。ソースは含まない |
| `return.eh3d` | 工場が送り返すもの (シミュレーション) |
| `PILOT_REPORT.txt` | イメージの SHA-256 と、出したものと戻ったもの |
| `keys/` | パスワードなしのテスト用署名鍵 |

鍵は使い捨てのテスト用です。リリースの鍵は絶対に使わず、終わったらフォルダーを削除してください。工場の鍵なしの返送は拒否されます。スクリプトがこれを確認します。

## 2. 実機テスト (F-1)、未実施

実際の基板でのテストです。まだ行って**いません**。このリポジトリがないコンピューターで、パッケージの中身だけを使ってください:

1. パッケージを確認する: `eh3d-project verify factory.eh3d --require-project-signature --pubkey owner.key.pub`。
2. ファームウェアとテスト計画を取り出す: `eh3d-project extract-branch factory.eh3d firmware fw` と `eh3d-project extract-branch factory.eh3d test test`。
3. 何も配線していない新しい ESP32-S3-ETH 基板を用意する。`fw/esptool_steps.txt` に従い、ポートを探し、書き込み、照合し、RESET を押す。
4. USB シリアルコンソール (115200) を開き、セットアップコードで管理者を作成し、アクセストークンを設定する。表示されるバージョンはパッケージのものと一致しなければならない。
5. 読み取り専用の自己診断を実行する: `python test/selftest.py --host NODE --token TOKEN`。
6. 組立手順どおりに配線し、工具を外し、非常停止に手が届く状態でのみ、`--active` を付けて実行し、`test/HARDWARE_CHECKLIST.md` に従う。
7. ロットを記録する: `lots/<lot>/lot.json`、`units.jsonl`、`issues.jsonl` に実際に起きたことを書く (作業者と工程はコードのみ、氏名は不可)。`fabrication create ... production` でパッケージのコピーに入れ、自分の鍵と `--profile return` でエクスポートし、`import-results` で取り込む。

## 3. 制限

**既知の障害:** リリース 0.2.0 のイメージでは、スクリプトは `firmware` ブランチで停止します。イメージ内の TLS ライブラリに PEM ヘッダーの文字列があるため (鍵は含まれていません)、`eh3d-project` が `the file holds a private key` と返します。EH3D-COMMON がこれを区別できるようになるまで、実際のイメージを含むパッケージは作れません。それ以外の流れは架空のイメージで実行しました。

イメージは指定したリリースのものなので、その後の `main` の変更はパッケージに含まれません。`verify` の手順はフラッシュにファイルが入っていることを示すだけです。イメージの署名は同梱されますが、ケーブルでの書き込みでは検証されません。配線は [WIRING_AND_FLASHING_jpn.md](WIRING_AND_FLASHING_jpn.md) にあります。
