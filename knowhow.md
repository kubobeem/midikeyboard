# knowhow.md — CH32V003/rv003usb MIDIキーボード・再利用ナレッジ
目的: 別のagentがこのプロジェクトを**そのまま実行**できる形で、手順・注意を集約。状態はnow2.md、配線はwiring.md。
更新: 2026-10-25

## 0. このプロジェクトの構成
- ハード: UIAPduino Pro Micro(CH32V003F4) + LBR-123F反射型フォトセンサ×13
- ファーム: ch32fun + rv003usb。本番=`rv003usb\testing\demo_midi_13key\demo_midi_13key.bin`(3320B VERIFY済み)
- 診断ファーム: `rv003usb\testing\_sb5\demo_midi_13key.bin`(3136B, v9穴ファインダー=現状基板に焼いてある)

## 1. ビルド(必須PATH)
```powershell
$env:PATH="$env:LOCALAPPDATA\xpack-riscv-none-elf-gcc\14.2.0-3\bin;C:\msys64\usr\bin;$env:PATH"
make PREFIX=riscv-none-elf build        # 謎エラー時は make clean 先行
```
- `make`単体はriscv64-elf-gccを探して失敗する。必ずPREFIX指定。
- `make flash`は失敗する(プログラマ自動検出) → 書込みはflash_verify.ps1で。

## 2. 書込み/検証(flash_verify.ps1)
```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File D:\code\midi-keyboard\flash_verify.ps1 -Bin <binパス> -WaitSec 900
```
- **同時1本厳禁**(HID競合 → "Flash is not unlocked")。flash_watch系との併用も禁止。
- ユーザーの手順: USBを抜く → **ボタン(PD7)押したまま挿す** → 3秒後に離す → スクリプト待ち受け。
- VERIFY成功後は**ボタン押さずに抜・挿**でアプリ起動。
- **"Failed to erase sector" → クリーンPOR**: 15〜20秒間抜いてから、ボタン押しながら挿す(解決実績多数)。
- **B803滞留**(ブートローダのみにPnP滞在) → 「ボタンを押さずに挿し直し」をユーザーへ。
- **デバイスすら出ない** → (実績)PCI VEN_1022系コントローラError → **別USBポート直刺し**で復帰。
- 最良接続先: **ASM107xハブ配下**、次点で1639コントローラ。実装説明はnow.md §3。

## 3. MIDI観測(WinMM一択)
- `D:\code\midi-keyboard\midiin_test.exe <秒数>` で実行 → 終了時に全件を `midiin_cap.txt へ書き出し。
- **起動は `$out = .\midiin_test.exe 12` 形式**。`| Select-Object -First N` パイプ起動はexeを早殺し( Constitutional: capファイルが出ない)。
- 実行前に `Get-PnpDevice -PresentOnly | ? { $_.InstanceId -like "*VID_1209*" }` で列挙確認。
- "name match failed, falling back to device 0" は無害(名前文字化けだけでmidiInOpen成功)。
- Playwright/Web MIDIは本根(現在死んでいる)。webmidiは `_archive\webmidi-test.html` に退避。

## 4. 接触テスト技術(はんだなし・実証済み)
- **スルーホールへの「放置挿入」は全滅**(素差し/0.64mmオスピン強押し/60秒圧力/全穴スイープ×3、反応ゼロ)。
- **実証済み手法①**: 細芯線をスルーホールに**通して裏で曲げて寝かせる** → 「5」↔「2」でnote50=常時ON(171/171)が取れた。
- **実証済み手法②**: ブレッドボードをハブにし、**オスオスジャンパ+ブレッドボード列のバネ+ワニクリップ**の組み合わせでパッドと接続。
- 両者併用で13個全部の接続が可能。

## 5. CH32V003 GPIO・ピンコード(実測確定)
- コード表: **PA=0x0X / PC=0x2X / PD=0x3X**。0x1X(GPIOB)は**チップに存在しない**。
- **funPinModeバグ**: `(pin&0x8)>>3`計算でCFGHR(003に非存在)を叩く → PC7(0x27)/PD7設定が捨てられる。回避はCFGLR直操作(`pinMode_cfgr()`, _sb5ソース参照)。
- 公式マップ(variants/CH32V00x/CH32V003F4/variant_CH32V003F4.h): 2=PC0(LED)/3=PC1/4=PC2/**5=PC3**/7=PC5/8=PC6/9=PC7/10=PD0/11=PD1(SWIO,触らない)/17=PD7/A0=PA2/A1=PA1/A2=PC4/A3=PD2/A4=PD3(D+)/A5=PD5(DPU)/A6=PD6/A7=PD4(D-)
- **PD7の禁止事項**: IR行2駆動+BOOTストラップ用途のため触るとループ凍結(v4/v5実績)。命令ローレベルの検証もNG。

## 6. 読み取りの信頼ルール
- **残留電荷誤検知**: 出力→入力切直後の読みは直前状態が残る(proxopath様偽信号)。真の外部Low判定は**プルアップ+100〜200µs settle**。
- v9デコード: note=48+2i、i順にPC2/PC3/PC4/PC5/PC6/PC7/PD0/PD2/PD6及び(誤コードの)PA1/PA2。正コードはPA1=0x01/PA2=0x02。
- ON(0x7F)=外部Low / OFF(0x00)=High放出。

## 7. 電圧/電流(確定値)
- **5V USB電源デフォルトのまま**「🔧→OK(3.3V化不要):
  - CH32V003 = 2.7〜5.5V動作 / LBR-123F C-E間30V許容(5Vプルアップは余裕) / 回路上LED逆バイアス発生せず
  - LED電流: 5V時 (5−1.4)/220Ω ≒ **16mA/鍵**。1行4鍵=約64mA → **NPN×4で行駆動**設計
  - NPN回路: LEDカソード→NPNコレクタ、エミッタ→GND、ベース←行GPIO(1kΩ経由)
  - 全行束ねず**必ず1行だけ点灯**(ファーム制御)
- LBR-123Fデータシート: https://akizukidenshi.com/goodsaffix/lbr-123f.pdf (順電圧1.4V/応答20µs/暗電流100nA)

## 8. タクトスイッチ(オクターブUp/Down用, PD2/PD6)
- 4本足タイプは**足が2本ずつ内部接続**の向きあり → 取付時、ピンで離れた対がつながる向きを確認(導通テスト)。
- ファームに組み込み済み。省略するならファームからoctaveボタン処理の削除が要る。

## 9. GitHubバックアップ(実行済みの再現手順)
- リポジトリ: https://github.com/kubobeem/midikeyboard.git (branch main)
- **D:\code\midi-keyboardはgit初期化しないまま**(rv003usb/.git embed問題回避):
```powershell
$src='D:\code\midi-keyboard'; $work="$env:TEMP\opencode\mk_backup"
robocopy $src $work /E /R:1 /W:1 /NFL /NDL /NJH /NJS /MT:8   # nul等予約名はrobocopyが扱える
Move-Item "$work\rv003usb\.git" "$env:TEMP\opencode\rv003usb_dotgit"   # 組込みrepoを退避
git -C $work init -b main; git -C $work add -A
git -C $work -c user.name='kubobeem' -c user.email='kubobeem@users.noreply.github.com' commit -m 'backup <日付>'
git -C $work remote add origin https://github.com/kubobeem/midikeyboard.git; git -C $work push -u origin main
# 片付けはrobocopy /MIR empty → Remove-Item (nul含む削除)
```
- 既知: Windows予約名(`nul`等)のファイルはgitがindexできず除外される。価値がないゴミなので放置でOK。
- rv003usb内側の.git履歴はアップされない(ファイル本体は全部入る)。

## 10. トラブル早見
| 症状 | 対処 |
|---|---|
| midiIn devices = 0 | B803滞留→ボタンなし挿直 / 完全不在→別ポート直刺し |
| Failed to erase sector | クリーンPOR(15〜20秒脱着) |
| Flash is not unlocked | flash系スクリプトの二重起動 |
| どの鍵も反応なし | IR発光(スマホカメラ)→220Ω/極性→列HIGH確認(wiring.md §7) |
| 特定鍵だけ無反応 | そのセルのLED/PT極性 or 接触(§4の手法) |
| 押してないのに鳴り続け | 遮光バッフル不足/SETTLE_US上げ/10kΩプルアップ(wiring.md §7) |
| 反応が逆 | scan_matrixの`!funDigitalRead`を反転 |
