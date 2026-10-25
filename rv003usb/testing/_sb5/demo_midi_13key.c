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

typedef struct {
	volatile uint8_t len;
	uint8_t buffer[8];
} midi_message_t;

midi_message_t midi_in;

static volatile int8_t ledTicks = 0;   // >0 でLED点灯(1 = 約1ループ≒1ms)
static int8_t octave = 0;
static volatile uint8_t rebootReq = 0;

// UIAPフォーク bootloader.c に記載の公式 soft-reboot(ホストからCC#20 v0x5Aで起動)
static void reboot_to_bootloader(void)
{
	FLASH->BOOT_MODEKEYR = 0x45670123;
	FLASH->BOOT_MODEKEYR = 0xCDEF89AB;
	FLASH->STATR = 0x4000;      // boot into bootloader
	RCC->RSTSCKR |= 0x1000000;  // RMVF: reset flagsクリア
	PFIC->CFGR = 0xBEEF0080;    // system reset
	while(1);
}

void midi_send(uint8_t * msg, uint8_t len)
{
	memcpy( midi_in.buffer, msg, len );
	midi_in.len = len;
}
#define midi_send_ready() (midi_in.len == 0)

// ============================ DIAG v9: 穴ファインダー ============================
// 10ピンを順繰り(1ピンあたり約8ms)でプルアップ→安定待ち→読む。
// 外部(ワイヤ経由のPC0=LOW)に導通していればそのピンだけLow → note 48+2i がON。
// PC7はfunPinModeのCFGHRバグがあるためCFGLR直操作。PD7は対象外(IR行/BOOT)。
static void diag_send_note(uint8_t note, int low)
{
	uint8_t msg[4] = { low ? 0x09u : 0x08u, 0x90, note, low ? 127 : 0 };
	while (!midi_send_ready()) {}
	midi_send(msg, 4);
	ledTicks = 40;
}

static void pinMode_cfgr(uint8_t pin, uint32_t mode)
{
	uint32_t sh = 4 * (pin & 0x7);
	volatile uint32_t v = GpioOf(pin)->CFGLR & ~(0xfUL << sh);
	GpioOf(pin)->CFGLR = v | (mode << sh);
}

static void diag_test(void)
{
	static const uint8_t pins[] = {
		0x22,0x23,0x24,0x25,0x26,0x27,   // PC2 PC3 PC4 PC5 PC6 PC7
		0x30,0x32,0x36,                  // PD0 PD2 PD6
		0x11,0x12                        // PA1 PA2
	};
	static uint32_t tick = 0;
	if ((++tick & 0x3ff) != 0) return;
	uint32_t ph = (tick >> 10) % 11;
	uint8_t pin = pins[ph];
	if ((pin & 0xf) == 7) pinMode_cfgr(pin, GPIO_CFGLR_IN_PUPD);
	else funPinMode(pin, GPIO_CFGLR_IN_PUPD);
	funDigitalWrite(pin, FUN_HIGH);
	Delay_Us(200);
	diag_send_note((uint8_t)(48 + 2 * ph), !funDigitalRead(pin));
}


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
				ledTicks = 40;   // DIAG: マトリクスの状態変化でもLED長blink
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
		diag_test();       // DIAG v7: 4音メロディ自己照射テスト(40/44/42/46)

		if (ledTicks > 0) { ledTicks--; funDigitalWrite(LED_PIN, FUN_HIGH); }
		else funDigitalWrite(LED_PIN, FUN_LOW);
	}
}

void usb_handle_user_in_request( struct usb_endpoint * e, uint8_t * scratchpad, int endp, uint32_t sendtok, struct rv003usb_internal * ist )
{
	if (endp && midi_in.len) {
		usb_send_data( midi_in.buffer, midi_in.len, 0, sendtok );
		midi_in.len = 0;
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
