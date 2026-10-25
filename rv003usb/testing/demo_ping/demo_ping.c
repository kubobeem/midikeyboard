// demo_ping - 最小の device->PC MIDI送信テスト
// demo_midi から音声出力(TIM2)部分を削り、0.5秒ごとに note24 On/Off を送るだけにしたもの。
// 目的: 「このハード構成でUSB-MIDIのIN方向がWindowsに届くか」だけを確定させる。
#include "ch32fun.h"
#include <string.h>
#include "rv003usb.h"

typedef struct {
	volatile uint8_t len;
	uint8_t buffer[8];
} midi_message_t;

midi_message_t midi_in;

static void midi_send(uint8_t * msg, uint8_t len)
{
	memcpy( midi_in.buffer, msg, len );
	midi_in.len = len;
}

static void delay_ms(uint32_t ms)
{
	Delay_Ms(ms);
}

int main()
{
	SystemInit();
	usb_setup();

	uint8_t on = 0;
	while (1)
	{
		delay_ms(500);
		on = !on;
		uint8_t msg[4] = { on ? 0x09 : 0x08, 0x90, 24, on ? 0x7f : 0x00 };
		midi_send(msg, 4);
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
	(void)e; (void)current_endpoint; (void)data; (void)len; (void)ist;
}
