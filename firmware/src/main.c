/* Tendril: the SP-1 as a companion controller for SHRUB on the
 * M-VAVE FM-1. Glide slides, a chord strummer and a generative mode, out the
 * 3.5 mm TRS MIDI jack and USB MIDI.
 *
 * Built on sp1-remote (Morten Wagner, MIT): board bring-up, the two-pin TRS
 * transmitter, the ladder decode and the recovery paths are its code,
 * unchanged where possible. The musical logic lives in pure modules
 * (companion.c and below) that are host-tested.
 *
 * BOOTLOADER SAFETY (the SP-1 "BIG FIVE", inherited from sp1-tape-looper):
 *   the app lives at 0x20000; the watchdog is fed every control pass;
 *   bootloader-owned clocks and peripherals are not re-initialised;
 *   SYSTEM_OFF is the only power-down path; RESETREAS is cleared at boot and
 *   again before SYSTEM_OFF. There is no reset pin on this hardware.
 *
 * Escape hatch: holding Track 1 + Track 4 for ~1.2 s resets into the
 * bootloader even if everything else here is wedged.
 */

#include <zephyr/kernel.h>
#include <soc.h>
#include "board_io.h"
#include "midi_trs.h"
#include "midi_tx.h"
#include "midi_usb.h"
#include "controls.h"
#include "companion.h"
#include "anim.h"

#define CONTROL_PERIOD_MS 5
#define POWER_HOLD_MS     4000   /* long enough to read the settings peek */
#define POWER_WARN_MS     1500   /* the last part of the hold counts down */
#define BOOT_SEED_PASSES  10      /* fader reads before the first mode entry */

/* Track 1 + Track 4 read as their own ADC band, ~1325, INSIDE track 4's
 * decode range. Tested before decoding. Source: sp1-tape-looper
 * main.c:6964-6981, via sp1-remote. */
#define COMBO14_LO       1280
#define COMBO14_HI       1390
#define COMBO14_HOLD_MS  1200

#define LADDER_ERR_LIMIT 10

/* Rail-sag compensation, from feldd (bnjreece/feldd-sp1-firmware, MIT,
 * control_logic.c, v0.26). A held button sags the shared button/fader rail
 * and every fader reads low in proportion to its position: about 2% for
 * PLAY and VOL+, 1% for the others (measured by feldd users). Added back so
 * holding a chord button never nudges the strum or glide fader. */
static const uint16_t RAIL_SAG_PERMILLE[3] = { 0, 10, 20 };
#define FADER_SETTLE_PASSES 2     /* skip reads right after a press edge */

static companion_t   g_comp;
static fader_state_t g_fader[COMP_NUM_FADERS];
static int           g_track_raw, g_vol_raw;

static void out_cb(uint8_t status, uint8_t d1, uint8_t d2, void *ctx)
{
	ARG_UNUSED(ctx);
	midi_tx_send(status, d1, d2);
}

/* Every note off, wait for it to leave, ring source off. Before any reset. */
static void quiesce_midi(void)
{
	comp_panic(&g_comp);
	(void)midi_tx_idle(150);
	midi_trs_release();
}

static void show_frame(const uint8_t centre[4], const bool track[4])
{
	for (int i = 0; i < 4; i++) {
		board_io_led_set(i, centre[i] == 2 ? 255u :
				    centre[i] == 1 ? 64u : 0u);
		board_io_track_led_set(i, track[i]);
	}
}

/* Power off: quiet the MIDI, play the wilt, then SYSTEM_OFF. */
static void power_off(void)
{
	uint8_t centre[4];
	bool    track[4];
	int64_t t0 = k_uptime_get();

	quiesce_midi();
	while (anim_off((uint32_t)(k_uptime_get() - t0), centre, track)) {
		show_frame(centre, track);
		board_io_feed_wdt();
		k_msleep(CONTROL_PERIOD_MS);
	}
	show_frame(centre, track);
	board_io_power_off();       /* does not return */
}

static int debounced_track_button(void)
{
	static int     committed = -1, candidate = -1, count;
	static int64_t combo14_t = -1;
	static int     err_run;

	int raw = board_io_read_track_ladder();

	g_track_raw = raw;
	if (raw < 0) {
		if (++err_run < LADDER_ERR_LIMIT) {
			return committed;
		}
		committed = candidate = -1;
		count = 0;
		combo14_t = -1;
		return committed;
	}
	err_run = 0;

	if (raw >= COMBO14_LO && raw <= COMBO14_HI) {
		if (combo14_t < 0) {
			combo14_t = k_uptime_get();
		} else if (k_uptime_get() - combo14_t >= COMBO14_HOLD_MS) {
			quiesce_midi();
			board_io_enter_dfu();          /* does not return */
		}
		committed = candidate = -1;
		count = 0;
		return committed;
	}
	combo14_t = -1;

	int b = board_io_decode_track_button(raw);

	if (b == committed) {
		count = 0;
	} else if (b == candidate) {
		if (++count >= 3) {
			committed = b;
			count = 0;
		}
	} else {
		candidate = b;
		count = 1;
	}
	return committed;
}

/* -1 none, 0 rocker down (RWD), 1 vol-down, 2 rocker up (FWD), 3 vol-up. */
static int debounced_vol_button(void)
{
	static int committed = -1, candidate = -1, count;
	static int err_run;

	int raw = board_io_read_vol_ladder();

	g_vol_raw = raw;
	if (raw < 0) {
		if (++err_run < LADDER_ERR_LIMIT) {
			return committed;
		}
		committed = candidate = -1;
		count = 0;
		return committed;
	}
	err_run = 0;

	int b = board_io_decode_vol(raw);

	if (b == committed) {
		count = 0;
	} else if (b == candidate) {
		if (++count >= 3) {
			committed = b;
			count = 0;
		}
	} else {
		candidate = b;
		count = 1;
	}
	return committed;
}

/* Instantaneous rail load from this pass's raw ladder reads:
 * 0 idle, 1 a light button, 2 PLAY or VOL+ (the heaviest plateau). */
static int rail_class(void)
{
	int t = (g_track_raw >= 0) ? board_io_decode_track_button(g_track_raw) : -1;
	int v = (g_vol_raw >= 0) ? board_io_decode_vol(g_vol_raw) : -1;

	if (t == 4 || v == 3) {
		return 2;
	}
	return (t >= 0 || v >= 0) ? 1 : 0;
}

static int compensate(int raw, int cls)
{
	if (raw < 0) {
		return raw;
	}
	int c = raw + (raw * RAIL_SAG_PERMILLE[cls]) / 1000;
	return c > 4095 ? 4095 : c;
}

/* Function-combo bookkeeping. A button pressed while dot-dot is held is a
 * combo: its press acts on the settings and its release is swallowed. Any
 * combo voids the power-off hold until dot-dot is released. */
static bool g_consumed[BTN_COUNT];
static bool g_combo_used;

static void button_edge(int btn, bool pressed, bool func, uint32_t now)
{
	if (pressed && func) {
		g_consumed[btn] = true;
		g_combo_used = true;
		/* the companion takes the combos it knows (in STRUM, T2 is the
		 * arpeggiator); an unclaimed dot-dot + T2 is LED brightness */
		if (!comp_func_combo(&g_comp, btn, now) && btn == BTN_T2) {
			board_io_led_dim(!board_io_led_is_dim());
		}
		return;
	}
	if (!pressed && g_consumed[btn]) {
		g_consumed[btn] = false;
		return;
	}
	comp_button(&g_comp, btn, pressed, now);
}

int main(void)
{
	board_io_init();
	midi_tx_init();
	comp_init(&g_comp, out_cb, NULL, NRF_FICR->DEVICEID[0] ^ k_cycle_get_32());

	uint32_t boot_ms    = (uint32_t)k_uptime_get();
	uint32_t held_since = 0u;
	bool     func_armed = false;   /* ignore dot-dot until seen released */
	int      prev_track = -1, prev_vol = -1;
	uint32_t passes = 0;
	uint8_t  settle = 0;
	int      prev_cls = 0;

	for (;;) {
		board_io_feed_wdt();
		uint32_t now = (uint32_t)k_uptime_get();

		/* ---- dot-dot: function modifier and power ----
		 * A bare hold of POWER_HOLD_MS powers off. A hold that was used
		 * for a combo never does. */
		bool func_raw = board_io_function_held();

		if (!func_armed) {
			func_armed = !func_raw;
		}
		bool func = func_armed && func_raw;

		if (func) {
			if (held_since == 0u) {
				held_since = now ? now : 1u;
			} else if (!g_combo_used &&
				   (uint32_t)(now - held_since) >= POWER_HOLD_MS) {
				power_off();                /* does not return */
			}
		} else {
			held_since = 0u;
			g_combo_used = false;
		}

		/* ---- buttons: one per ladder at a time ---- */
		int trk = debounced_track_button();   /* 0..3 tracks, 4 play */
		int vol = debounced_vol_button();     /* 0..3 */

		if (trk != prev_track) {
			if (prev_track >= 0) {
				button_edge(prev_track, false, func, now);
			}
			if (trk >= 0) {
				button_edge(trk, true, func, now);
			}
			prev_track = trk;
		}
		if (vol != prev_vol) {
			if (prev_vol >= 0) {
				button_edge(BTN_RWD + prev_vol, false, func, now);
			}
			if (vol >= 0) {
				button_edge(BTN_RWD + vol, true, func, now);
			}
			prev_vol = vol;
		}

		/* ---- faders ---- */
		int cls = rail_class();

		if (cls > prev_cls) {
			settle = FADER_SETTLE_PASSES;   /* a fresh press: let the rail settle */
		} else if (settle > 0) {
			settle--;
		}
		prev_cls = cls;

		if (settle == 0) {
			for (int i = 0; i < COMP_NUM_FADERS; i++) {
				uint8_t v;
				int raw = compensate(board_io_read_fader(i), cls);

				if (fader_update(&g_fader[i], raw, &v)) {
					comp_fader(&g_comp, i, v, now);
				}
				if (g_fader[i].have_seed) {
					comp_position(&g_comp, i,
						      g_fader[i].have_sent ? g_fader[i].last_sent
									   : fader_raw_to_cc(g_fader[i].last_raw));
				}
			}
		}
		if (++passes == BOOT_SEED_PASSES) {
			/* faders are known now: enter GLIDE properly (seeds the
			 * ribbon silently and sends SHRUB the glide amount) */
			comp_set_mode(&g_comp, MODE_GLIDE, now);
		}

		/* ---- USB MIDI clock / transport in ---- */
		uint8_t rt;

		while (midi_usb_get_rt(&rt)) {
			comp_ext_rt(&g_comp, rt, now);
		}

		comp_tick(&g_comp, now);

		/* ---- LEDs ---- */
		{
			uint8_t centre[4];
			bool    track[4];

			uint32_t held = func ? (uint32_t)(now - held_since) : 0u;

			if (anim_boot(now - boot_ms, centre, track)) {
				/* power-on grow, over the top of everything */
			} else if (func && !g_combo_used &&
				   held >= POWER_HOLD_MS - POWER_WARN_MS) {
				anim_countdown(held - (POWER_HOLD_MS - POWER_WARN_MS),
					       POWER_WARN_MS, centre, track);
			} else {
				comp_leds(&g_comp, now, func, centre, track);
			}
			show_frame(centre, track);
		}

		k_msleep(CONTROL_PERIOD_MS);
	}
	return 0;
}
