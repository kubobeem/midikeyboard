# now.md — 現在の作業状態(セッション引継ぎ用)

更新日時: 2026-10-25
プロジェクト: 光学式13鍵 USB-MIDI キーボード
ハード: UIAPduino Pro Micro CH32V003 V1.4 + LBR-123F(反射型フォトセンサ)×13
ソフト: ch32fun + rv003usb
作業ディレクトリ: `D:\code\midi-keyboard`

---

## 0. 現在状態 (2026-10-24) — ※§1〜§10は10/21までの史実

**全体像: PC⇔デバイス双方のUSB/MIDI・GPIO読み取り経路は全部検証済み。残る唯一のブロッカー = 物理接触(はんだが手元にない)。**

### ボード現在状態
- **v9穴ファインダー(3136B)書込済み・稼働中**(10/24 13:39 VERIFY OK)。11ピンを順繰り(≈8ms/ピン)でプルアップ+Delay_Us(200) settle→読み、note 48+2i で報告(ON=外部Low検知 / OFF=High)。ファーム側は手入れ不要。
- v9ソース/bin: `rv003usb\testing\_sb5\demo_midi_13key.c` / `.bin`
- 本番ファーム: `rv003usb\testing\demo_midi_13key\demo_midi_13key.bin`(3320B, VERIFY済み、13:29に焼いたが診断継続のためv8→v9へ戻し済み)
- ワイヤ(オスピン2本)が「5」「2」に挿したまま(接触しないので無害)。

### 観測手段 = WinMM(Playwright/Web MIDIは復旧未)
- `midiin_test.exe 秒数` → 終了後に全件を `midiin_cap.txt` へ書き出し(改造済み)。
- **起動は `$out = .\midiin_test.exe 12` 形式**。`| Select-Object -First N` でパイプ起動するとexeを早殺ししてcapファイルが出ないので厳禁。
- 実行前にデバイス列挙確認(Get-PnpDevice VID_1209)。`midiIn devices = 0`なら: B803滞留→**ボタンなし**挿し直し依頼 / 完全不在→(10/24実績)PCI VEN_1022系コントローラErrorが原因のことがある→**別USBポート直刺し**で解決。
- "name match failed, falling back to device 0" は無害(デバイス0=本物、名前の文字化けだけ)。

### 確定事実(全部実機データあり)
- **PD7は二度と触らない**: v4(PD7入力PUPD)/v5(PD7浮遊読み)はループが起動2〜4秒で凍結。v6(PD7撤去)は24h安定。PD7 = IR行2ドライブ+BOOTストラップピン。
- **funPinModeバグ**: `(pin&0x8)>>3` がCFGHR(V003非存在)を叩く→PC7(0x27)/PD7の設定が捨てられる。v9の `pinMode_cfgr()`(CFGLR直操作)で回避確定。
- **ピンコード = PA=0x0X / PC=0x2X / PD=0x3X**(GpioOf=GPIOA_BASE+0x400*(pin>>4))。**0x1X=GPIOB非存在→v9のnote66/68(PA1/PA2, 誤コード0x11/0x12指定)は"常時ON"するが実ピン反応ではなくレジスタ読みアーティファクト**。正コードはPA1=0x01/PA2=0x02。0x2X(PC)/0x3X(PD)はv8/v9で実測OK。
- **読み取りプリミティブ正常**(v7/v8): PC5出力High→読み1 ✓/PC3出力Low→読み0 ✓。
- **プルアップ/プルダウン正常**(v8): PD6 PUPD+ODR1→High ✓/ODR0→Low ✓。
- **残留電荷誤検知**: 出力→入力の切替直後の読みは直前レベルが残る(v7のnote44-low疑似陽性)。真の外部Lowはプルアップ+100-200µs settleで判定。
- **公式ピン当て確定**(variants/CH32V00x/CH32V003F4/variant_CH32V003F4.h): 2=PC0(内蔵LED) / 3=PC1 / 4=PC2 / **5=PC3** / 7=PC5 / 8=PC6 / 9=PC7 / 10=PD0 / 11=PD1 / 17=PD7 / A0=PA2 / A1=PA1 / A2=PC4 / A3=PD2 / A4=PD3(D+) / A5=PD5(DPU) / A6=PD6 / A7=PD4(D-)。

### 物理ブロッカー(火口)
- スルーホールにはんだなし素差し=**接触ゼロで一貫**: 被覆芯線×2種・0.64mmオスピン強押し・折り曲げ固化再挿入・両端60秒圧力ホールド・全穴スイープ(v9 90秒+60秒+12秒) — **全ピン一つも反応なし**。"5"(PC3)↔"2"(PC0-low)の直結すらPC3に届かない=ファームでもマップでもなく接触そのもの。
- READMEの診断法も「クリップやピンセットでブリッジ」=圧力接触想定だが実機で不成立確認済み。

### v9現在の期待値(空基板)デコード表
| ノート(hex) | ピン | 値 |
|---|---|---|
| 48(30) | PC2 | OFF(High) |
| 50(32) | PC3 | OFF ← **はんだテストでONになれば導通確定** |
| 52(34) | PC4 | OFF |
| 54(36) | PC5 | OFF |
| 56(38) | PC6 | OFF |
| 58(3A) | PC7 | OFF(pinMode_cfgrで設定) |
| 60(3C) | PD0 | OFF |
| 62(3E) | PD2 | OFF |
| 64(40) | PD6 | OFF |
| 66(42) | PA1 | **無効データ(誤コード・無視)** |
| 68(44) | PA2 | **無効データ(誤コード・無視)** |

### はんだ到着後の手順
1. **テスト導通**: 「5」⇔「2」にテストワイヤをはんだ → WinMM 12秒 → **note50(hex 32)がON=導通確定**(v9のまま判断可)。
2. **組立 = wiring.md §0〜§9**。最初に**§0の電圧ジャンプパッド 3.3V化**(フォトトランジスタVCEOвей, 必須)。NPN 4本+220Ω 13本+1kΩ 4本、LBR-123Fの極性は§5参照。
3. 組立後は本番famille(3320B)焼いて13鍵テスト(SETTLE_US/keyOffset調整はwiring.md §7トラブル参照)。
4. (任意) v9のPA1/PA2を正コード0x01/0x02にしたv10 = PA1/PA2行接続後の確認に必要になった時だけ。

### 環境小物
- ディスプレイタイムアウト10分(powercfg AC=600設定済み、ユーザー依頼)。
- flash_verify.ps1: 同時1本厳禁。"Failed to erase sector"→クリーンPOR(15-20s脱着→ボタン押し挿入)で解決実績。検証通過後は**ボタンなし**脱着でアプリ起動。B803滞留→ボタンなし挿し直し。

### 2026-10-24 午後追記 — 接触問題は解決した
- **導通確定(14:30頃)**: 細芯線を穴に**通して裏で曲げて寝かせる**方式で「5」↔「2」の接触成功。v9 note50(PC3)が常時ON(171/171)。はんだなしの全実験ゼロ接触はこの手法で初めて突破。
- wiring.md §0を訂正: **3.3Vジャンパ = 不要**(LBR-123F C-E 30V/LED逆5V 当回路上逆バイアスなし/CH32V003 2.7-5.5V)→ 5Vデフォルトのまま。
- 残る購入品: NPN(2SC1815/S8050)×4 + 220Ω×13(赤赤茶金; 手元は1kΩ=茶黒赤金のみ確認)+ タクト×2 + ごて/はんだ。
- **電子工作済みとして始められる: センサ1個ベンチテスト(はんだ不要)**: ①旧テストワイヤ撤去 ②LBRの足に細ワイヤをねじ付け: LED-A→5V穴/LED-K→1kΩ→GND穴/PT-C→「5」穴/PT-E→GND穴 ③v9のまま: 白面をセンサに近づけるとnote50(32)がON、離すとOFF = センサ動作確定。弱ければ1kΩを並列追加(→7.2mA、→10.8mA)。IR点灯はスマホカメラで見える。

### 2026-10-25 追記 — タクトスイッチは家にあった
- **タクトスイッチ = 追加購入不要**(家に4本足タイプを発見)。組立(§6)まで触らない。
- 注意: 4本足タクトは**足が2本ずつ内部接続**で向きがある → 取り付け時に導通確認(ピンで2足をなぞって、離れた対がつながる向きを見る)。
- **残る購入品はこれだけ**: NPN(2SC1815/S8050)×4 + 220Ω(赤赤茶金)×13 + はんだごて/はんだ。
- 次の一手は不変: **センサ1個ベンチテスト**(↓の2026-10-24午後追記の手順そのまま)。

---

## 1. ゴール

13鍵(1オクターブ)の光学式キーボードを USB-MIDI デバイスとして完成させる。
仕様は `D:\code\midi-keyboard-spec.md`、ピン配置は `D:\code\midi-keyboard\wiring.md`。

- 鍵: PC3/5/6/7 = 列(入力), PD0/PD7/PA1/PA2 = 行(駆動)
- LED: PC0 (ブートローダの BOOTLOADER_LED_PIN も PC0)
- オクターブUp/Down: PD6 / PD2
- ベロシティ固定127、チャンネル1、全鍵同時検知
- MIDI-IN受信時にLED表示

## 2. 今一番の未解決点(ブロッカー)

**デバイス→PC への MIDI データ到達が一度も確認できていない。**
(ホスト→デバイス方向も未確認だが、まずIN方向が優先)

### 経緯

| 日時 | やったこと | 結果 |
|---|---|---|
| 10/19 19:02 | 本番ファーム `demo_midi_13key` 起動 | **E003 として認識成功**(唯一の成功例) |
| 10/19 19:05 | テスト用 `demo_ping` (最小、Delay_Ms使用) 焼成・VERIFY OK | アプリ起動後、**USBノードが一切出ない** |
| 10/19 19:51 | 同じく demo_ping 焼成・VERIFY OK | 同上(起動しない) |
| 10/21 18:14 | `demo_ping2` (本番+0.5秒ping) 焼成・VERIFY OK | B803のまま。抜き差し後も出ず |
| 10/21 18:20 | `demo_ping2` 焼成・VERIFY OK | B803のまま。抜き差し→`VID_0000` ディスクリプタ要求失敗 |
| 10/21 18:26 | `-b` でブート | 以後、基板が一度もUSBに出てこない |

### 現在判っていること

- **書き込み自体は安定して成功している**(読み戻し照合で VERIFY OK 複数回)。
  → Flash の内容は正しい。
- **ブートローダ(B803, ロースピードUSB HID)は安定して列挙する。**
- **アプリ(E003, フルスピード MIDI)が列挙したのは1回だけ。** それ以外は
  - `VID_0000&PID_0002` = CM_PROB_FAILED_POST_START("Device Descriptor Request Failed")、または
  - ノードが一切出ない(D+ のプルアップが行われていないレベル)
- `-b`(boot コマンド)を送ってもブートローダに留まることが多い(BOOTLOADER_TIMEOUT_USB=0 のため)。
  物理的な抜き差しが必要。
- **重要な観察(ユーザー報告)**: ハブ経由で書き込み時はオレンジの小さいLED(PC0)が1秒間隔で点滅していたが、
  今は**まったく光っていない**。→ アプリが LED ループまで届いていない(起動直後にハードフォルト/暴走の疑い)。
  ブートローダの LED 点滅(書き込み中)も消えている。

### 疑わしい原因(優先順)

1. **アプリファームの暴走/ハング**(起動直後に落ちる)。
   - `demo_midi_13key.c` の `setup_ports()` で **PD7(=NRST) を GPIO 出力として使っている**点が要調査。
     NRST が有効なままだと異常動作の可能性。オプションバイトの NRST 無効化が済んでいるか要確認。
   - `scan_matrix()` / `Delay_Us(SETTLE_US)` の使用も要注意。
   - `demo_ping`(Delay_Ms 版)と `demo_ping2`(ping 追加版)の両方が失敗しており、
     「私が追加したコード」共通の何かが原因の可能性。逆に `demo_midi_13key` 単体をもう一度焼いて
     列挙するかで切り分けられる(それで列挙すれば ping/ping2 が悪い)。
2. **USB コントローラ/ポートの相性**(下記「ポート実績」参照)。
3. 基板側の USB コネクタ・はんだの接触不良(断続的に全く見えなくなる時期がある)。

## 3. ポート/コントローラ実績(10/21時点の実測)

| 経路 | コントローラ | ブートローダ書き込み | アプリ列挙 |
|---|---|---|---|
| ASM107x ハブ (VID_174C&PID_2074) 配下 | 1639 / `4&12c9051d&0&0341` | **成功3/3** | まだ試していない(18:14,18:20 は書き込み成功後 `-b` で消えた) |
| 05E3 ハブ ("USB2.0 Hub", VID_05E3&PID_0610) 配下 | 43EE / `4&75a1e93&0&0011` | 成功 | **失敗**(VID_0000, ディスクリプタ要求失敗) |
| 43EE のルートポート直挿し | 43EE | **失敗**(`Could not setup interface` / hid feature report 失敗) | — |

- ルートハブ: `5&2BE0F2D4`(1639 0341)、`5&5559F`(43EE)、`5&8DF5077`(1639 0441)
- 1639/0341 コントローラは過去2回 `CM_PROB_FAILED_POST_START` で消失。再起動で復旧。
  基板挿入との因果は未確定。
- **結論: 基板は ASM107x ハブ配下のポートに挿すのが最も安定。**

## 4. 実施済みの対処(副作用あり)

- **USBPcap を USB デバイスクラスの UpperFilters から削除**(原因ではなかった)。
  - 元の値は `D:\code\midi-keyboard\usbpcap_backup.txt` に保存済み。
  - `UpperFilters` は現在空。戻す場合は `USBPcap` を MultiString で再設定。
  - USBPcap サービス自体は無効化済み。
- **VMware hcmon サービスを停止・無効化**(誤って一緒にやった。USBPcapのものではなかった)。
  - VMware で USB パススルーを使う場合は `sc config hcmon start= demand` 等で復活させる。
- xHCI コントローラ不調時の復旧は **OS 再起動**(デバイスマネージャの再起動はUACが必要なため避けた)。

## 5. ビルド・書き込み手順(確立済み)

### ビルド
```powershell
$env:PATH = "C:\Users\tanak\AppData\Local\Arduino15\packages\UIAP\tools\riscv-none-embed-gcc\8.2.0\bin;C:\msys64\usr\bin;$env:PATH"
cd D:\code\midi-keyboard\rv003usb\testing\demo_ping2
make PREFIX=riscv-none-embed
```
- `make` 単体は riscv64-elf-gcc が無くて失敗するので必ず PREFIX 指定。
- `make flash` も失敗する(プログラマ自動検出のため)ので、書き込みは手動 minichlink。

### 書き込み(検証付き)
```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File D:\code\midi-keyboard\flash_verify.ps1 `
  -Bin "D:\code\midi-keyboard\rv003usb\testing\demo_ping2\demo_ping2.bin" -WaitSec 900
```
- 動作: B803 待ち → 書き込み → 読み戻し → バイト照合 → `-b` で起動。
- ログ: `D:\code\midi-keyboard\flash_verify.log`
- **書き込み手順(手動)**: ①USBを抜く ②基板のボタン(PD7)を押したまま挿す ③3秒後に離す ④スクリプトが検知して書き込む
- **書き込み後は B803 に留まるので、ボタンを押さずに USB を抜き差しする**とアプリが起動する。
- `flash_loop.ps1` と手動 minichlink の同時実行は HID 競合を起こすので厳禁(必ず1本だけ)。

### 書き込みツール
`C:\Users\tanak\AppData\Local\Arduino15\packages\UIAP\tools\minichlink-2982dfd\1.0.0\minichlink.exe`
- 接続: `minichlink -C b803boot -i`
- `-c 0x1209b803` はシリアルポート扱いになり失敗する。
- ケーブル相性があり、adb で使えたケーブルが確実。

## 6. ファームの現状

| ファーム | サイズ | 用途 | 状態 |
|---|---|---|---|
| `rv003usb/testing/demo_midi_13key/` | 3316B | **本番**(13鍵スキャン+MIDI) | 10/17 ビルド。E003 列挙実績あり |
| `rv003usb/testing/demo_ping2/` | 3468B | 本番 + 0.5秒ごとに note24 On/Off を送る | **現状書き込み済み**。VERIFY OK。列挙未確認 |
| `rv003usb/testing/demo_ping/` | 2624B | 最小 ping(Delay_Ms 使用) | 列挙しなかった |
| `rv003usb/testing/demo_diag/` | 3640B | LED診断+カウンタ | 列挙しなかった |
| `rv003usb/testing/demo_midi/` | — | 上流サンプル(VID 1209:PID E003) | 未使用 |

- ブートローダ: `rv003usb/bootloader_v006/`、`BOOTLOADER_BTN_PIN PD7` / `BOOTLOADER_LED_PIN PC0`。
  `BOOTLOADER_TIMEOUT_USB 0`(USB検出後は無期限待機)。
- ユーザー操作でブートローダに入る: `reboot_to_bootloader()`(CC#20 v0x5A)は
  **PINRSTF がないとブートローダが起動しない**ため、ソフトリブートでは B803 に滞在できない。

## 7. 次のアクション(優先順)

1. **`demo_midi_13key` をもう一度焼いて、E003 として列挙するか確認**(切り分けの基本)。
   - 列挙する → `demo_ping2`/`demo_ping` の追加コードが原因
   - 列挙しない → ハード/タイミング/オプションバイト問題
2. **PD7(NRST) を GPIO として使うことの安全性を確認**。
   - オプションバイトで NRST 無効化が済んでいるか、`minichlink -i` の USER/RDPR 値で確認。
   - `08f7/5aa5` と出ている(読み出し保護なし)。
3. アプリ起動直後の暴行を疑う場合は `usb_setup()` の直前/直後に LED を点滅させる
   プログレス表示を入れて、どこで止まっているか特定する。
4. E003 で列挙したら:
   - `D:\code\midi-keyboard\midiin_test.exe`(WinMM 受信テスト)で note24 が届くか確認
   - `python -m http.server 8765 --directory D:\code\midi-keyboard` を起動し、
     `http://localhost:8765/webmidi-test.html` を Playwright で開いて「MIDI開始」→ IN ログ確認
5. 到達が確認できたら:
   - `wiring.md` に沿って実配線
   - `SETTLE_US` / `keyOffset` の調整
   - 13鍵同時押しテスト
   - STL/ダンボールのシャーシ製作

## 8. 主要ファイル一覧

- `flash_verify.ps1` / `flash_verify.log` … 検証付き書き込み
- `flash_loop.ps1` / `flash_loop.log` … ポーリング書き込み(競合注意)
- `usb_watch.ps1` / `usb_watch.log` … USB PnP 監視
- `wait_usb.ps1` … 指定 VID/PID 出現待ち
- `midiin_test.cs` / `midiin_test.exe` … WinMM 独立受信テスト
- `webmidi-test.html` … Web MIDI テストページ
- `wiring.md` … ピン配置表
- `../midi-keyboard-spec.md` … 全体仕様(BOM/手順)
- `disable_usbpcap.ps1` / `disable_usbpcap.log` / `usbpcap_backup.txt` … USBPcap 削除の記録

## 9. 環境メモ

- Windows 11 (26100)、AMD チップセット。USB コントローラは 43EE / 1639 ×2。
- Windows MIDI 2.0 サービス(`midisrv`)稼働中。WinMM の midiIn デバイス名は文字化けで空表示だが `midiInOpen` は成功する。
- Playwright の `file://` はブロックされるので Web MIDI テストは http.server 経由。
- ユーザーは UAC 連発を嫌う。昇格要求は最小限に。
- 会話上の経緯: ポート変更を勧めたが実は関係なかった(ASM107x が正解)。
  これらの履歴は `flash_verify.log` / `usb_watch.log` に記録が残っている。
---

## 10. 2026-10-21 21:30 追記 — 本日の決定的事実と次の一手

### 10.1 今日の決定的事実

| 試験 | 結果 |
|---|---|
| ORIG(旧3316B)再焼付け → 抜き差し | **E003 列挙成功** (2回) |
| 同一ソースの新ビルド (3360B) を焼く | **VID_0000 失敗** |
| LED点滅診断版 demo_ledon (3424B) を焼く | **VID_0000 失敗** |
| WebMIDI/WinMM: プロマイクの「5」(PC3)↔GND 短絡 | **IN 0件 / LED無反応** |
| WebMIDI OUT: note60 (C4) を PC→デバイスへ5回送信 | **LED無反応** |

⇒ **ORIG の列挙は安定。しかし ORIG 上で "メインループ生存" を示すイベント(LED点滅 / keyEvent)は一切観測されていない。**
⇒ usb_setup とメインループのどちらかでフリーズしている可能性が高い。
(3316B の内容は今日確認済みで PLL/クロック設定に新旧の差なし。そして **旧BINには今日再燃焼したm.JWTも疑わしい状態で, 旧BINのループが動いている証拠はまだ取得できていない**)

### 10.2 ビルド再現のフォレンジック(未解決: 旧BINの再現ができない)
- 同じソース(gitクリーン) + 同じ make + 同じ gcc 8.2.0(パッケージ単一)で **3316B → 3360B(+44B)しか出ない**。
- ハフラレ bryt темы 向け soフォレンジックス:
  - ch32fun.mk の clean は .o を消さない → 10/17 時点の .o は見繕い不可? — 実測: .o は全消えており Makefile のリンク行は1パス gcc(単一コマンド)であることを make -n で確認。
  - 10/17 13:13 の demo_midi.map(残ってる): .init 0xa0/handle_reset=0x170/.flto の在り方(ltrans0)。今日の _sb2 再ビルドは handle_reset=0x760。
  - **旧BINの jal=0x120 = handle_reset は 0x120 にあった**。今日の新ビルドは 0x760。⇔ 布置順овой。フラグPediatric師の残る candidate: -Os と -flto (両者出力等しい was test) / opt-SE/ MEM_SPLIT (どれも非主因 or 未bullet.Candidate: LTO の fltrans 配置を含む **環境非決定論性。**)
  - **MEMORY_SPLIT = 空 (追跡済み, -DTARGET_MCU_MEMORY_SPLIT= の値).** v003 chip pulls 16K とオフセット 0。
  - **MCU_PACKAGE = 1 (リンクライド「-DMCU_PACKAGE=1」に現れる。** LV_RESEARCH_BUFFER, -I 収納義:'-I/usr/include/newlib' .
- ⇒ **難しく追求すべきでない。今スクラッチ: 新スクリプトを一度整理して大きくフラグを変えるわけではなく FLASH-Verified 必須実験でループ判別を行う方針にした。**

### 10.3 次セッションの最高優先: メインループ生存チェック(1回のフラッシュで即答可能)
(loopが生きていれば「hardwareはOK; ビルド/ping問題のどちらか」即是挂 vicious)

**A. demo_ledon (既にビルド済 3424B): usb_setup前にLED点灯 + usb_setup後は0.25秒点滅**
   - **(G空状態で VERIFY OK の後に)直ぐにLEDが escalating** —「点きっぱなしならusb_setup前pitch;点滅すればアプリ走っている)
   - **USBの列挙は、デのこのファームも VID_0000 の失敗が先行したが LEDの観測が主のテストである。**

**B. minichlink の GDB デバッグサーバ (-G) で PC/登録メモリを halt & 読む**
   - USB後の hang リや今の PC=任意の位置 などが見られる。**書き込みは別に必要なし。特に UAC不要。**
   - ( 使い方: minichlink -G から gdb接続、または -C b803boot ... -G — 詳細は minichlink --help )
- **A と B を転用して "メインループの生死"** を確定。**ALIVEなら PC3↔GND 短絡→NoteOn/LED がもはや設定できる** (例: 完了すれば WebMIDIの ログに即座に NoteOn,  closes today's Blocker.

### 10.4 本日実験のトランスクリプト等
- ORIG flash → E003 = 21:04 (本セッション). ledpunkt? **無事B803-E003両確認**。
- WebMIDI test: http://localhost:8765/webmidi-test.html (page 黒名 "UIAPduino 13key Optical MIDI"列入9意OUT2 dei加't, 覆("MIDI開始")ボタンが必要)
- WinMM ether 「midiin_test.exe 90」: **めの device 0中被判明?? (midiIn devices=1, name empty = OKが, in=  0 messages)**.
- PC3 ショートが押下として記録されない/LEDから緑化に kami — **メイルループが停止している: usb_setup後か、Delay_Us/ping2–pc0..? — NEXT-SESSIONで -G デバッガーで確認を「stopkeypointをfinish.

### 10.5 ガレージの注意(うっかり用)
- **flash_verify.ps1 の二重起動は厳禁**(本日19:37にHID衝突し "Flash is not unlocked" 発生。1本だけ)
- **LED=PC0 ("2")**。ブートローダ時点滅のオレンジLEDはPC0と同じ。**メインループが生きていれば key_eventの ledTicks=3 でLED点滅する。**
- **PC3="5"判、PC5="7"、PC6="8"、PC7="9"、PD2="A3"、PD6="A6"、PD0="10"、PD7="17"、PA1="A1"、PA2="A0"。** (variant_CH32V003F4.h と一致)
- **USB: PD3=D+, PD4=D-, PD5=DPU。**
- **PC3-GND 短絡: 押下=Low; プルアップしている; LED PC0ง FlashMarc .への短絡でループが生きてあれば LEDが一瞬(数ms-20ms) もしくは多分点滅** —が、**PC0がLED出力なので 5↔2 短絡は電流1-2mAで安全**(実測 Interior フルупが 50µA イン降水)。
- **PORT/ケーブル悪い問題は回避済み? — USB2.0 ケーブルや ASM107x ハブの検証は、本日からは **BOOTLOADER/VOLUME/FIRMWARE 層のう(--)を選択で 五关が不はそれ以下だから、次のように⬇し取り組む.**

### 10.6 本日修正した一時データ
- D:\code\midi-keyboard\rv003usb\testing\demo_midi_13key\demo_midi_13key_ORIG.bin = **基板上にある重要バイナリ(3316B)** (**消すな!**)
- 今日 make で生成した demo_midi_13key.bin = 3360B (実践失敗する), demo_midi_13key_ORIG.bin 保持の他。
- _sb1 / _sb2 サンドボックスフォルダ (beforebuildの跡, 削除可)。
- _dis_orig.txt / _dis_new.txt = 逆アセンブル結果 (分析済み,潜在資産: 消してOK).
- lash_verify.log = 本日の書き込みの履歴。

### 10.7 追記 21:40 — demo_ledon の検証済み観察 = "usb_setup 境界" にフリーズ決定

- demo_ledon(3424B) 再書込み **VERIFY OK** → ボタンなし抜き差し → **LED 点きっぱなし + Win エラー(VID_0000)**、Web MIDI inputs=0/outputs=0。
- **demo_ledon の挙動解釈: SystemInit → setup_ports(LED点灯) → (usb_setup 内でフリーズ) → 点滅ループに到達しない。**
- 総合パターン:
  - 私の新ビルド群 (ping2/ping/ledon/13key新ビルド) = **usb_setup でフリーズ傾向**(VID_0000: descriptor 要求応答なし)
  - ORIG(3316B) = usb_setup 完了し **E003 列挙成功**だが、鍵/LEDイベントが一切見えていない(メインループ観測不達)
- 次セッションの最小決定実験(オール・pin-hunting不要):
  1. **極小ファーム**: busy-loop で LED 点滅 + `usb_setup()` のみ + Delay_Us/Delay_Ms 禁止 の super-minimal rv003usb アプリ。
     - 列挙する → **usb_setup と Sleep類のどちらかが犯人**(＝Delay_Usデッドロック説判定)
     - VID_0000 でも LED点滅は見えるなら usb_setup は OK。
  2. ORIG 上で **midi_receive→LED(IN方向)** を再確認 (OUT時LED点滅) — **メインループ生存の再判定** — PC0 = "2", PC3 = "5"。
- 上記の結果に基づいて build-forensics(3316B再現) or ツールチェーン移行(riscv-none-elf-gcc 12/13等) を継続する。

### 10.8 最終状態(21:55) - 深夜固定化と明日の着手手順

**現状固定:**
- 基板: **demo_keyjumper(3356B, VERIFY OK)実行中 → VID_0000(CM_PROB_FAILED_POST_START)**。抜き差し無し。
- ワイヤ: "5"(PC3)↔GND 差しっぱなし(そのままでOK)。
- PC: スタンバイ/休止=無効、ディスプレイ1分消灯。**スリープしない。**
- http.server 8765: **独立プロセスで常駐済み**(セッション終了でも生存)。

**明日の最初の一手(1回のボタン+挿しで済む実験):**
`testing/demo_midi/_sb2/demo_midi.bin`(3264B, **無改変 upstream 例**)を焼く。
- 手順: 抜く → ボタン押しながら挿す → flash_verify.ps1 -Bin <上記パス> -WaitSec 900 → VERIFY OK後、**ボタン押さずに抜き差し**。
- 判定(私が自動観測):
  - **列挙成功(1209/E0xx〜)** → ビルド経路自体はOK、**13key固有コードが犯人** → 13keyの最小化ビスectへ。
  - **VID_0000** → **私のビルド経路が根本的に壊れている** → ツールチェーン変更(gcc 12/13)検討へ。
- keyjumper=VID_0000 + Delay_Us除去でも不変 → **Delay/SysTick説は消えた**(10/7.7記載のUSB_setup境界説を優先)。

**未使用の資産:** minichlink -G(GDB、UAC不要/B803滞在中のみ有効)、ORIG.bin(3316B、不滅)。
