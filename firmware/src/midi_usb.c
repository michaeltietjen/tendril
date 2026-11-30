#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/usb/class/usbd_midi2.h>
#include <zephyr/audio/midi.h>

#include "midi_usb.h"

/* Zephyr's <zephyr/audio/midi.h> already defines UMP_GROUP as an accessor
 * that extracts the group from a packet, so ours needs its own name. */
#define SP1_UMP_GROUP 0

static const struct device *const midi_dev =
	DEVICE_DT_GET(DT_NODELABEL(usb_midi));

static atomic_t usb_midi_ready;

/* Received real-time bytes, USB thread -> control loop. 64 entries is
 * >100 ms of clock at 240 BPM; the loop drains it every 5 ms. */
K_MSGQ_DEFINE(rt_q, sizeof(uint8_t), 64, 1);

static void midi_ready_cb(const struct device *dev, bool ready)
{
	ARG_UNUSED(dev);
	atomic_set(&usb_midi_ready, ready ? 1 : 0);
}

static void midi_rx_cb(const struct device *dev, const struct midi_ump ump)
{
	ARG_UNUSED(dev);

	if (UMP_MT(ump) != UMP_MT_SYS_RT_COMMON) {
		return;
	}
	uint8_t st = (uint8_t)UMP_MIDI_STATUS(ump);

	if (st == UMP_SYS_TIMING_CLOCK || st == UMP_SYS_START ||
	    st == UMP_SYS_CONTINUE || st == UMP_SYS_STOP) {
		(void)k_msgq_put(&rt_q, &st, K_NO_WAIT);   /* drop if full */
	}
}

static const struct usbd_midi_ops midi_ops = {
	.rx_packet_cb = midi_rx_cb,
	.ready_cb     = midi_ready_cb,
};

bool midi_usb_ready(void)
{
	return atomic_get(&usb_midi_ready) != 0;
}

bool midi_usb_get_rt(uint8_t *rt)
{
	return k_msgq_get(&rt_q, rt, K_NO_WAIT) == 0;
}

void midi_usb_send_msg(uint8_t status, uint8_t d1, uint8_t d2)
{
	if (status < 0x80u || status >= 0xF0u) {
		return;         /* channel messages only */
	}
	if (!midi_usb_ready() || !device_is_ready(midi_dev)) {
		return;
	}
	const struct midi_ump ump = UMP_MIDI1_CHANNEL_VOICE(
		SP1_UMP_GROUP, status >> 4, status & 0x0Fu, d1 & 0x7Fu, d2 & 0x7Fu);

	usbd_midi_send(midi_dev, ump);
}

void midi_usb_init(void)
{
	if (!device_is_ready(midi_dev)) {
		return;
	}
	usbd_midi_set_ops(midi_dev, &midi_ops);
}
