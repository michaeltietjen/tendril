#include <zephyr/kernel.h>

#include "midi_tx.h"
#include "midi_trs.h"
#include "midi_usb.h"

#define MIDI_TX_STACK 768
#define MIDI_TX_PRIO  7          /* preemptible: a burst must never starve
                                  * the control loop or the watchdog feed */

static midiq_t        tx_q;
static struct k_mutex tx_lock;
static struct k_sem   tx_wake;
static volatile bool  tx_busy;
static K_THREAD_STACK_DEFINE(tx_stack, MIDI_TX_STACK);
static struct k_thread tx_tcb;

void midi_tx_send(uint8_t status, uint8_t d1, uint8_t d2)
{
	midi_msg_t m = { status, (uint8_t)(d1 & 0x7Fu), (uint8_t)(d2 & 0x7Fu), 0 };

	k_mutex_lock(&tx_lock, K_FOREVER);
	bool ok = midiq_push(&tx_q, m);
	k_mutex_unlock(&tx_lock);

	if (ok) {
		k_sem_give(&tx_wake);
	}
}

static void midi_tx_thread(void *a, void *b, void *c)
{
	ARG_UNUSED(a); ARG_UNUSED(b); ARG_UNUSED(c);

	for (;;) {
		midi_msg_t m;

		k_mutex_lock(&tx_lock, K_FOREVER);
		bool have = midiq_pop(&tx_q, &m);
		tx_busy = have;
		k_mutex_unlock(&tx_lock);

		if (!have) {
			k_sem_take(&tx_wake, K_FOREVER);
			continue;
		}

		const uint8_t bytes[3] = { m.status, m.d1, m.d2 };

		midi_trs_send_msg(bytes, m.len);   /* blocks ~1 ms per 3 bytes */
		midi_usb_send_msg(m.status, m.d1, m.d2);
		tx_busy = false;
	}
}

void midi_tx_init(void)
{
	midi_trs_init();
	midi_usb_init();

	midiq_init(&tx_q);
	k_mutex_init(&tx_lock);
	k_sem_init(&tx_wake, 0, 1);

	k_thread_create(&tx_tcb, tx_stack, MIDI_TX_STACK, midi_tx_thread,
			NULL, NULL, NULL, MIDI_TX_PRIO, 0, K_NO_WAIT);
	k_thread_name_set(&tx_tcb, "midi_tx");
}

bool midi_tx_idle(uint32_t timeout_ms)
{
	uint32_t waited = 0;

	for (;;) {
		k_mutex_lock(&tx_lock, K_FOREVER);
		uint8_t left = midiq_count(&tx_q);
		k_mutex_unlock(&tx_lock);

		if (left == 0 && !tx_busy) {
			k_msleep(2);
			return true;
		}
		if (waited >= timeout_ms) {
			return false;
		}
		k_msleep(2);
		waited += 2;
	}
}
