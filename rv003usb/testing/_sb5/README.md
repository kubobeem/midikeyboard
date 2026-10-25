# demo_midi_13key — UIAPduino 13鍵光学 MIDIキーボード

cnlohr/rv003usb の `testing/demo_midi` を拡張したもの。配線は `D:\code\midi-keyboard\wiring.md` を参照。

## ビルドと書き込み(Windows ネイティブ)

実測環境: MSYS2(winget で導入) + `mingw-w64-ucrt-x86_64-riscv64-unknown-elf-gcc`。

```bash
# アプリ(MSYS2 UCRT64 shell)
pacman -S make mingw-w64-ucrt-x86_64-riscv64-unknown-elf-gcc

cd testing/demo_midi_13key
make            # → demo_midi_13key.bin (実測 3,036B / RAM 668B)
```

## 書き込み(Windows 実測手順)

**注意**: ch32fun 付属の minichlink(Makefile が自動起動するもの)は Windows では実機を掴めず
`Could not initialize any supported programmers` で落ちる(UIAPduino標準動作はUIAPフォークのみ成功を確認済み)。UIAPduino 純正を使う。

```powershell
# 書き込み待機モードにする: **挿したままリセットボタンを1回押して離す**(実測最短手順)
# または: USBを抜く → リセット押したまま挿す → すぐ離す
# (待機モード = VID_1209/PID_B803「HID準拠デバイス」。この状態から焼く)
& "$env:LOCALAPPDATA\Arduino15\packages\UIAP\tools\minichlink-2982dfd\1.0.0\minichlink.exe" `
  -w demo_midi_13key.bin flash -b
# → "Image written. Booting." が出れば成功
```

焼いた直後は OS が古い列挙(B803)を掴み続けたり列挙が過渡期になることがある。
**USB を抜き差し(リセットは押さない)** し、数十秒待つとアプリが起動する:

```powershell
# 検証: アプリ起動の証拠(下2行が並べばOK)
Get-PnpDevice -PresentOnly | Where-Object { $_.DeviceID -match 'PID_E003' } | Select-Object Status, FriendlyName
Get-PnpDevice -Class MEDIA -PresentOnly | Where-Object FriendlyName -like 'UIAPduino*'   # MIDI ドライバのバインド確認
# → "UIAPduino 13key Optical MIDI" が VID_1209/PID_E003 で OK なら稼働中
```

## 動作確認

1. 書き込み後、普段どおり USB 接続(書き込み待機モードからは離すだけでよい)
2. Chrome/Edge で https://www.midimonitor.com/ (Web MIDI 対応モニタ) を開く
3. 「Input」に **UIAPduino 13key Optical MIDI** が現れる
4. 鍵のパドルを検知面に近づけ(または押し込め)ると Note On/Off が表示される

## 調整ポイント

| 定数 | 場所 | 効果 |
|---|---|---|
| `SETTLE_US` | demo_midi_13key.c | 行点灯後の整定待ち。150〜400µs で調整 |
| `keyOffset[16]` | demo_midi_13key.c | セル→半音の対応(配線に合わせて書き換え) |
| `VELOCITY` | demo_midi_13key.c | 固定ベロシティ(0x7f=127) |
| `OCTAVE_MIN/MAX` | demo_midi_13key.c | オクターブボタンの範囲 |

設定変更後は `make clean` → `make`(usb_config.h 変更時は必須)。

## 診断ファーム `../demo_diag/`

動かないときの切り分け用。書き込みは `minichlink -w demo_diag.bin flash -b`。

- **挙動**: 250ループごとに note 24(C1) の Note On/Off を交互送信(デバイス→PC経路の検証)。
  列にLowを検出したら LED 固定点灯、無ければ約0.25s間隔の心拍点滅。
- **PC1(silk"3") を固定Low出力(疑似GND)にする**: シルク **「3」と「5」の穴をクリップやピンセットで
  ブリッジ**  すると鍵検知が発火するはず(シルク番号の解読無しでチェック可能)。
- 復帰は本家 README 手順で `demo_midi_13key.bin` を焼き直す。
