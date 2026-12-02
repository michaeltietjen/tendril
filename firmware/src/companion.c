#include "companion.h"
#include "music.h"

/* track-row "show a number 1..8" overlay: 1-4 solid on LED n, 5-8 blinking */
static void show_number(companion_t *c, int n, uint32_t now_ms)
{
    if (n < 1) {
        c->flash_mask  = 0;            /* "off": a short dark track row */
        c->flash_until = now_ms + COMP_FLASH_MS / 2;
        return;
    }
    c->flash_mask  = (uint8_t)((1u << ((n - 1) & 3)) | (n > 4 ? 0x80u : 0u));
    c->flash_until = now_ms + COMP_FLASH_MS;
}

/* every note any engine starts passes here: the echo decides if it repeats */
static void echo_hook(void *hctx, uint8_t note, uint8_t vel, uint8_t owner,
                      uint32_t now_ms)
{
    companion_t *c = (companion_t *)hctx;
    echo_note(&c->fx, note, vel, owner, c->gen.bpm, now_ms);
}

void comp_init(companion_t *c, midi_out_fn out, void *ctx, uint32_t seed)
{
    c->mode    = MODE_GLIDE;
    c->root_pc = 0;
    c->scale   = SCALE_MAJOR;
    c->quality = QUAL_TRIAD;
    for (int i = 0; i < COMP_NUM_FADERS; i++) {
        c->pos[i]       = 0;
        c->pos_known[i] = false;
    }
    voices_init(&c->voices, COMP_CHANNEL, COMP_VOICE_CAP, out, ctx);
    glide_init(&c->glide);
    strum_init(&c->strum);
    gen_init(&c->gen, seed);
    fx_init(&c->fx);
    arp_init(&c->arp, seed ^ 0x9E3779B9u);
    c->page        = PAGE_MODE;
    c->voices.hook = echo_hook;
    c->voices.hctx = c;
    c->flash_until = 0;
    c->flash_mask  = 0;
}

void comp_position(companion_t *c, int fader, uint8_t pos)
{
    if (fader < 0 || fader >= COMP_NUM_FADERS) {
        return;
    }
    c->pos[fader]       = pos;
    c->pos_known[fader] = true;
}

static void gen_param(companion_t *c, int fader, uint8_t pos)
{
    switch (fader) {
    case 0: c->gen.density    = pos; break;
    case 1: c->gen.range      = pos; break;
    case 2: c->gen.randomness = pos; break;
    case 3: c->gen.repeat     = pos; break;
    default: break;
    }
}

static void leave_mode(companion_t *c)
{
    switch (c->mode) {
    case MODE_GLIDE:
        glide_silence(&c->glide, &c->voices);
        voices_cc(&c->voices, COMP_CC_GLIDE, 0);   /* no swoops in other modes */
        break;
    case MODE_STRUM:
        arp_stop(&c->arp, &c->voices);
        strum_silence(&c->strum, &c->voices);
        c->strum.degree = -1;
        c->strum.held   = false;
        c->strum.n      = 0;
        break;
    case MODE_GEN:
        gen_stop(&c->gen, &c->voices);
        break;
    default:
        break;
    }
    echo_clear(&c->fx);             /* no stray repeats into the next mode */
    voices_all_off(&c->voices);     /* every note off + CC 123 */
}

static void enter_mode(companion_t *c)
{
    switch (c->mode) {
    case MODE_GLIDE:
        if (c->pos_known[0]) {
            glide_seed(&c->glide, c->pos[0]);
        } else {
            c->glide.seeded = false;
        }
        if (c->pos_known[1]) {
            voices_cc(&c->voices, COMP_CC_GLIDE, c->pos[1]);
        }
        break;
    case MODE_STRUM:
        if (c->pos_known[1]) {
            c->strum.spread_oct = (uint8_t)(1 + (c->pos[1] * 4) / 128);
        }
        strum_rebuild(&c->strum, c->root_pc, c->scale, c->quality);
        if (c->pos_known[0]) {
            strum_seed(&c->strum, c->pos[0]);
            if (c->arp.pattern != ARP_OFF) {
                arp_set_rate_pos(&c->arp, c->pos[0]);
            }
        }
        break;
    case MODE_GEN:
        for (int i = 0; i < COMP_NUM_FADERS; i++) {
            if (c->pos_known[i]) {
                gen_param(c, i, c->pos[i]);
            }
        }
        break;
    default:
        break;
    }
}

void comp_set_mode(companion_t *c, int mode, uint32_t now_ms)
{
    (void)now_ms;
    if (mode < 0 || mode >= MODE_COUNT) {
        mode = MODE_GLIDE;
    }
    leave_mode(c);
    c->mode = (uint8_t)mode;
    enter_mode(c);
}

static void page_fader(companion_t *c, int fader, uint8_t pos)
{
    static const uint8_t MACRO_CC[4] = { 16, 17, 18, 19 };
    static const uint8_t SOUND_CC[4] = { 20, 21, 91, 94 };

    switch (c->page) {
    case PAGE_MACROS:
        voices_cc(&c->voices, MACRO_CC[fader], pos);
        break;
    case PAGE_SOUND:
        voices_cc(&c->voices, SOUND_CC[fader], pos);
        break;
    case PAGE_FX:
        switch (fader) {
        case 0: c->fx.echo_amount = pos; break;
        case 1: c->fx.echo_time = (uint8_t)((pos * ECHO_TIMES) / 128); break;
        case 2: c->fx.lfo_depth = pos; break;
        case 3: c->fx.lfo_rate = (uint8_t)((pos * LFO_RATES) / 128); break;
        default: break;
        }
        break;
    default:
        break;
    }
}

void comp_fader(companion_t *c, int fader, uint8_t pos, uint32_t now_ms)
{
    if (fader < 0 || fader >= COMP_NUM_FADERS) {
        return;
    }
    comp_position(c, fader, pos);

    if (c->page != PAGE_MODE) {
        page_fader(c, fader, pos);
        return;
    }
    if (c->mode == MODE_GEN) {
        gen_param(c, fader, pos);
        return;
    }
    switch (fader) {
    case 0:
        if (c->mode == MODE_GLIDE) {
            glide_move(&c->glide, &c->voices, pos, c->root_pc, c->scale, now_ms);
        } else if (c->arp.pattern != ARP_OFF) {
            arp_set_rate_pos(&c->arp, pos);      /* arp on: F1 is its speed */
        } else {
            strum_move(&c->strum, &c->voices, pos, now_ms);
        }
        break;
    case 1:
        if (c->mode == MODE_GLIDE) {
            voices_cc(&c->voices, COMP_CC_GLIDE, pos);
        } else {
            strum_set_spread(&c->strum, pos, c->root_pc, c->scale, c->quality);
        }
        break;
    case 2:
        lfo_set_centre(&c->fx, pos);             /* the LFO swings around it */
        if (!lfo_on(&c->fx)) {
            voices_cc(&c->voices, COMP_CC_CUTOFF, pos);
        }
        break;
    case 3:
        voices_cc(&c->voices, COMP_CC_RES, pos);
        break;
    default:
        break;
    }
}

/* STRUM chord buttons: I ii iii IV on the track buttons, V vi vii on the
 * rocker-down / vol-down / rocker-up buttons. */
static int strum_degree(int btn)
{
    switch (btn) {
    case BTN_T1:    return 0;
    case BTN_T2:    return 1;
    case BTN_T3:    return 2;
    case BTN_T4:    return 3;
    case BTN_RWD:   return 4;
    case BTN_VOLDN: return 5;
    case BTN_FWD:   return 6;
    default:        return -1;
    }
}

static void button_glide(companion_t *c, int btn, bool pressed, uint32_t now_ms)
{
    if (!pressed) {
        return;
    }
    switch (btn) {
    case BTN_PLAY:
        glide_set_hold(&c->glide, &c->voices, !c->glide.hold, now_ms);
        break;
    case BTN_T1: case BTN_T2: case BTN_T3: case BTN_T4:
        glide_set_range(&c->glide, (uint8_t)(btn - BTN_T1 + 1));
        show_number(c, btn - BTN_T1 + 1, now_ms);
        break;
    case BTN_VOLUP:
    case BTN_VOLDN:
        glide_shift_octave(&c->glide, btn == BTN_VOLUP ? 1 : -1);
        show_number(c, c->glide.base_oct, now_ms);
        break;
    case BTN_FWD:
        glide_restrike(&c->glide, &c->voices, now_ms);
        break;
    default:
        break;
    }
}

static void button_strum(companion_t *c, int btn, bool pressed, uint32_t now_ms)
{
    int deg = strum_degree(btn);

    if (deg >= 0) {
        if (pressed) {
            strum_chord_press(&c->strum, &c->voices, deg, c->root_pc, c->scale,
                              c->quality);
            if (c->arp.pattern != ARP_OFF) {
                arp_stop(&c->arp, &c->voices);
                arp_start(&c->arp, now_ms);
            }
        } else {
            strum_chord_release(&c->strum, &c->voices, deg);
            if (c->strum.degree < 0) {
                arp_stop(&c->arp, &c->voices);
            }
        }
        return;
    }
    if (!pressed) {
        return;
    }
    if (btn == BTN_PLAY) {
        strum_set_latch(&c->strum, &c->voices, !c->strum.latch);
        if (c->strum.degree < 0) {
            arp_stop(&c->arp, &c->voices);
        }
    } else if (btn == BTN_VOLUP) {
        c->quality = (uint8_t)((c->quality + 1) % QUAL_COUNT);
        strum_rebuild(&c->strum, c->root_pc, c->scale, c->quality);
        show_number(c, c->quality + 1, now_ms);
    }
}

static void button_gen(companion_t *c, int btn, bool pressed, uint32_t now_ms)
{
    gen_t *g = &c->gen;

    if (!pressed) {
        return;
    }
    switch (btn) {
    case BTN_PLAY:
        if (g->running) {
            gen_stop(g, &c->voices);
        } else {
            gen_start(g, now_ms);
        }
        break;
    case BTN_T1: gen_set_loop_len(g, 4);  show_number(c, 1, now_ms); break;
    case BTN_T2: gen_set_loop_len(g, 8);  show_number(c, 2, now_ms); break;
    case BTN_T3: gen_set_loop_len(g, 16); show_number(c, 3, now_ms); break;
    case BTN_T4: g->freeze = !g->freeze; break;
    case BTN_VOLUP: gen_tap(g, now_ms); break;
    case BTN_VOLDN:
        gen_set_chord_mode(g, &c->voices, !g->chord_mode);
        show_number(c, g->chord_mode ? 2 : 1, now_ms);
        break;
    case BTN_FWD:
    case BTN_RWD:
        gen_set_rate(g, btn == BTN_FWD ? 1 : -1);
        show_number(c, g->rate_idx + 1, now_ms);
        break;
    default:
        break;
    }
}

void comp_button(companion_t *c, int btn, bool pressed, uint32_t now_ms)
{
    switch (c->mode) {
    case MODE_GLIDE: button_glide(c, btn, pressed, now_ms); break;
    case MODE_STRUM: button_strum(c, btn, pressed, now_ms); break;
    case MODE_GEN:   button_gen(c, btn, pressed, now_ms);   break;
    default: break;
    }
}

static void audition_tonic(companion_t *c, uint32_t now_ms)
{
    if (c->mode == MODE_GEN && c->gen.running) {
        return;     /* the music itself is the feedback */
    }
    voices_on(&c->voices, (uint8_t)(60 + c->root_pc), 90, OWN_PREVIEW, now_ms,
              COMP_AUDITION_MS);
}

static void settings_changed(companion_t *c)
{
    if (c->mode == MODE_STRUM) {
        strum_rebuild(&c->strum, c->root_pc, c->scale, c->quality);
    }
    c->glide.zone = -1;     /* re-quantise the ribbon on its next move */
}

bool comp_func_combo(companion_t *c, int btn, uint32_t now_ms)
{
    switch (btn) {
    case BTN_FWD:
    case BTN_RWD: {
        int m = (c->mode + (btn == BTN_FWD ? 1 : MODE_COUNT - 1)) % MODE_COUNT;
        comp_set_mode(c, m, now_ms);
        return true;
    }
    case BTN_VOLUP:
    case BTN_VOLDN:
        c->root_pc = (uint8_t)((c->root_pc + (btn == BTN_VOLUP ? 1 : 11)) % 12);
        settings_changed(c);
        audition_tonic(c, now_ms);
        return true;
    case BTN_T4:
    case BTN_T1:
        c->scale = (uint8_t)((c->scale + (btn == BTN_T4 ? 1 : SCALE_COUNT - 1)) %
                             SCALE_COUNT);
        settings_changed(c);
        audition_tonic(c, now_ms);
        return true;
    case BTN_PLAY:
        c->page = (uint8_t)((c->page + 1) % PAGE_COUNT);
        if (c->page == PAGE_MODE) {
            /* back to playing: take the faders from where they are now, so
             * nothing plays or jumps by itself */
            if (c->pos_known[0]) {
                glide_seed(&c->glide, c->pos[0]);
                strum_seed(&c->strum, c->pos[0]);
            }
        }
        show_number(c, c->page == PAGE_MODE ? 0 : c->page, now_ms);
        return true;
    case BTN_T2:
        if (c->mode != MODE_STRUM) {
            return false;               /* main.c: LED brightness */
        }
        arp_next_pattern(&c->arp);
        arp_stop(&c->arp, &c->voices);
        if (c->arp.pattern != ARP_OFF) {
            if (c->pos_known[0]) {
                arp_set_rate_pos(&c->arp, c->pos[0]);
            }
            if (c->strum.degree >= 0) {
                arp_start(&c->arp, now_ms);
            }
        }
        show_number(c, c->arp.pattern, now_ms);
        return true;
    case BTN_T3:
        comp_panic(c);
        c->flash_mask  = 0x0F;
        c->flash_until = now_ms + 200u;
        return true;
    default:
        return false;
    }
}

void comp_tick(companion_t *c, uint32_t now_ms)
{
    voices_tick(&c->voices, now_ms);
    echo_tick(&c->fx, &c->voices, c->gen.bpm, now_ms);
    lfo_tick(&c->fx, &c->voices, c->gen.bpm, now_ms);
    if (c->mode == MODE_STRUM && c->strum.degree >= 0 && c->strum.n > 0) {
        arp_tick(&c->arp, &c->voices, c->strum.strings, c->strum.n,
                 c->gen.bpm, now_ms);
    }
    if (c->mode == MODE_GLIDE) {
        glide_tick(&c->glide, &c->voices, now_ms);
    } else if (c->mode == MODE_GEN) {
        gen_tick(&c->gen, &c->voices, c->root_pc, c->scale, c->quality, now_ms);
    }
}

void comp_ext_rt(companion_t *c, uint8_t rt, uint32_t now_ms)
{
    if (c->mode != MODE_GEN) {
        /* track the clock so GEN starts in step, but never play from here */
        if (rt == 0xF8) {
            gen_track_clock(&c->gen, now_ms);   /* tempo for echo/LFO/arp */
        }
        return;
    }
    gen_ext_rt(&c->gen, &c->voices, rt, c->root_pc, c->scale, c->quality, now_ms);
}

void comp_panic(companion_t *c)
{
    glide_silence(&c->glide, &c->voices);
    c->glide.hold = false;
    strum_silence(&c->strum, &c->voices);
    if (!c->strum.held) {
        c->strum.degree = -1;
        c->strum.n      = 0;
    }
    gen_stop(&c->gen, &c->voices);
    arp_stop(&c->arp, &c->voices);
    echo_clear(&c->fx);
    voices_all_off(&c->voices);
    voices_cc(&c->voices, 64, 0);   /* sustain off */
}

void comp_leds(const companion_t *c, uint32_t now_ms, bool func_held,
               uint8_t centre[4], bool track[4])
{
    bool blink = ((now_ms / 250u) & 1u) != 0;

    for (int i = 0; i < 4; i++) {
        centre[i] = 0;
        track[i]  = false;
    }

    if (func_held) {
        /* settings peek: scale 1..8 on the track row, root in binary on the
         * centre column (bottom LED = 1) */
        int n = c->scale;
        track[n & 3] = (n < 4) ? true : blink;
        for (int i = 0; i < 4; i++) {
            centre[i] = ((c->root_pc >> (3 - i)) & 1u) ? 2 : 0;
        }
        return;
    }

    /* centre column: which mode (top three LEDs) + its latch/run state */
    centre[c->mode] = 2;
    switch (c->mode) {
    case MODE_GLIDE:
        centre[3] = c->glide.hold ? 2 : 0;
        break;
    case MODE_STRUM:
        centre[3] = c->strum.latch ? 2 : 0;
        break;
    case MODE_GEN:
        if (c->gen.running) {
            centre[3] = ((int32_t)(c->gen.beat_flash_until - now_ms) > 0) ? 2 : 1;
        }
        break;
    default:
        break;
    }

    /* track row: a recent change wins, then the mode's own display */
    if ((int32_t)(c->flash_until - now_ms) > 0) {
        bool on = (c->flash_mask & 0x80u) ? blink : true;
        for (int i = 0; i < 4; i++) {
            track[i] = ((c->flash_mask >> i) & 1u) ? on : false;
        }
        return;
    }
    if (c->page != PAGE_MODE) {
        /* a knobs page is up: its number pulses slowly on the track row */
        track[c->page - 1] = ((now_ms / 500u) & 1u) != 0;
        return;
    }
    switch (c->mode) {
    case MODE_GLIDE: {
        track[(c->glide.range_oct - 1) & 3] = true;
        int q = glide_quarter(&c->glide);
        if (q >= 0) {
            track[q] = !track[q] || blink;   /* the sounding quarter blinks over the range LED */
        }
        break;
    }
    case MODE_STRUM:
        if (c->strum.degree >= 0 && c->strum.degree < 4) {
            track[c->strum.degree] = true;
        } else if (c->strum.degree >= 4) {
            track[c->strum.degree - 4] = blink;
        }
        break;
    case MODE_GEN:
        if (c->gen.running) {
            int last = (c->gen.step + c->gen.loop_len - 1) % c->gen.loop_len;
            int q = (last * 4) / c->gen.loop_len;
            track[q] = c->gen.freeze ? blink : true;
        } else {
            track[c->gen.loop_len == 4 ? 0 : c->gen.loop_len == 8 ? 1 : 2] = true;
            track[3] = c->gen.freeze;
        }
        break;
    default:
        break;
    }
}
