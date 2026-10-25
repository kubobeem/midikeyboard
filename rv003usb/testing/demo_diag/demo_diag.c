// UIAPduino Pro Micro CH32V003 + rv003usb
// 13鍵 光学マトリクス MIDIキーボード (LBR-123F 反射型フォトセンサー x13)
//
// 出発点: cnlohr/rv003usb testing/demo_midi (usb_config.h の USB-MIDI descriptor も流用)
//
// - 鍵: 物理鍵(3Dプリント)+反射パドル。押下で LBR-123F の検知面(約5mm)にパドルが侵入する
// - マトリクス: LED行4 × フォトトランジスタ列4 = 16スロット(13鍵使用)
//   行を1本ずつ点灯 → 整定待ち → 列4本を読む。2サンプル一致で確定(擬似デバウンス)
// - MIDI: Note On/Off(ch1)を class-compliant USB-MIDI で送信。ベロシティ固定 127
// - オクターブ Up/Down ボタン(±3)。変調は以降の新規ノートに反映(押鍵済みのノートは変化しない)
// - MIDI-IN 受信はボード内蔵LEDの点滅のみ(発音なし)
// - 2サンプル確定のため実効応答は スキャン周期 x 2 ≒ 2〜4ms

#include "ch32fun.h"
#include <string.h>
#include "rv003usb.h"

// ============================ 設定 ============================
#define MIDI_CHANNEL   0          // ch1 (0始まり)
#define BASE_NOTE      60         // C4
#define OCTAVE_MIN     (-3)
#define OCTAVE_MAX     3
#define VELOCITY       0x7f       // 固定ベロシティ127

// ---- 診断ビルド (demo_diag) ----
// 1) PC1(silk"3") を固定Low出力 = 疑似GNDにする(3↔5ブリッジで鍵検知テスト)
// 2) 250ループごとに note 24 (C1) の Note On/Off を交互送信(デバイス→PC経路検証)
// 3) 列にLowを検出したらLED固定点灯。Lowがなければ250ループごとに点滅(生存表示)
#define DIAG_PING 1

#define N_ROWS         4
#define N_COLS         4
#define SETTLE_US      160        // IR LED点灯 → フォトトランジスタ整定待ち(応答時間のマージン)

// 行: LEDカソード共通 → NPNコレクタ → GND (GPIO-HIGH で行点灯)
static const uint8_t rowPins[N_ROWS] = { PD0, PD7, PA1, PA2 };
// 列: フォトトランジスタ コレクタ → GPIO (内部プルアップ, 押下=Low)
static const uint8_t colPins[N_COLS] = { PC3, PC5, PC6, PC7 };
// オクターブボタン(押すとGND, 内部プルアップ)
#define OCT_UP_PIN     PD6
#define OCT_DOWN_PIN   PD2
// 内蔵LED(MIDIアクティビティ表示)
#define LED_PIN        PC0

// 16セル → 半音オフセット。0xff = 未使用セル。配線に合わせて並べ替えてよい
// row0: C..F / row1: G..C5 / row2: #側 / row3: A# + 未使用
#define KOFF_UNUSED    0xff
static const uint8_t keyOffset[16] = {
	0,   2,   4,   5,
	7,   9,  11,  12,
	1,   3,   6,   8,
	10,  KOFF_UNUSED, KOFF_UNUSED, KOFF_UNUSED,
};

// ============================ USB-MIDI (demo_midi と同一) ============================
typedef struct {
	volatile uint8_t len;
	uint8_t buffer[8];
} midi_message_t;

midi_message_t midi_in;

static volatile int8_t ledTicks = 0;   // >0 でLED点灯(1 = 約1ループ≒1ms)
static int8_t octave = 0;
static volatile uint8_t rebootReq = 0;

void midi_send(uint8_t * msg, uint8_t len)
{
	memcpy( midi_in.buffer, msg, len );
	midi_in.len = len;
}
#define midi_send_ready() (midi_in.len == 0)

// MIDIデータ(ホスト→デバイス)受信: LEDフィードバックのみ
void midi_receive(uint8_t * msg)
{
	uint8_t statusType = msg[1] & 0xf0;
	if (statusType == 0x90 || statusType == 0x80) ledTicks = 3;
	if (statusType == 0xB0 && msg[2] == 0x14 && msg[3] == 0x5A) rebootReq = 1;   // CC#20 v0x5A = reboot to bootloader
}

static void key_event(int cell, int down)
{
	uint8_t off = keyOffset[cell];
	if (off == KOFF_UNUSED) return;
	int8_t note = BASE_NOTE + 12 * octave + off;
	uint8_t msg[4] = { down ? 0x09 : 0x08,   // CIN: 9=Note On / 8=Note Off
	                   0x90 | MIDI_CHANNEL, note, down ? VELOCITY : 0 };
	while (!midi_send_ready()) {};
	midi_send(msg, 4);
	ledTicks = 3;
}

// ============================ マトリクススキャン ============================
static uint8_t rawPrev[N_ROWS];       // 前回スキャンの行生値
static uint16_t keyState;             // 確定済みの鍵状態(行rは bit 4r..4r+3)

#if DIAG_PING
static volatile uint8_t diagColsLow = 0;
static uint16_t pingCnt = 0;
static uint8_t pingOn = 0;
static volatile uint16_t inReqCount = 0;   // EP1 IN 要求が来た回数(ホストが取りに来ている証拠)
static volatile uint16_t inSendCount = 0;  // EP1 IN でデータを返した回数
#endif

// UIAPフォーク bootloader.c に記載の公式 soft-reboot(バイナリ強制でなく仕様どおり)
static void reboot_to_bootloader(void)
{
	FLASH->BOOT_MODEKEYR = 0x45670123;
	FLASH->BOOT_MODEKEYR = 0xCDEF89AB;
	FLASH->STATR = 0x4000;      // boot into bootloader
	RCC->RSTSCKR |= 0x1000000;  // RMVF: reset flagsクリア
	PFIC->CFGR = 0xBEEF0080;    // system reset
	while(1);
}

static void scan_matrix(void)
{
	uint8_t r, c;
	for (r = 0; r < N_ROWS; r++)
	{
		funDigitalWrite(rowPins[r], FUN_HIGH);   // この行だけ点灯
		Delay_Us(SETTLE_US);
		uint8_t raw = 0;
		for (c = 0; c < N_COLS; c++)
		{
			if (!funDigitalRead(colPins[c])) raw |= 1 << c;   // Low = 反射あり = 押下
		}
		funDigitalWrite(rowPins[r], FUN_LOW);

		if (raw == rawPrev[r])                   // 2サンプル一致したら確定
		{
			uint16_t old = (keyState >> (4 * r)) & 0xf;
			if (old != raw)
			{
				for (c = 0; c < N_COLS; c++)
				{
					uint8_t mask = 1 << c;
					if ((old & mask) != (raw & mask))
						key_event(r * N_COLS + c, (raw & mask) != 0);
				}
				keyState = (keyState & ~(0xfUL << (4 * r))) | ((uint16_t)raw << (4 * r));
			}
		}
		rawPrev[r] = raw;
	}

#if DIAG_PING
	// 行LEDに関係なく列の生状態を見る(内部プルアップ対象のまま)
	diagColsLow = 0;
	for (c = 0; c < N_COLS; c++)
		if (!funDigitalRead(colPins[c])) diagColsLow = 1;
#endif
}

// ============================ オクターブボタン ============================
static uint8_t btnPrev = 0;
static uint8_t btnState = 0;

static void scan_buttons(void)
{
	uint8_t raw = 0;
	if (!funDigitalRead(OCT_UP_PIN))   raw |= 1;
	if (!funDigitalRead(OCT_DOWN_PIN)) raw |= 2;

	if (raw == btnPrev && raw != btnState)
	{
		btnState = raw;
		if (raw & 1) { if (octave < OCTAVE_MAX) { octave++; ledTicks = 20; } }
		if (raw & 2) { if (octave > OCTAVE_MIN) { octave--; ledTicks = 20; } }
	}
	btnPrev = raw;
}

// ============================ 初期化 ============================
static void setup_ports(void)
{
	RCC->APB2PCENR |= RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOC | RCC_APB2Periph_GPIOD;

	int i;
	for (i = 0; i < N_ROWS; i++)
	{
		funPinMode(rowPins[i], GPIO_CFGLR_OUT_10Mhz_PP);
		funDigitalWrite(rowPins[i], FUN_LOW);   // 全行OFF
	}
	for (i = 0; i < N_COLS; i++)
	{
		funPinMode(colPins[i], GPIO_CFGLR_IN_PUPD);
		funDigitalWrite(colPins[i], FUN_HIGH);  // プルアップ(プル方向はODRで指定)
	}

	funPinMode(OCT_UP_PIN, GPIO_CFGLR_IN_PUPD);
	funDigitalWrite(OCT_UP_PIN, FUN_HIGH);
	funPinMode(OCT_DOWN_PIN, GPIO_CFGLR_IN_PUPD);
	funDigitalWrite(OCT_DOWN_PIN, FUN_HIGH);

	funPinMode(LED_PIN, GPIO_CFGLR_OUT_10Mhz_PP);
	funDigitalWrite(LED_PIN, FUN_LOW);

#if DIAG_PING
	// silk"3"(PC1) を疑似GNDとして固定Low出力。3↔5ブリッジ = 列Lowシミュレート
	funPinMode(PC1, GPIO_CFGLR_OUT_10Mhz_PP);
	funDigitalWrite(PC1, FUN_LOW);
#endif
}

int main()
{
	SystemInit();
	setup_ports();
	// 非常口: 電源投入時にオクターブDownボタン(OCT_DOWN_PIN)を押し下げていればブートローダへ
	if (!funDigitalRead(OCT_DOWN_PIN)) reboot_to_bootloader();
	usb_setup();
	while (1)
	{
		if (rebootReq) reboot_to_bootloader();
		scan_matrix();     // 4行 x (160us+α) ≒ 1ms/周
		scan_buttons();

#if DIAG_PING
		// note 24 (C1) を0.5秒ごとに交互送信し続ける(連続ストリーム検証用)
		if (++pingCnt >= 250)
		{
			pingCnt = 0;
			pingOn = !pingOn;
			uint8_t msg[4] = { pingOn ? 0x09 : 0x08, 0x90, 24, pingOn ? VELOCITY : 0 };
			midi_send(msg, 4);
		}
		// LED: ホストがEP1 INを取りに来ているかを点滅パターンで示す
		//   心拍(0.5s) = IN要求なし / 長点灯+短消灯 = 要求あり・送信なし / 速い点滅 = 送信成立
		if (diagColsLow)
			funDigitalWrite(LED_PIN, FUN_HIGH);                              // 列Low(3↔5ブリッジ)→点灯固定
		else if (inSendCount)
			funDigitalWrite(LED_PIN, (pingCnt & 32) ? FUN_HIGH : FUN_LOW);    // 速い点滅
		else if (inReqCount)
			funDigitalWrite(LED_PIN, (pingCnt & 128) ? FUN_LOW : FUN_HIGH);   // 長点灯+短消灯
		else
			funDigitalWrite(LED_PIN, pingOn ? FUN_HIGH : FUN_LOW);            // 心拍
#else
		if (ledTicks > 0) { ledTicks--; funDigitalWrite(LED_PIN, FUN_HIGH); }
		else funDigitalWrite(LED_PIN, FUN_LOW);
#endif
	}
}

void usb_handle_user_in_request( struct usb_endpoint * e, uint8_t * scratchpad, int endp, uint32_t sendtok, struct rv003usb_internal * ist )
{
#if DIAG_PING
	if (endp) inReqCount++;
#endif
	if (endp && midi_in.len) {
		usb_send_data( midi_in.buffer, midi_in.len, 0, sendtok );
		midi_in.len = 0;
#if DIAG_PING
		inSendCount++;
#endif
	} else {
		usb_send_empty( sendtok );
	}
}

void usb_handle_other_control_message( struct usb_endpoint * e, struct usb_urb * s, struct rv003usb_internal * ist )
{
	LogUEvent( SysTick->CNT, s->wRequestTypeLSBRequestMSB, s->lValueLSBIndexMSB, s->wLength );
}

void usb_handle_user_data( struct usb_endpoint * e, int current_endpoint, uint8_t * data, int len, struct rv003usb_internal * ist )
{
	if (len) midi_receive(data);
	if (len==8) midi_receive(&data[4]);
}
