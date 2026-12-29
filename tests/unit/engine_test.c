/* SPDX-License-Identifier: MPL-2.0
 * The app on a stub platform: what it sends to the synth, to MIDI and to flash. No submodule, no toolchain.
 *   cc -std=gnu11 -I tests/unit -I app -I app/dsp tests/unit/engine_test.c -o /tmp/lk_test && /tmp/lk_test */
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "app.c"

static uint32_t t_ms, t_buttons, t_keys;
static int32_t t_enc[NE];
static uint32_t in_q[64], in_w, in_r;
static uint32_t midi_out[256], n_midi_out;
static uint8_t sysex_out[256];
static uint32_t n_star_saves;
static uint8_t sounding[16][128];        /* notes the synth holds, by channel */
static uint8_t pedal[16];
static int failed;

volatile uint8_t gm_voices;
volatile uint8_t gm_program[GM_NCH];
volatile float gm_level;
int gm_init(void) { return 0; }
void gm_render(int32_t *lr, uint32_t n, uint32_t g) { (void)lr; (void)n; (void)g; }
void gm_skip(int32_t *lr, uint32_t n) { (void)lr; (void)n; }
void gm_overload(void) {}
void gm_panic(void) {}
void gm_midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    uint32_t ch = st & 15u;
    if ((st & 0xF0u) == 0x90u)
        sounding[ch][d1] = 1;
    else if ((st & 0xF0u) == 0x80u)
        sounding[ch][d1] = 0;
    else if ((st & 0xF0u) == 0xB0u && d1 == 123u)
        memset(sounding[ch], 0, sizeof sounding[ch]);
    else if ((st & 0xF0u) == 0xB0u && d1 == 64u)
        pedal[ch] = (uint8_t)d2;
}

uint32_t plat_ms(void) { return t_ms; }
uint32_t plat_buttons(void) { return t_buttons; }
uint32_t touch_keys(void) { return t_keys; }
int plat_enc(int k) { int d = t_enc[k]; t_enc[k] = 0; return d; }
int plat_midi_in(uint32_t *pkt, int *port)
{
    if (in_r == in_w)
        return 0;
    *pkt = in_q[in_r++ % 64u];
    *port = 0;
    return 1;
}
void plat_midi_send(uint32_t pkt, uint32_t to) { (void)to; midi_out[n_midi_out++ % 256u] = pkt; }
int plat_sysex_send(const uint8_t *f, uint32_t n) { memcpy(sysex_out, f, n); return 0; }
int plat_store_load(uint32_t obj, void *dst, uint32_t max) { (void)obj; (void)dst; (void)max; return -1; }
int plat_store_save(uint32_t obj, const void *src, uint32_t len)
{
    (void)src; (void)len;
    n_star_saves += obj == OBJ_STARS;
    return 0;
}

#define CHECK(got, want) check(__LINE__, #got, (long)(got), (long)(want))
static void check(int line, const char *what, long got, long want)
{
    if (got == want)
        return;
    failed++;
    printf("engine_test.c:%d: %s = %ld, expected %ld\n", line, what, got, want);
}

static void run(uint32_t ms)
{
    while (ms--) {
        t_ms++;
        app_tick();
        app_frame();
    }
}
static void press(uint32_t button)
{
    t_buttons = 1u << button;
    run(2);
    t_buttons = 0;
    run(2);
}
static void midi(uint32_t st, uint32_t d1, uint32_t d2) { in_q[in_w++ % 64u] = st << 8 | d1 << 16 | d2 << 24; run(2); }
static void boot(void)
{
    memset(sounding, 0, sizeof sounding);
    memset(pedal, 0, sizeof pedal);
    app_init();
    app_ui_init();
    transport_stop();
    run(2);
}
static int cc_sent(uint32_t cc)          /* the last value sent on Ch 16 since n_midi_out = 0, -1 none */
{
    int v = -1;
    for (uint32_t i = 0; i < n_midi_out; i++)
        if ((midi_out[i] >> 8 & 0xFFu) == 0xBFu && (midi_out[i] >> 16 & 0xFFu) == cc)
            v = (int)(midi_out[i] >> 24);
    return v;
}
static void upload(uint8_t slot)
{
    uint8_t m[28] = {0x7D, 'L', 'K', 0x02, slot, 50, 0, 'N', 'e', 'w'};
    m[23] = 2;
    m[24] = 60; m[25] = 2; m[26] = 62; m[27] = 2;
    CHECK(app_sysex(m, sizeof m), 1);
}

static void test_layer_of_held_octave(uint8_t voice, uint8_t lower_layer)
{
    boot();
    cfg.voice = voice;
    cfg.sustain_idx = 0;
    piano_note_on(60, 100, 0);
    piano_note_on(72, 100, 0);
    CHECK(sounding[2][lower_layer], 1);
    if (voice == 1u) {                   /* Concert Grand: letting go of C4 leaves C5's layer */
        piano_note_off(60, 0);
        CHECK(sounding[2][72], 1);
        piano_note_off(72, 0);
    } else {                             /* Toy Piano: letting go of C5 leaves C4's sparkle */
        piano_note_off(72, 0);
        CHECK(sounding[2][72], 1);
        piano_note_off(60, 0);
    }
    CHECK(sounding[2][60] + sounding[2][72] + sounding[2][84], 0);
}

static void test_duet_switched_while_held(void)
{
    boot();
    cfg.sustain_idx = 0;
    midi(0x90, 64, 100);
    select_duet_mode(1);
    midi(0x80, 64, 0);
    CHECK(sounding[0][64], 0);
    CHECK(note_held[64], 0);
    midi(0x90, 65, 100);
    CHECK(sounding[3][65], 1);
    select_duet_mode(-1);
    midi(0x80, 65, 0);
    CHECK(sounding[3][65], 0);
}

static void test_pedal(void)
{
    boot();
    midi(0xB0, 64, 127);
    CHECK(pedal[0] && pedal[2] && pedal[3], 1);
    transport_stop();
    CHECK(pedal[0] || pedal[2] || pedal[3], 0);
}

static void test_stars_follow_the_song(void)
{
    static const uint8_t DEL[] = {0x7D, 'L', 'K', 0x03, 2};
    uint32_t custom = CUSTOM_SONG_BASE + 2u, rec = REC_SONG_BASE;
    boot();
    upload(2);
    stars.song_stars[custom] = 3;
    upload(2);
    CHECK(stars.song_stars[custom], 0);
    stars.song_stars[custom] = 2;
    app_sysex(DEL, sizeof DEL);
    CHECK(stars.song_stars[custom], 0);

    stars.song_stars[rec] = 3;
    stars.song_stars[0] = 3;
    cfg.rec_slot = 0;
    press(B_REC);
    t_keys = 1u << 7;
    run(5);
    t_keys = 0;
    run(5);
    press(B_REC);
    CHECK(cfg.song, rec);
    CHECK(stars.song_stars[rec], 0);
    stars.song_stars[rec] = 1;
    rec_clear_slot(0);
    CHECK(stars.song_stars[rec], 0);
    CHECK(stars.song_stars[0], 3);
}

static void test_streak_past_the_byte(void)
{
    static const uint8_t GET[] = {0x7D, 'L', 'K', 0x05};
    boot();
    cfg.timing_mode = TIMING_OFF;
    press(B_PLAY);
    cur_streak = stars.best_streak = 127;
    stars_dirty = 0;
    piano_note_on(64, 100, 0);
    CHECK(stars.best_streak, 128);
    app_sysex(GET, sizeof GET);
    CHECK(sysex_out[6], 127);            /* not 128 & 0x7F = 0 */

    cur_streak = stars.best_streak = 255;
    stars_flush_if_dirty();
    n_star_saves = 0;
    piano_note_on((uint8_t)active_target_note(), 100, 0);
    run(2);
    CHECK(cur_streak, 256);
    CHECK(n_star_saves, 0);              /* a full counter writes the flash no more */
}

static void test_short_patterns_reach_the_end(void)
{
    rec_slot_t *r = &rec_slots[0];
    uint8_t idx = 255, n;
    uint16_t s, e, next = 0, i;
    boot();
    r->magic = REC_MAGIC;
    r->count = REC_MAX_EVENTS;
    for (i = 0; i < REC_MAX_EVENTS; i++)
        r->ev[i] = (rec_ev_t){100, 60, (uint8_t)(i & 1u ? 0u : 100u)};
    compute_section_bounds((uint8_t)REC_SONG_BASE, PAT_SHORT, 0, &idx, &s, &e, &n);
    CHECK(e, 128);
    for (idx = 0, i = 0; i < n; i++, idx = (uint8_t)i) {
        compute_section_bounds((uint8_t)REC_SONG_BASE, PAT_SHORT, 0, &idx, &s, &e, &n);
        CHECK(s, next);
        next = e;
    }
}

static void test_built_in_sections_cover_every_note(void)
{
    static const uint8_t SIZES[] = {PAT_FULL, PAT_SHORT, PAT_MED, PAT_LONG};
    for (uint8_t song = 0; song < NSONGS; song++)
        for (uint32_t z = 0; z < sizeof SIZES; z++) {
            uint8_t n = 1;
            uint16_t s, e, next = 0;
            for (uint8_t i = 0; i < n; i++) {
                uint8_t idx = i;
                compute_section_bounds(song, SIZES[z], 0, &idx, &s, &e, &n);
                CHECK(s, next);
                CHECK(e > s, 1);
                next = e;
            }
            CHECK(next, SONGS[song].count);
        }
}

static void test_play_says_the_song_again(void)
{
    boot();
    select_song(4);
    run(2);
    n_midi_out = 0;                      /* a browser connects now */
    press(B_PLAY);
    CHECK(cc_sent(MIDI_CC_SYNC_SONG), 4);
    CHECK(cc_sent(MIDI_CC_SYNC_TEMPO), 50);
    CHECK(cc_sent(MIDI_CC_SYNC_STATE), PLAY_LEARN);
}

static void test_recordings_page_while_playing(void)
{
    boot();
    rec_slots[1].magic = 0;
    press(B_PLAY);
    for (int i = 0; i < 5; i++)
        piano_note_on((uint8_t)active_target_note(), 100, 0);
    CHECK(play_step, 5);
    press(B_SEQ);
    t_enc[EN_K1] = 1;                    /* on to My Song 2: empty */
    run(2);
    CHECK(cfg.song, REC_SONG_BASE + 1u);
    CHECK(play_state, PLAY_IDLE);        /* not "playing" with no key to press */
}

int main(void)
{
    test_layer_of_held_octave(1, 60);
    test_layer_of_held_octave(3, 72);
    test_duet_switched_while_held();
    test_pedal();
    test_stars_follow_the_song();
    test_streak_past_the_byte();
    test_short_patterns_reach_the_end();
    test_built_in_sections_cover_every_note();
    test_play_says_the_song_again();
    test_recordings_page_while_playing();
    printf(failed ? "%d checks FAILED\n" : "engine: all checks passed\n", failed);
    return failed != 0;
}
