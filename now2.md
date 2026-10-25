# now2.md — 現在の作業状態(引き継ぎノート)
旧 `now.md` は10/25までの歴史(読み返すのは詳細が必要な時だけでよい)。続きはこのファイル。
更新日時: 2026-10-25 夜
プロジェクト: 光学式13鍵 USB-MIDI キーボード(UIAPduino CH32V003 + LBR-123F ×13)
仕様: 1オクターブ/DWA演奏/全鍵同時/ベロシティ127/オクターブUP・DOWN/MIDI-INでLED/ch1

## バックアップ(2026-10-25完了)
- **GitHub: https://github.com/kubobeem/midikeyboard.git branch main / commit d7611cc / 1161ファイル**
- 今後のファイル追加・改名は、適宜このリポジトリへ再push(pushは一時コピー先で行う方式。knowhow.md §9参照)
- `D:\code\midi-keyboard` 自体はgit初期化していない(rv003usb内部の.gitは無傷)

## 現在状態
- **基板: v9穴ファインダー(3136B)書込済み・稼働中**(10/24 13:39 VERIFY OK)。ファーム側は手入れ不要。
- **接触問題は解決済み**: 細芯線を穴に通して裏で曲げて寝かせる方式で「5」↔「2」導通確定(note50 171/171常時ON)。
- **ブレッドボードをハブにしたセンサ1個ベンチテストが次のタスク**(↓手順)。
- 観測は **WinMM一択**(Playwright/Web MIDIは死んでいる): `midiin_test.exe 秒数` → 全件が `midiin_cap.txt` へ。

## タクトスイッチ = 購入不要(10/25確定)
- 家に4本足タイプを発見。組立(wiring.md §6)まで触らない。
- 注意: **足が2本ずつ内部接続で向きがある** → 取り付け時、ピンで触って「離れた対がつながる向き」を確認。

## 残る購入品
- **NPN(2SC1815/S8050)×4** — LED行駆動スイッチ
- **220Ω(赤赤茶金)×13** — LED電流制限(手元は1kΩ=茶黒赤金のみ。センサ単体テストには十分)
- **はんだごて+はんだ** — 最後の1セッションで使用(ユーザーは胚前は使わない方針)

## センサ1個ベンチテスト(次の一手・はんだ/買い物不要)
1. 「5」「2」の旧テストワイヤ撤去
2. ブレッドボード経由配線: 列V=基板5V←ジャンパ/列A=1kΩ"</"跨ぎ→LED-A/列G=GND←ジャンパ→LED-KとPT-E/列C=基板「5」←ジャンパ→PT-C
3. 判定: スマホカメラでIR発光確認(見えなければ基板5V系シルク: VCC/RAW/5Vへ見よう) → 白い紙をセンサ前1〜2mm → **note50(32)がON/OFF = センサOK**
4. 反応弱ければ1kΩを並列追加(→約7.2mA、2本で約10.8mA)
5. 触らない: 「11」(PD1=SWIOデバッグ線)と「7」

## 確定事項(絶対に忘れるな)
- **PD7は二度と触らない**(v4/v5凍結実績。PD7=IR行2+BOOTストラップ)
- **funPinModeバグ**: PC7/PD7設定が捨てられる → `pinMode_cfgr()`(CFGLR直操作)を使う
- **ピンコード**: PA=0x0X / PC=0x2X / PD=0x3X(0x1X=GPIOB非存在=アーティファクト源)
- **v9デコード**: note=48+2i。i=0..10=PC2/PC3/PC4/PC5/PC6/PC7/PD0/PD2/PD6/PA1*/PA2*(*/=誤コード0x11/0x12で無効)。正ならPA1=0x01/PA2=0x02
- **書込**: flash_verify.ps1は同時1本厳禁。"Failed to erase sector"→クリーンPOR(15〜20秒抜き→ボタン押しながら挿す)。検証後はボタンなしで抜挿。B803滞留→ボタンなし挿し直し。デバイス不在→別ポート直刺しも試す
- **5Vデフォルトのまま**(3.3V化不要。wiring.md §0訂正済み)

## 本日やったこと(10/25)
- now.md: タクトスイッチ家発見を追記 → now2.mdを新設し旧now.mdは歴史保管に
- 不要ファイルを `_archive\` へ退避( Diagnosticスクリプト・逆アセ・bootloader調査・webmidi-test.html 等)
- 知識 = `knowhow.md` に室外化(他agent実行可能な形)
- wiring作業手順の指示は wiring.md §0〜§9 + knowhow.md のまま

## ファイルマップ(このフォルダ)
- `wiring.md` — 配線マスター(§0〜§9このファイルを参照すると全部わかる)
- `now.md` — 10/25までの歴史 / `now2.md` — 現在
- `knowhow.md` — 再利用ナレッジ(build/flash/観測/接触テク/ピンコード/バックアップ手順)
- `flash_verify.ps1`(+.log) / `midiin_test.exe`(+.cs) / `midiin_cap.txt`(実行前に削除可) / `_readback.bin` / `usbpcap_backup.txt`
- `_archive\` — 用済み(診断スクリプト群・旧診断log・逆アセ・リサーチCソース)
- `rv003usb\testing\_sb5\` — v9ソース+bin / `rv003usb\testing\demo_midi_13key\` — 本番ファーム(3320B VERIFY済み)

## Next Move(基本そのまま)
1. **センサ1個ベンチテスト** — 結果はnow2.mdに記録
2. OKなら残り12個の実装手順を教材化 → はんだ1セッション(NPN/220Ω/ごて到着待ち)
3. 本番ファーム焼き → 13鍵テスト(SETTLE_US/keyOffset調整はwiring.md §7)
4. PA1/PA2 probeのv10はPA1/PA2行接続後だけでよい
