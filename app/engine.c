/* SPDX-License-Identifier: MPL-2.0
 * Little Keys v2.0 — Musical engine: dry & sculpted Sonivox EAS pianos, software default sustain,
 * 22 built-in + 16 custom uploaded + 4 recorded songs, Learn/Demo/Echo/Finish-the-Line/Simon-Says,
 * gentle backing chords, star progress, Duet companion voice for Xkey, woodblock metronome,
 * SysEx song uploader & recording exporter, idle wave & auto-dim sleep timer. */

#include "icons.h"
#include "voices.h"
#include "songs.h"

config_t cfg;
rec_slot_t PLAT_POOL rec_slots[NREC_SLOTS];
stars_t stars;
custom_bank_t PLAT_POOL custom_banks[NCUSTOM_BANKS];
uint8_t cfg_dirty;
static uint8_t stars_dirty;

/* Runtime playback states shared between main loop and 1 kHz app_tick() */
enum {
    PLAY_IDLE = 0,
    PLAY_LEARN = 1,
    PLAY_DEMO = 2,
    PLAY_REC_PLAY = 3,
    PLAY_ECHO_DEMO = 4,                  /* Echo: FM-1 plays pattern once */
    PLAY_ECHO_GAP = 5,                   /* Echo: short pause ("YOUR TURN!") */
    PLAY_ECHO_WAIT = 6,                  /* Echo: user repeats pattern */
    PLAY_PASS_DONE = 7,                  /* Brief pause before repeat / grow */
    PLAY_FINISH_DEMO = 8,                /* Finish-the-Line: FM-1 plays phrase lead-in */
    PLAY_FINISH_WAIT = 9,                /* Finish-the-Line: child plays the final punchline note! */
    PLAY_SIMON_DEMO = 10,                /* Simon Says: watch & listen to sequence */
    PLAY_SIMON_GAP = 11,                 /* Simon Says: brief breath */
    PLAY_SIMON_WAIT = 12                 /* Simon Says: child repeats sequence */
};
enum { REC_OFF = 0, REC_ARMED = 1, REC_ACTIVE = 2 };
enum { TIME_NONE = 0, TIME_GOOD = 1, TIME_EARLY = 2, TIME_LATE = 3 };
enum {
    PASS_NONE = 0, PASS_DONE = 1, PASS_GREW = 2, PASS_RETRY = 3,
    PASS_YOUR_TURN = 4, PASS_FINISH_IT = 5, PASS_SIMON_UP = 6, PASS_SIMON_OVER = 7,
    PASS_STAR = 8
};

static volatile uint8_t in_tick;
static volatile uint8_t synth_ok;

/* Active note tracking for default sustain + sculpted layers + duet + backing chords */
static uint8_t note_held[128];
static uint16_t note_rel_ms[128];
static uint8_t duet_held[128];
static uint16_t duet_rel_ms[128];
static uint8_t demo_held[128];
static uint8_t chord_notes[3];
static uint8_t chord_count;
static uint16_t chord_rel_ms;
static uint8_t layer_note[128];          /* the Ch 2 layer note each main note sounds (0 = none) */

/* Playback, Section & Progressive Pattern state */
static uint8_t play_state;
static uint16_t play_step;
static uint8_t sec_idx;
static uint8_t grow_lvl;
static uint16_t sec_start;
static uint16_t sec_end;
static uint8_t sec_count;
static uint16_t finish_phrase_end;       /* end index of current phrase in Finish-the-Line */
static uint32_t play_timer_ms;
static uint32_t demo_step_dur_ms;        /* duration of currently sounding demo note for Falling Notes */
static uint32_t fall_step_ms;            /* timestamp of last interactive step advance (160ms glide) */
static uint32_t fall_step_dur_ms;
static int16_t demo_cur_note = -1;

/* Rising rainbow note trails for Free Play / Idle on the FM-1 screen */
#define NFREE_TRAILS 16u
typedef struct {
    uint8_t active;
    uint8_t held;
    uint8_t note;
    uint32_t start_ms;
    uint32_t end_ms;
} free_trail_t;
static free_trail_t free_trails[NFREE_TRAILS];
static uint8_t free_trail_wr;
static uint16_t demo_gate_ms;
static uint8_t celebrate_step;
static uint16_t celebrate_ms;
static uint8_t pass_event;
static uint8_t pass_next_state;
static uint8_t last_earned_stars;

/* Simon Says game state */
static uint8_t simon_seq[SIMON_MAX_LEN];
static uint8_t simon_len;
static uint8_t simon_pos;
static uint8_t simon_misses;
static uint32_t simon_rng = 0x51A09C3Du;

/* Memorize, Wrong-Key, Correct-Flash, Streak & On-Time Alert state */
static uint8_t mem_revealed;
static int16_t wrong_note = -1;
static uint16_t wrong_flash_ms;
static uint16_t correct_flash_ms;
static uint16_t section_mistakes;
static uint16_t cur_streak;
static uint8_t timing_armed;
static uint32_t step_anchor_ms;
static uint32_t step_expected_ms;
static uint8_t late_alerted;
static uint8_t timing_status;
static uint16_t timing_flash_ms;
static uint16_t timing_red_ms;
static uint16_t section_on_time;
static uint16_t section_timing_misses;

/* Metronome state (Ch 10 woodblock + LFO LED beat pulse) */
static uint32_t metro_ms;
static uint8_t metro_beat;
static uint8_t metro_cur_beat;
static uint16_t metro_led_ms;
static uint32_t metro_ticks;

/* Recording state */
static uint8_t rec_state;
static uint32_t rec_last_ms;
static rec_slot_t PLAT_POOL rec_work;

/* Activity, Idle Wave & Auto-Dim Sleep state */
static uint32_t last_activity_ms;
static uint8_t is_asleep;

/* Ch 16 remote panel control (USB & Bluetooth MIDI) + UI indicators */
static uint32_t midi_btn_press;
static int32_t midi_enc_delta[NE];
static int16_t last_played_note = -1;
static uint8_t ui_need_redraw = 1;

static uint32_t lock_enter(void) { return in_tick ? 0u : plat_lock(); }
static void lock_leave(uint32_t f) { if (!in_tick) plat_unlock(f); }

static void touch_activity(void)
{
    last_activity_ms = plat_ms();
    if (is_asleep) {
        is_asleep = 0;
        plat_backlight(PLAT_BACKLIGHT_FULL);
        ui_need_redraw = 1;
    }
}

/* Low-level write to Sonivox EAS (must be called under lock or inside app_tick) */
static void eas_raw(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (synth_ok)
        gm_midi(st, d1, d2);
}

static void apply_voice_locked(uint8_t voice_idx)
{
    const piano_voice_t *v = &VOICES[voice_idx % NVOICES];
    /* Ch 0: Main dry melody voice */
    eas_raw(0xC0u, v->gm_prog, 0u);
    eas_raw(0xB0u, 7u, v->flags == VFLAG_FELT ? 104u : 118u);
    eas_raw(0xB0u, 74u, v->flags == VFLAG_FELT ? 42u : 64u); /* warm brightness for Felt Piano */
    eas_raw(0xB0u, 91u, 0u);
    eas_raw(0xB0u, 93u, 0u);

    /* Ch 1: Gentle backing chord accompaniment (Soft Rhodes EP) */
    eas_raw(0xC1u, 4u, 0u);
    eas_raw(0xB1u, 7u, 62u);
    eas_raw(0xB1u, 91u, 0u);
    eas_raw(0xB1u, 93u, 0u);

    /* Ch 2: Sculpted harmonic layer (Concert Grand shimmer / Toy Piano sparkle) */
    if (v->flags == VFLAG_CONCERT) {
        eas_raw(0xC2u, 1u, 0u);          /* Bright Piano layer */
        eas_raw(0xB2u, 7u, 78u);
        eas_raw(0xB2u, 10u, 82u);        /* slight stereo spread */
    } else if (v->flags == VFLAG_TOY) {
        eas_raw(0xC2u, 9u, 0u);          /* Glockenspiel sparkle layer */
        eas_raw(0xB2u, 7u, 76u);
        eas_raw(0xB2u, 10u, 64u);
    } else {
        eas_raw(0xC2u, v->gm_prog, 0u);
        eas_raw(0xB2u, 7u, 0u);
    }
    eas_raw(0xB2u, 91u, 0u);
    eas_raw(0xB2u, 93u, 0u);

    /* Ch 3: Duet companion voice for external MIDI keyboards (CME Xkey) */
    {
        uint8_t dprog = (cfg.duet_mode >= 1u && cfg.duet_mode < NDUET_MODES)
                        ? DUET_GM_PROGS[cfg.duet_mode - 1u] : 4u;
        eas_raw(0xC3u, dprog, 0u);
        eas_raw(0xB3u, 7u, 100u);
        eas_raw(0xB3u, 91u, 0u);
        eas_raw(0xB3u, 93u, 0u);
    }

    /* Ch 10 (index 9): Percussion (Woodblock metronome + Conga/Claves alerts) */
    eas_raw(0xB9u, 7u, 110u);
    eas_raw(0xB9u, 91u, 0u);
    eas_raw(0xB9u, 93u, 0u);
}

static void apply_voice(uint8_t voice_idx)
{
    uint32_t f = lock_enter();
    apply_voice_locked(voice_idx);
    lock_leave(f);
}

/* Sound/release main voice (handling Concert Grand / Felt / Toy Piano sculpting cleanly) */
static void voice_note_on_locked(uint8_t note, uint8_t vel)
{
    const piano_voice_t *v = &VOICES[cfg.voice % NVOICES];
    uint8_t v0 = vel;
    if (v->flags == VFLAG_FELT)
        v0 = (uint8_t)((vel * 68u) / 100u);
    eas_raw(0x90u, note, v0);
    if (v->flags == VFLAG_CONCERT) {
        eas_raw(0x92u, note, (uint8_t)((vel * 65u) / 100u));
        layer_note[note] = note;
    } else if (v->flags == VFLAG_TOY) {
        uint8_t hi = (uint8_t)(note + 12u <= 108u ? note + 12u : note);
        eas_raw(0x92u, hi, (uint8_t)((vel * 55u) / 100u));
        layer_note[note] = hi;
    }
}

static void voice_note_off_locked(uint8_t note)
{
    eas_raw(0x80u, note, 0u);
    if (layer_note[note]) {
        eas_raw(0x82u, layer_note[note], 0u);
        layer_note[note] = 0;
    }
}

/* Gentle backing chord accompaniment on Ch 1 */
static void clear_chord_locked(void)
{
    uint8_t i;
    for (i = 0; i < chord_count; i++)
        eas_raw(0x81u, chord_notes[i], 0u);
    chord_count = 0;
    chord_rel_ms = 0;
}

static void play_backing_chord_locked(uint8_t melody_note)
{
    uint8_t pc = (uint8_t)(melody_note % 12u);
    uint8_t root = 48u;                  /* C3 */
    uint8_t third = 52u;                 /* E3 */
    uint8_t fifth = 55u;                 /* G3 */
    if (!cfg.chords)
        return;
    clear_chord_locked();
    /* Black-key pentatonic songs use lush F# major / C# major backing chords */
    if (pc == 1u || pc == 3u || pc == 6u || pc == 8u || pc == 10u) {
        if (pc == 1u || pc == 8u) {      /* C# / G# -> C# major */
            root = 49u; third = 53u; fifth = 56u;
        } else {                         /* F# / A# / D# -> F# major */
            root = 42u; third = 46u; fifth = 49u;
        }
    } else {
        /* C major diatonic harmony */
        if (pc == 5u || pc == 9u) {      /* F / A -> F major */
            root = 41u; third = 45u; fifth = 48u;
        } else if (pc == 2u || pc == 11u) { /* D / B -> G major */
            root = 43u; third = 47u; fifth = 50u;
        } else {                         /* C / E / G -> C major */
            root = 48u; third = 52u; fifth = 55u;
        }
    }
    chord_notes[0] = root;
    chord_notes[1] = third;
    chord_notes[2] = fifth;
    chord_count = 3;
    eas_raw(0x91u, root, 56u);
    eas_raw(0x91u, third, 50u);
    eas_raw(0x91u, fifth, 52u);
    chord_rel_ms = 720u;
}

static void sustain_pedal_locked(uint32_t v)
{
    eas_raw(0xB0u, 64u, v);
    eas_raw(0xB2u, 64u, v);
    eas_raw(0xB3u, 64u, v);
}

static void clear_all_notes_locked(void)
{
    uint32_t i;
    for (i = 0; i < 128u; i++) {
        if (note_held[i] || note_rel_ms[i] || demo_held[i])
            voice_note_off_locked((uint8_t)i);
        if (duet_held[i] || duet_rel_ms[i])
            eas_raw(0x83u, i, 0u);
        note_held[i] = 0;
        note_rel_ms[i] = 0;
        duet_held[i] = 0;
        duet_rel_ms[i] = 0;
        demo_held[i] = 0;
    }
    clear_chord_locked();
    demo_cur_note = -1;
    demo_gate_ms = 0;
    sustain_pedal_locked(0u);
    eas_raw(0xB0u, 123u, 0u);
    eas_raw(0xB1u, 123u, 0u);
    eas_raw(0xB2u, 123u, 0u);
    eas_raw(0xB3u, 123u, 0u);
}

static void clear_all_notes(void)
{
    uint32_t f = lock_enter();
    clear_all_notes_locked();
    lock_leave(f);
}

static void alert_wrong_sound_locked(void)
{
    if (cfg.wrong_sound)
        eas_raw(0x99u, 64u, 96u);        /* GM Low Conga: warm unmistakable "oops" bonk */
}

static void alert_timing_sound_locked(void)
{
    if (cfg.wrong_sound)
        eas_raw(0x99u, 75u, 78u);        /* GM Claves: crisp off-beat tap */
}

static void metronome_reset_locked(void)
{
    metro_beat = 0;
    metro_cur_beat = 0;
    metro_ms = 0;
    metro_led_ms = 0;
}

/* --- Song / Custom Song / Recording helpers --- */
static int song_is_custom(uint8_t song_idx)
{
    return song_idx >= CUSTOM_SONG_BASE && song_idx < REC_SONG_BASE;
}

static int song_is_rec(uint8_t song_idx)
{
    return song_idx >= REC_SONG_BASE && song_idx < TOTAL_SONGS;
}

static const custom_song_t *custom_song_get(uint8_t cslot)
{
    if (cslot >= NCUSTOM_SONGS)
        return 0;
    const custom_bank_t *b = &custom_banks[cslot / NCUSTOM_PER_BANK];
    if (b->magic != CUST_MAGIC)
        return 0;
    return &b->songs[cslot % NCUSTOM_PER_BANK];
}

static uint16_t custom_song_count_used(void)
{
    uint16_t n = 0;
    uint8_t i;
    for (i = 0; i < NCUSTOM_SONGS; i++) {
        const custom_song_t *c = custom_song_get(i);
        if (c && c->count > 0)
            n++;
    }
    return n;
}

static uint16_t rec_note_on_count(uint8_t slot)
{
    uint16_t i, n = 0;
    if (slot >= NREC_SLOTS || rec_slots[slot].magic != REC_MAGIC)
        return 0;
    for (i = 0; i < rec_slots[slot].count && i < REC_MAX_EVENTS; i++) {
        if (rec_slots[slot].ev[i].vel > 0)
            n++;
    }
    return n;
}

static int16_t rec_nth_note_on(uint8_t slot, uint16_t idx)
{
    uint16_t i, n = 0;
    if (slot >= NREC_SLOTS || rec_slots[slot].magic != REC_MAGIC)
        return -1;
    for (i = 0; i < rec_slots[slot].count && i < REC_MAX_EVENTS; i++) {
        if (rec_slots[slot].ev[i].vel > 0) {
            if (n == idx)
                return (int16_t)rec_slots[slot].ev[i].note;
            n++;
        }
    }
    return -1;
}

static uint32_t rec_step_dur_ms(uint8_t slot, uint16_t idx)
{
    uint16_t i, n = 0;
    uint32_t acc = 0;
    int counting = 0;
    if (slot >= NREC_SLOTS || rec_slots[slot].magic != REC_MAGIC)
        return 500u;
    for (i = 0; i < rec_slots[slot].count && i < REC_MAX_EVENTS; i++) {
        const rec_ev_t *ev = &rec_slots[slot].ev[i];
        if (counting)
            acc += ev->dt_ms;
        if (ev->vel > 0) {
            if (counting) {
                if (acc < 150u) acc = 150u;
                if (acc > 4000u) acc = 4000u;
                return acc;
            }
            if (n == idx)
                counting = 1;
            n++;
        }
    }
    return 500u;
}

static uint16_t song_step_count(uint8_t song_idx)
{
    if (song_idx < NSONGS)
        return SONGS[song_idx].count;
    if (song_is_custom(song_idx)) {
        const custom_song_t *c = custom_song_get((uint8_t)(song_idx - CUSTOM_SONG_BASE));
        return c ? c->count : 0u;
    }
    if (song_is_rec(song_idx))
        return rec_note_on_count((uint8_t)(song_idx - REC_SONG_BASE));
    return 0;
}

static int16_t song_step_note(uint8_t song_idx, uint16_t step)
{
    if (song_idx < NSONGS) {
        if (step < SONGS[song_idx].count)
            return (int16_t)SONGS[song_idx].notes[step].note;
        return -1;
    }
    if (song_is_custom(song_idx)) {
        const custom_song_t *c = custom_song_get((uint8_t)(song_idx - CUSTOM_SONG_BASE));
        if (c && step < c->count && step < CUSTOM_MAX_NOTES)
            return (int16_t)c->notes[step];
        return -1;
    }
    if (song_is_rec(song_idx))
        return rec_nth_note_on((uint8_t)(song_idx - REC_SONG_BASE), step);
    return -1;
}

static uint32_t song_step_dur_ms(uint8_t song_idx, uint16_t step)
{
    uint32_t bpm = cfg.tempo ? (uint32_t)cfg.tempo : 100u;
    uint32_t eighth_ms = 30000u / bpm;
    if (song_idx < NSONGS) {
        if (step < SONGS[song_idx].count) {
            uint32_t dur = SONGS[song_idx].notes[step].dur;
            return eighth_ms * (dur ? dur : 2u);
        }
        return eighth_ms * 2u;
    }
    if (song_is_custom(song_idx)) {
        const custom_song_t *c = custom_song_get((uint8_t)(song_idx - CUSTOM_SONG_BASE));
        if (c && step < c->count && step < CUSTOM_MAX_NOTES) {
            uint32_t dur = c->durs[step];
            return eighth_ms * (dur ? dur : 2u);
        }
        return eighth_ms * 2u;
    }
    if (song_is_rec(song_idx))
        return rec_step_dur_ms((uint8_t)(song_idx - REC_SONG_BASE), step);
    return eighth_ms * 2u;
}

static uint8_t song_icon_id(uint8_t song_idx)
{
    if (song_idx < NSONGS)
        return SONGS[song_idx].icon < NICONS ? SONGS[song_idx].icon : ICON_NOTE;
    if (song_is_custom(song_idx)) {
        const custom_song_t *c = custom_song_get((uint8_t)(song_idx - CUSTOM_SONG_BASE));
        return (c && c->icon < NICONS) ? c->icon : ICON_NOTE;
    }
    return ICON_MIC;
}

static uint32_t timing_tol_ms(uint32_t exp_ms)
{
    uint32_t tol;
    if (cfg.timing_mode == TIMING_STRICT) {
        tol = (exp_ms * 24u) / 100u;
        if (tol < 80u) tol = 80u;
        if (tol > 320u) tol = 320u;
        return tol;
    }
    if (cfg.timing_mode == TIMING_EASY) {
        tol = (exp_ms * 42u) / 100u;
        if (tol < 140u) tol = 140u;
        if (tol > 550u) tol = 550u;
        return tol;
    }
    return 0u;
}

/* --- Musical Section, Phrase & Progressive Pattern Slicing --- */
#define MAX_SHORT_SECS 32u               /* 16 phrases (128 recorded notes) in halves */

static uint16_t song_next_phrase_end(uint8_t song_idx, uint16_t pos, uint16_t limit)
{
    uint8_t i;
    if (song_idx < NSONGS && SONGS[song_idx].nphrases > 0) {
        for (i = 0; i < SONGS[song_idx].nphrases; i++) {
            uint16_t p = SONGS[song_idx].phrases[i];
            if (p > pos)
                return p < limit ? p : limit;
        }
        return limit;
    }
    /* Custom/recorded songs: 4-note phrases for Finish-the-Line */
    return (pos + 4u < limit) ? (uint16_t)(pos + 4u) : limit;
}

static void compute_section_bounds(uint8_t song_idx, uint8_t pat_size, uint8_t grow,
                                   uint8_t *io_sec, uint16_t *out_s, uint16_t *out_e, uint8_t *out_n)
{
    uint16_t total = song_step_count(song_idx);
    uint16_t phr[17];
    uint8_t np = 0;
    uint16_t sh_s[MAX_SHORT_SECS], sh_e[MAX_SHORT_SECS];
    uint8_t nsh = 0;
    uint8_t i, s;

    if (total == 0) {
        *io_sec = 0;
        *out_s = 0;
        *out_e = 0;
        *out_n = 1;
        return;
    }

    if (song_idx < NSONGS && SONGS[song_idx].nphrases > 0) {
        np = SONGS[song_idx].nphrases;
        if (np > 8u) np = 8u;
        for (i = 0; i < np; i++)
            phr[i] = SONGS[song_idx].phrases[i];
        phr[np] = total;
    } else {
        uint16_t pos = 0;
        while (pos < total && np < 16u) {
            phr[np++] = pos;
            pos = (uint16_t)(pos + 8u);
        }
        phr[np] = total;
    }

    for (i = 0; i < np && nsh < MAX_SHORT_SECS; i++) {
        uint16_t a = phr[i];
        uint16_t b = phr[i + 1u];
        uint16_t len = (b > a) ? (uint16_t)(b - a) : 0u;
        if (len == 0)
            continue;
        if (len <= 5u) {
            sh_s[nsh] = a;
            sh_e[nsh] = b;
            nsh++;
        } else if (len <= 10u && nsh + 1u < MAX_SHORT_SECS) {
            uint16_t mid = (uint16_t)(a + (len + 1u) / 2u);
            sh_s[nsh] = a;
            sh_e[nsh] = mid;
            nsh++;
            sh_s[nsh] = mid;
            sh_e[nsh] = b;
            nsh++;
        } else {
            uint16_t cur = a;
            while (cur < b && nsh < MAX_SHORT_SECS) {
                uint16_t nxt = (uint16_t)(cur + 4u);
                if (nxt > b || (b - nxt) < 2u || nsh + 1u == MAX_SHORT_SECS)
                    nxt = b;
                sh_s[nsh] = cur;
                sh_e[nsh] = nxt;
                nsh++;
                cur = nxt;
            }
        }
    }
    if (nsh == 0) {
        sh_s[0] = 0;
        sh_e[0] = total;
        nsh = 1;
    }

    if (pat_size == PAT_FULL) {
        *io_sec = 0;
        *out_s = 0;
        *out_e = total;
        *out_n = 1;
    } else if (pat_size == PAT_SHORT) {
        s = *io_sec < nsh ? *io_sec : (uint8_t)(nsh - 1u);
        *io_sec = s;
        *out_s = sh_s[s];
        *out_e = sh_e[s];
        *out_n = nsh;
    } else if (pat_size == PAT_MED) {
        s = *io_sec < np ? *io_sec : (uint8_t)(np - 1u);
        *io_sec = s;
        *out_s = phr[s];
        *out_e = phr[s + 1u];
        *out_n = np;
    } else if (pat_size == PAT_LONG) {
        uint8_t nl = (uint8_t)((np + 1u) / 2u);
        uint8_t p0, p1;
        if (nl == 0) nl = 1;
        s = *io_sec < nl ? *io_sec : (uint8_t)(nl - 1u);
        p0 = (uint8_t)(s * 2u);
        p1 = (uint8_t)(p0 + 2u);
        if (p1 > np) p1 = np;
        *io_sec = s;
        *out_s = phr[p0];
        *out_e = phr[p1];
        *out_n = nl;
    } else {
        static const uint8_t SPAN[4] = {1, 2, 4, 24};
        uint8_t sp = SPAN[grow < 4u ? grow : 3u];
        uint8_t end_i;
        s = *io_sec < nsh ? *io_sec : (uint8_t)(nsh - 1u);
        end_i = (uint8_t)(s + sp - 1u);
        if (end_i >= nsh)
            end_i = (uint8_t)(nsh - 1u);
        *io_sec = s;
        *out_s = sh_s[s];
        *out_e = (grow >= 3u) ? total : sh_e[end_i];
        *out_n = nsh;
    }
}

static void refresh_section_locked(void)
{
    compute_section_bounds(cfg.song, cfg.pat_size, grow_lvl, &sec_idx, &sec_start, &sec_end, &sec_count);
}

static int16_t next_demo_note(void)
{
    if (play_state == PLAY_DEMO || play_state == PLAY_ECHO_DEMO) {
        if (play_step < sec_end)
            return song_step_note(cfg.song, play_step);
        if (play_state == PLAY_DEMO && cfg.loop_sec && cfg.pat_size != PAT_FULL && sec_start < sec_end)
            return song_step_note(cfg.song, sec_start);
        return -1;
    }
    if (play_state == PLAY_FINISH_DEMO) {
        if (play_step < finish_phrase_end)
            return song_step_note(cfg.song, play_step);
        return -1;
    }
    if (play_state == PLAY_REC_PLAY && song_is_rec(cfg.song)) {
        uint8_t slot = (uint8_t)(cfg.song - REC_SONG_BASE);
        const rec_slot_t *r = &rec_slots[slot];
        uint16_t i;
        for (i = play_step; i < r->count && i < REC_MAX_EVENTS; i++) {
            if (r->ev[i].vel > 0u)
                return (int16_t)r->ev[i].note;
        }
    }
    return -1;
}

/* Current target note for any interactive play mode (Learn, Echo-Wait, Finish-Wait, Simon-Wait) */
static int16_t active_target_note(void)
{
    if (play_state == PLAY_SIMON_WAIT) {
        if (simon_pos < simon_len && simon_pos < SIMON_MAX_LEN)
            return (int16_t)simon_seq[simon_pos];
        return -1;
    }
    if (play_state == PLAY_LEARN || play_state == PLAY_ECHO_WAIT || play_state == PLAY_FINISH_WAIT)
        return song_step_note(cfg.song, play_step);
    return -1;
}

/* Simon Says random note picker (avoids 3 identical notes in a row) */
static uint8_t simon_pick_note(void)
{
    static const uint8_t WHITE_POOL[6] = {N_C4, N_D4, N_E4, N_F4, N_G4, N_A4};
    static const uint8_t BLACK_POOL[5] = {N_FS4, N_GS4, N_AS4, N_CS5, N_DS5};
    int blk = (cfg.song < NSONGS && SONGS[cfg.song].icon == ICON_KEYS);
    uint32_t x = simon_rng ^ (plat_ms() + 1u);
    uint8_t pick;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    simon_rng = x ? x : 0x51A09C3Du;
    pick = blk ? BLACK_POOL[x % 5u] : WHITE_POOL[x % 6u];
    if (simon_len >= 2u && simon_seq[simon_len - 1u] == pick && simon_seq[simon_len - 2u] == pick)
        pick = blk ? BLACK_POOL[(x + 1u) % 5u] : WHITE_POOL[(x + 1u) % 6u];
    return pick;
}

static void reset_pass_feedback_locked(void)
{
    mem_revealed = 0;
    wrong_note = -1;
    wrong_flash_ms = 0;
    correct_flash_ms = 0;
    section_mistakes = 0;
    timing_armed = 0;
    late_alerted = 0;
    timing_status = TIME_NONE;
    timing_flash_ms = 0;
    timing_red_ms = 0;
    section_on_time = 0;
    section_timing_misses = 0;
}

static void song_title_text(uint8_t song_idx, char *dst, uint32_t max_len)
{
    uint32_t i = 0;
    if (song_idx < NSONGS) {
        const char *s = SONGS[song_idx].title;
        while (s[i] && i + 1u < max_len) {
            dst[i] = s[i];
            i++;
        }
        dst[i] = 0;
    } else if (song_is_custom(song_idx)) {
        const custom_song_t *c = custom_song_get((uint8_t)(song_idx - CUSTOM_SONG_BASE));
        if (c && c->count > 0 && c->title[0]) {
            while (c->title[i] && i < 19u && i + 1u < max_len) {
                dst[i] = c->title[i];
                i++;
            }
            dst[i] = 0;
        } else {
            static const char CPFX[] = "Custom ";
            while (CPFX[i] && i + 1u < max_len) { dst[i] = CPFX[i]; i++; }
            if (i + 2u < max_len) {
                uint8_t n = (uint8_t)(song_idx - CUSTOM_SONG_BASE + 1u);
                if (n >= 10u) dst[i++] = (char)('0' + n / 10u);
                dst[i++] = (char)('0' + n % 10u);
            }
            dst[i] = 0;
        }
    } else {
        uint8_t r = (uint8_t)(song_idx - REC_SONG_BASE);
        uint16_t n = rec_note_on_count(r);
        static const char PFX[] = "My Song ";
        while (PFX[i] && i + 1u < max_len) {
            dst[i] = PFX[i];
            i++;
        }
        if (i + 1u < max_len)
            dst[i++] = (char)('1' + r);
        if (n == 0 && i + 8u < max_len) {
            static const char EMP[] = " (Empty)";
            uint32_t j = 0;
            while (EMP[j] && i + 1u < max_len)
                dst[i++] = EMP[j++];
        }
        dst[i] = 0;
    }
}

/* --- Recording capture --- */
static void rec_capture_locked(uint8_t note, uint8_t vel)
{
    uint32_t now;
    uint32_t dt;
    if (rec_state == REC_OFF)
        return;
    if (rec_state == REC_ARMED) {
        if (vel == 0)
            return;
        rec_state = REC_ACTIVE;
        rec_last_ms = plat_ms();
        rec_work.count = 0;
        rec_work.voice = cfg.voice;
        rec_work.magic = REC_MAGIC;
        dt = 0;
    } else {
        now = plat_ms();
        dt = now - rec_last_ms;
        if (dt > 60000u)
            dt = 60000u;
        rec_last_ms = now;
    }
    if (rec_work.count < REC_MAX_EVENTS) {
        rec_work.ev[rec_work.count].dt_ms = (uint16_t)dt;
        rec_work.ev[rec_work.count].note = note;
        rec_work.ev[rec_work.count].vel = vel;
        rec_work.count++;
    }
    ui_need_redraw = 1;
}

/* --- Award 1..3 stars on song/section completion (saved in main loop via stars_dirty) --- */
static void award_stars_locked(uint8_t song_idx, int full_done)
{
    uint8_t earned = 1u;
    uint32_t tot_t = (uint32_t)section_on_time + (uint32_t)section_timing_misses;
    if (!full_done || song_idx >= 64u)
        return;
    if (section_mistakes == 0u) {
        if (cfg.memory_mode)
            earned = 3u;
        else if (tot_t == 0u || (uint32_t)section_on_time * 10u >= tot_t * 7u)
            earned = 2u;
    }
    stars.total_completed++;
    if (earned > stars.song_stars[song_idx])
        stars.song_stars[song_idx] = earned;
    last_earned_stars = earned;
    stars_dirty = 1;
}

/* A slot that gets another song (or none) starts over at 0 stars */
static void clear_song_stars(uint32_t song_idx)
{
    if (stars.song_stars[song_idx] == 0u)
        return;
    stars.song_stars[song_idx] = 0;
    stars_dirty = 1;
}

/* --- Finish a Learn / Echo / Finish-the-Line pass (called under lock) --- */
static void finish_play_pass_locked(void)
{
    uint16_t total = song_step_count(cfg.song);
    int full_done = (sec_start == 0 && sec_end >= total);
    int grew = 0;

    timing_armed = 0;
    late_alerted = 0;
    mem_revealed = 0;

    if (full_done)
        award_stars_locked(cfg.song, 1);

    if (cfg.pat_size == PAT_GROW && cfg.mode != MODE_FINISH) {
        if (section_mistakes == 0 && sec_end < total) {
            grow_lvl++;
            refresh_section_locked();
            grew = 1;
            pass_event = PASS_GREW;
        } else if (section_mistakes > 0) {
            pass_event = PASS_RETRY;
        } else {
            pass_event = PASS_STAR;
            if (cfg.loop_sec) {
                grow_lvl = 0;
                refresh_section_locked();
            }
        }
    } else if (section_mistakes == 0) {
        pass_event = full_done ? PASS_STAR : PASS_DONE;
    } else {
        pass_event = PASS_RETRY;
    }

    if (section_mistakes == 0 && (full_done || grew)) {
        celebrate_step = 1;
        celebrate_ms = 220u;
    } else if (section_mistakes == 0) {
        celebrate_step = 3;
        celebrate_ms = 180u;
    }

    if (grew || cfg.loop_sec) {
        play_state = PLAY_PASS_DONE;
        play_timer_ms = (full_done && section_mistakes == 0) ? 950u : 650u;
        pass_next_state = (cfg.mode == MODE_ECHO) ? PLAY_ECHO_DEMO :
                          (cfg.mode == MODE_FINISH) ? PLAY_FINISH_DEMO : PLAY_LEARN;
        play_step = sec_start;
        if (cfg.mode == MODE_FINISH)
            finish_phrase_end = song_next_phrase_end(cfg.song, sec_start, sec_end);
    } else {
        play_state = PLAY_IDLE;
        play_step = sec_start;
    }
    ui_need_redraw = 1;
}

static void free_trail_on_locked(uint8_t note, uint32_t now)
{
    free_trail_t *t = &free_trails[free_trail_wr++ % NFREE_TRAILS];
    t->active = 1;
    t->held = 1;
    t->note = note;
    t->start_ms = now;
    t->end_ms = now;
}

static void free_trail_off_locked(uint8_t note, uint32_t now)
{
    uint32_t i;
    for (i = 0; i < NFREE_TRAILS; i++) {
        if (free_trails[i].active && free_trails[i].held && free_trails[i].note == note) {
            free_trails[i].held = 0;
            free_trails[i].end_ms = now;
        }
    }
}

/* --- Piano Note On / Off (with Sculpted Voices, Chords, Alerts, Memorize, Finish, Simon, Duet, Rec) --- */
static void piano_note_on_ex(uint8_t note, uint8_t vel, uint8_t send_midi, uint8_t from_ext)
{
    uint32_t f;
    uint32_t now = plat_ms();
    int use_duet;
    if (note > 127u)
        return;
    if (vel == 0)
        vel = 100;
    touch_activity();
    f = lock_enter();
    if (play_state == PLAY_IDLE)
        free_trail_on_locked(note, now);

    use_duet = (from_ext && cfg.duet_mode > 0u);
    if (use_duet) {
        /* Duet mode: external keyboard (CME Xkey) plays warm companion voice on Ch 3 */
        if (duet_held[note] || duet_rel_ms[note])
            eas_raw(0x83u, note, 0u);
        duet_held[note] = 1;
        duet_rel_ms[note] = 0;
        eas_raw(0x93u, note, vel);
        last_played_note = (int16_t)note;
        lock_leave(f);
        ui_need_redraw = 1;
        return;
    }

    if (note_held[note] || note_rel_ms[note])
        voice_note_off_locked(note);
    note_held[note] = 1;
    note_rel_ms[note] = 0;
    voice_note_on_locked(note, vel);
    rec_capture_locked(note, vel);
    last_played_note = (int16_t)note;

    /* 1. Simon Says interactive round */
    if (play_state == PLAY_SIMON_WAIT) {
        int16_t target = active_target_note();
        if (target >= 0 && (int16_t)note == target) {
            wrong_flash_ms = 0;
            wrong_note = -1;
            correct_flash_ms = 270u;
            mem_revealed = 0;
            cur_streak++;
            if (cur_streak > stars.best_streak && stars.best_streak < 255u) {
                stars.best_streak = (uint8_t)cur_streak;
                stars_dirty = 1;
            }
            if (simon_pos == 0u || simon_pos + 1u == simon_len)
                play_backing_chord_locked(note);
            simon_pos++;
            if (simon_pos >= simon_len) {
                /* Round cleared! Update best score & add 1 more note! */
                if (simon_len > stars.simon_best) {
                    stars.simon_best = simon_len;
                    stars_dirty = 1;
                }
                celebrate_step = 3;
                celebrate_ms = 160u;
                if (simon_len < SIMON_MAX_LEN) {
                    simon_seq[simon_len] = simon_pick_note();
                    simon_len++;
                }
                simon_pos = 0;
                simon_misses = 0;
                pass_event = PASS_SIMON_UP;
                play_state = PLAY_PASS_DONE;
                play_timer_ms = 680u;
                pass_next_state = PLAY_SIMON_DEMO;
            }
            ui_need_redraw = 1;
        } else if (target >= 0) {
            wrong_note = (int16_t)note;
            wrong_flash_ms = 700u;
            cur_streak = 0;
            section_mistakes++;
            simon_misses++;
            mem_revealed = 1;            /* show the right key! */
            alert_wrong_sound_locked();
            if (simon_misses >= 3u) {
                pass_event = PASS_SIMON_OVER;
                simon_len = 1;
                simon_pos = 0;
                simon_misses = 0;
                simon_seq[0] = simon_pick_note();
                play_state = PLAY_PASS_DONE;
                play_timer_ms = 900u;
                pass_next_state = PLAY_SIMON_DEMO;
            }
            ui_need_redraw = 1;
        }
    }
    /* 2. Finish-the-Line punchline note */
    else if (play_state == PLAY_FINISH_WAIT) {
        int16_t target = song_step_note(cfg.song, play_step);
        if (target >= 0 && (int16_t)note == target) {
            wrong_flash_ms = 0;
            wrong_note = -1;
            correct_flash_ms = 270u;
            mem_revealed = 0;
            cur_streak++;
            play_backing_chord_locked(note);
            play_step++;
            if (play_step >= sec_end) {
                finish_play_pass_locked();
            } else {
                /* Advance to next phrase lead-in! */
                finish_phrase_end = song_next_phrase_end(cfg.song, play_step, sec_end);
                play_state = PLAY_FINISH_DEMO;
                play_timer_ms = 420u;
            }
            ui_need_redraw = 1;
        } else if (target >= 0) {
            wrong_note = (int16_t)note;
            wrong_flash_ms = 700u;
            cur_streak = 0;
            section_mistakes++;
            if (cfg.memory_mode)
                mem_revealed = 1;
            alert_wrong_sound_locked();
            ui_need_redraw = 1;
        }
    }
    /* 3. Learn Mode & Echo Your-Turn */
    else if (play_state == PLAY_LEARN || play_state == PLAY_ECHO_WAIT) {
        int16_t target = song_step_note(cfg.song, play_step);
        if (target >= 0 && (int16_t)note == target) {
            uint16_t rel = (play_step >= sec_start) ? (uint16_t)(play_step - sec_start) : 0u;
            wrong_flash_ms = 0;
            wrong_note = -1;
            correct_flash_ms = 270u;
            mem_revealed = 0;
            cur_streak++;
            if (cur_streak > stars.best_streak && stars.best_streak < 255u) {
                stars.best_streak = (uint8_t)cur_streak;
                stars_dirty = 1;
            }

            /* Gentle backing chord on strong beats (every 3 notes, phrase start, or final note) */
            if (rel == 0u || (rel % 3u) == 0u || play_step + 1u == sec_end)
                play_backing_chord_locked(note);

            if (cfg.timing_mode != TIMING_OFF && timing_armed) {
                uint32_t elapsed = now - step_anchor_ms;
                uint32_t tol = timing_tol_ms(step_expected_ms);
                if (elapsed + tol < step_expected_ms) {
                    timing_status = TIME_EARLY;
                    timing_flash_ms = 750u;
                    timing_red_ms = 220u;
                    section_timing_misses++;
                    alert_timing_sound_locked();
                } else if (elapsed > step_expected_ms + tol) {
                    timing_status = TIME_LATE;
                    timing_flash_ms = 750u;
                    timing_red_ms = 220u;
                    section_timing_misses++;
                    if (!late_alerted)
                        alert_timing_sound_locked();
                } else {
                    timing_status = TIME_GOOD;
                    timing_flash_ms = 600u;
                    section_on_time++;
                }
            }

            if (play_step + 1u < sec_end) {
                step_expected_ms = song_step_dur_ms(cfg.song, play_step);
                fall_step_dur_ms = step_expected_ms;
                fall_step_ms = now;
                step_anchor_ms = now;
                timing_armed = 1;
                late_alerted = 0;
                play_step++;
            } else {
                play_step = sec_end;
                finish_play_pass_locked();
            }
            ui_need_redraw = 1;
        } else if (target >= 0) {
            wrong_note = (int16_t)note;
            wrong_flash_ms = 700u;
            cur_streak = 0;
            section_mistakes++;
            if (cfg.memory_mode)
                mem_revealed = 1;
            alert_wrong_sound_locked();
            ui_need_redraw = 1;
        }
    }
    lock_leave(f);

    if (send_midi)
        plat_midi_send(0x09u | (0x90u << 8) | ((uint32_t)note << 16) | ((uint32_t)vel << 24), TO_USB | TO_BLE);
}

static void piano_note_on(uint8_t note, uint8_t vel, uint8_t send_midi)
{
    piano_note_on_ex(note, vel, send_midi, 0u);
}

static void piano_note_off_ex(uint8_t note, uint8_t send_midi, uint8_t from_ext)
{
    uint32_t f;
    uint16_t sus;
    if (note > 127u)
        return;
    f = lock_enter();
    free_trail_off_locked(note, plat_ms());
    sus = SUSTAIN_MS[cfg.sustain_idx < NSUSTAIN ? cfg.sustain_idx : DEFAULT_SUSTAIN_IDX];
    if (from_ext && duet_held[note]) {   /* by how it was played: Duet may have been switched meanwhile */
        duet_held[note] = 0;
        if (sus == 0u) {
            duet_rel_ms[note] = 0;
            eas_raw(0x83u, note, 0u);
        } else {
            duet_rel_ms[note] = sus;
        }
        lock_leave(f);
        return;
    }
    note_held[note] = 0;
    rec_capture_locked(note, 0);
    if (sus == 0u) {
        note_rel_ms[note] = 0;
        voice_note_off_locked(note);
    } else {
        note_rel_ms[note] = sus;
    }
    lock_leave(f);

    if (send_midi)
        plat_midi_send(0x08u | (0x80u << 8) | ((uint32_t)note << 16), TO_USB | TO_BLE);
}

static void piano_note_off(uint8_t note, uint8_t send_midi)
{
    piano_note_off_ex(note, send_midi, 0u);
}

/* --- Transport controls (main loop) --- */
static void transport_stop(void)
{
    uint32_t f = lock_enter();
    play_state = PLAY_IDLE;
    refresh_section_locked();
    play_step = sec_start;
    play_timer_ms = 0;
    celebrate_step = 0;
    celebrate_ms = 0;
    pass_event = PASS_NONE;
    reset_pass_feedback_locked();
    clear_all_notes_locked();
    lock_leave(f);
    ui_need_redraw = 1;
}

static void transport_start(void)
{
    uint32_t f;
    uint16_t n = song_step_count(cfg.song);
    if (rec_state != REC_OFF)
        return;
    if (cfg.mode != MODE_SIMON && n == 0) {
        app_say("EMPTY SLOT", "PRESS REC FIRST");
        return;
    }
    touch_activity();
    f = lock_enter();
    clear_all_notes_locked();
    refresh_section_locked();
    reset_pass_feedback_locked();
    cur_streak = 0;
    celebrate_step = 0;
    celebrate_ms = 0;
    pass_event = PASS_NONE;
    if (cfg.metronome)
        metronome_reset_locked();

    if (cfg.mode == MODE_SIMON) {
        simon_len = 1;
        simon_pos = 0;
        simon_misses = 0;
        simon_seq[0] = simon_pick_note();
        play_state = PLAY_SIMON_DEMO;
        play_timer_ms = 120u;
    } else if (cfg.mode == MODE_FINISH) {
        play_step = sec_start;
        finish_phrase_end = song_next_phrase_end(cfg.song, sec_start, sec_end);
        if (finish_phrase_end <= sec_start + 1u) {
            play_state = PLAY_FINISH_WAIT;
            pass_event = PASS_FINISH_IT;
        } else {
            play_state = PLAY_FINISH_DEMO;
            play_timer_ms = 20u;
        }
    } else if (cfg.mode == MODE_LEARN) {
        play_state = PLAY_LEARN;
        play_step = sec_start;
        play_timer_ms = 0;
    } else if (cfg.mode == MODE_ECHO) {
        play_state = PLAY_ECHO_DEMO;
        play_step = sec_start;
        play_timer_ms = 10u;
    } else if (song_is_rec(cfg.song) && cfg.pat_size == PAT_FULL) {
        play_state = PLAY_REC_PLAY;
        play_step = 0;
        play_timer_ms = 10u;
    } else {
        play_state = PLAY_DEMO;
        play_step = sec_start;
        play_timer_ms = 10u;
    }
    lock_leave(f);
    ui_need_redraw = 1;
}

static void rec_start(void)
{
    uint32_t f;
    transport_stop();
    touch_activity();
    f = lock_enter();
    rec_work.magic = REC_MAGIC;
    rec_work.count = 0;
    rec_work.voice = cfg.voice;
    rec_work.rsv = 0;
    rec_state = REC_ARMED;
    lock_leave(f);
    app_say("REC READY", "PLAY ANY KEY");
    ui_need_redraw = 1;
}

static void rec_stop_and_save(void)
{
    uint32_t f;
    uint8_t slot = cfg.rec_slot < NREC_SLOTS ? cfg.rec_slot : 0u;
    uint16_t cnt;
    f = lock_enter();
    rec_state = REC_OFF;
    cnt = rec_work.count;
    if (cnt > 0)
        rec_slots[slot] = rec_work;
    lock_leave(f);

    if (cnt > 0) {
        int ok = plat_store_save((uint32_t)(OBJ_REC0 + slot), &rec_slots[slot], sizeof rec_slots[slot]);
        cfg.song = (uint8_t)(REC_SONG_BASE + slot);
        clear_song_stars(cfg.song);
        sec_idx = 0;
        grow_lvl = 0;
        f = lock_enter();
        refresh_section_locked();
        lock_leave(f);
        cfg_dirty = 1;
        app_say(ok == 0 ? "REC SAVED" : "REC IN RAM", "PRESS PLAY");
    } else {
        app_say("REC STOPPED", "NO NOTES");
    }
    ui_need_redraw = 1;
}

static void rec_clear_slot(uint8_t slot)
{
    uint32_t f;
    if (slot >= NREC_SLOTS)
        return;
    transport_stop();
    f = lock_enter();
    rec_slots[slot].magic = 0;
    rec_slots[slot].count = 0;
    refresh_section_locked();
    lock_leave(f);
    clear_song_stars(REC_SONG_BASE + slot);
    plat_store_save((uint32_t)(OBJ_REC0 + slot), &rec_slots[slot], sizeof rec_slots[slot]);
    app_say("SLOT CLEARED", "");
    ui_need_redraw = 1;
}

/* --- SysEx Companion Protocol (F0 7D 'L' 'K' <cmd> ... F7) --- */
static int engine_sysex(const uint8_t *p, uint32_t n)
{
    uint8_t reply[256];
    if (n < 4u || p[0] != 0x7Du || p[1] != 'L' || p[2] != 'K')
        return 0;
    touch_activity();

    switch (p[3]) {
    case 0x01u: {                        /* PING / INFO */
        uint16_t cmask = 0;
        uint8_t i;
        uint32_t total_st = 0;
        for (i = 0; i < NCUSTOM_SONGS; i++) {
            const custom_song_t *c = custom_song_get(i);
            if (c && c->count > 0)
                cmask |= (uint16_t)(1u << i);
        }
        for (i = 0; i < TOTAL_SONGS && i < 64u; i++)
            total_st += stars.song_stars[i];
        reply[0] = 0xF0u; reply[1] = 0x7Du; reply[2] = 'L'; reply[3] = 'K'; reply[4] = 0x01u;
        reply[5] = 2u;                   /* protocol v2 */
        reply[6] = (uint8_t)(cmask & 0x7Fu);
        reply[7] = (uint8_t)((cmask >> 7) & 0x7Fu);
        reply[8] = (uint8_t)((cmask >> 14) & 0x03u);
        for (i = 0; i < NREC_SLOTS; i++) {
            uint16_t rn = rec_note_on_count(i);
            reply[9u + i] = (uint8_t)(rn > 127u ? 127u : rn);
        }
        reply[13] = (uint8_t)(stars.simon_best & 0x7Fu);
        reply[14] = (uint8_t)(total_st & 0x7Fu);
        reply[15] = (uint8_t)((total_st >> 7) & 0x7Fu);
        reply[16] = 0xF7u;
        plat_sysex_send(reply, 17u);
        return 1;
    }
    case 0x02u: {                        /* UPLOAD_SONG */
        /* p[4]=slot(0..15), p[5]=bpm/2 (25..80 -> 50..160), p[6]=icon, p[7..22]=title[16], p[23]=count, p[24..]=note,dur pairs */
        uint8_t slot, cnt, bank, idx, i;
        uint32_t bpm;
        custom_song_t *cs;
        if (n < 26u)
            return 1;
        slot = p[4];
        cnt = p[23];
        if (slot >= NCUSTOM_SONGS || cnt == 0u || cnt > CUSTOM_MAX_NOTES)
            return 1;
        if (n < 24u + (uint32_t)cnt * 2u)
            return 1;
        bank = (uint8_t)(slot / NCUSTOM_PER_BANK);
        idx = (uint8_t)(slot % NCUSTOM_PER_BANK);
        transport_stop();
        if (custom_banks[bank].magic != CUST_MAGIC) {
            uint32_t j;
            custom_banks[bank].magic = CUST_MAGIC;
            for (j = 0; j < NCUSTOM_PER_BANK; j++)
                custom_banks[bank].songs[j].count = 0;
        }
        cs = &custom_banks[bank].songs[idx];
        bpm = (uint32_t)p[5] * 2u;
        if (bpm < 50u) bpm = 50u;
        if (bpm > 160u) bpm = 160u;
        cs->bpm = (uint8_t)bpm;
        cs->icon = (uint8_t)(p[6] < NICONS ? p[6] : ICON_NOTE);
        cs->count = cnt;
        for (i = 0; i < 16u; i++) {
            uint8_t ch = p[7u + i];
            cs->title[i] = (ch >= 32u && ch < 127u) ? (char)ch : 0;
        }
        cs->title[16] = 0;
        /* Trim trailing spaces */
        for (i = 16u; i > 0u; i--) {
            if (cs->title[i - 1u] == ' ' || cs->title[i - 1u] == 0)
                cs->title[i - 1u] = 0;
            else
                break;
        }
        for (i = 0; i < cnt; i++) {
            uint8_t nt = p[24u + i * 2u];
            uint8_t dr = p[25u + i * 2u];
            if (nt < 53u) nt = 53u;
            if (nt > 79u) nt = 79u;
            if (dr < 1u) dr = 2u;
            if (dr > 8u) dr = 8u;
            cs->notes[i] = nt;
            cs->durs[i] = dr;
        }
        plat_store_save((uint32_t)(OBJ_CUSTOM0 + bank), &custom_banks[bank], sizeof custom_banks[bank]);
        clear_song_stars(CUSTOM_SONG_BASE + slot);
        cfg.song = (uint8_t)(CUSTOM_SONG_BASE + slot);
        cfg.tempo = cs->bpm;
        sec_idx = 0;
        grow_lvl = 0;
        refresh_section_locked();
        app_say("SONG SAVED", cs->title[0] ? cs->title : "CUSTOM");
        ui_need_redraw = 1;
        reply[0] = 0xF0u; reply[1] = 0x7Du; reply[2] = 'L'; reply[3] = 'K';
        reply[4] = 0x02u; reply[5] = slot; reply[6] = 0x00u; reply[7] = 0xF7u;
        plat_sysex_send(reply, 8u);
        return 1;
    }
    case 0x03u: {                        /* DELETE_SONG */
        uint8_t slot, bank, idx;
        if (n < 5u || p[4] >= NCUSTOM_SONGS)
            return 1;
        slot = p[4];
        bank = (uint8_t)(slot / NCUSTOM_PER_BANK);
        idx = (uint8_t)(slot % NCUSTOM_PER_BANK);
        transport_stop();
        if (custom_banks[bank].magic == CUST_MAGIC) {
            custom_banks[bank].songs[idx].count = 0;
            plat_store_save((uint32_t)(OBJ_CUSTOM0 + bank), &custom_banks[bank], sizeof custom_banks[bank]);
        }
        clear_song_stars(CUSTOM_SONG_BASE + slot);
        if (cfg.song == CUSTOM_SONG_BASE + slot)
            cfg.song = 0;
        refresh_section_locked();
        app_say("SONG DELETED", "");
        ui_need_redraw = 1;
        reply[0] = 0xF0u; reply[1] = 0x7Du; reply[2] = 'L'; reply[3] = 'K';
        reply[4] = 0x03u; reply[5] = slot; reply[6] = 0x00u; reply[7] = 0xF7u;
        plat_sysex_send(reply, 8u);
        return 1;
    }
    case 0x04u: {                        /* GET_REC (stream events of recording slot 0..3) */
        uint8_t slot;
        const rec_slot_t *r;
        uint16_t total, chunk, nchunks, i;
        if (n < 5u || p[4] >= NREC_SLOTS)
            return 1;
        slot = p[4];
        r = &rec_slots[slot];
        total = (r->magic == REC_MAGIC && r->count <= REC_MAX_EVENTS) ? r->count : 0u;
        nchunks = total ? (uint16_t)((total + 31u) / 32u) : 1u;
        for (chunk = 0; chunk < nchunks; chunk++) {
            uint16_t start = (uint16_t)(chunk * 32u);
            uint16_t end = (uint16_t)(start + 32u);
            uint32_t pos = 0;
            if (end > total) end = total;
            reply[pos++] = 0xF0u; reply[pos++] = 0x7Du; reply[pos++] = 'L'; reply[pos++] = 'K';
            reply[pos++] = 0x04u;
            reply[pos++] = slot;
            reply[pos++] = (uint8_t)chunk;
            reply[pos++] = (uint8_t)nchunks;
            reply[pos++] = (uint8_t)(r->voice < NVOICES ? VOICES[r->voice].gm_prog : 0u);
            for (i = start; i < end; i++) {
                uint16_t dt = r->ev[i].dt_ms;
                reply[pos++] = (uint8_t)(dt & 0x7Fu);
                reply[pos++] = (uint8_t)((dt >> 7) & 0x7Fu);
                reply[pos++] = (uint8_t)((dt >> 14) & 0x03u);
                reply[pos++] = (uint8_t)(r->ev[i].note & 0x7Fu);
                reply[pos++] = (uint8_t)(r->ev[i].vel & 0x7Fu);
            }
            reply[pos++] = 0xF7u;
            plat_sysex_send(reply, pos);
        }
        return 1;
    }
    case 0x05u: {                        /* GET_STARS */
        uint32_t pos = 0, i;
        reply[pos++] = 0xF0u; reply[pos++] = 0x7Du; reply[pos++] = 'L'; reply[pos++] = 'K';
        reply[pos++] = 0x05u;
        reply[pos++] = (uint8_t)(stars.simon_best & 0x7Fu);
        reply[pos++] = (uint8_t)(stars.best_streak > 127u ? 127u : stars.best_streak);
        for (i = 0; i < TOTAL_SONGS && i < 64u; i++)
            reply[pos++] = (uint8_t)(stars.song_stars[i] & 0x03u);
        reply[pos++] = 0xF7u;
        plat_sysex_send(reply, pos);
        return 1;
    }
    default:
        return 0;
    }
}

/* --- Incoming MIDI from Bluetooth, USB, and TRS --- */
static void poll_midi_in(void)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu;
        uint32_t d1 = (pkt >> 16) & 0x7Fu;
        uint32_t d2 = (pkt >> 24) & 0x7Fu;
        uint32_t hi = st & 0xF0u;
        uint32_t ch = st & 0x0Fu;
        if (st == 0xF8u || st == 0xFEu)
            continue;
        touch_activity();

        /* Ch 16 (index 15): remote FM-1 panel buttons & knobs over USB / Bluetooth MIDI */
        if (ch == MIDI_CTL_CH) {
            if (hi == 0x90u && d2 > 0u && d1 < NB) {
                midi_btn_press |= 1u << d1;
                ui_need_redraw = 1;
            } else if (hi == 0xB0u && d1 >= MIDI_CC_ENC0 && d1 < MIDI_CC_ENC0 + NE) {
                int32_t delta = (int32_t)d2 - 64;
                if (delta != 0) {
                    midi_enc_delta[d1 - MIDI_CC_ENC0] += delta;
                    ui_need_redraw = 1;
                }
            } else if (hi == 0xB0u && d1 == 64u) {
                uint32_t f = lock_enter();
                sustain_pedal_locked(d2);
                lock_leave(f);
            }
            continue;
        }

        /* Ch 1..15: external MIDI keyboards (CME Xkey 37/Air, stock FM-1 V14/V15/V16, etc.) */
        if (hi == 0x90u && d2 > 0u) {
            piano_note_on_ex((uint8_t)d1, (uint8_t)d2, 0u, 1u);
        } else if (hi == 0x80u || (hi == 0x90u && d2 == 0u)) {
            piano_note_off_ex((uint8_t)d1, 0u, 1u);
        } else if (hi == 0xC0u) {
            uint32_t vi;
            uint8_t found = (uint8_t)(d1 % NVOICES);
            for (vi = 0; vi < NVOICES; vi++) {
                if (VOICES[vi].gm_prog == d1 && VOICES[vi].flags == VFLAG_PLAIN) {
                    found = (uint8_t)vi;
                    break;
                }
            }
            cfg.voice = found;
            apply_voice(cfg.voice);
            ui_need_redraw = 1;
        } else if (hi == 0xB0u) {
            if (d1 == 64u) {
                uint32_t f = lock_enter();
                sustain_pedal_locked(d2);
                lock_leave(f);
            } else if (d1 == 120u || d1 == 123u) {
                clear_all_notes();
            }
        }
    }
}

/* --- 1 kHz Engine Tick (runs from platform timer ISR) --- */
void engine_tick_1khz(void)
{
    uint32_t i;
    uint32_t now = plat_ms();

    /* 1. Per-note default sustain release countdowns (main voice + duet voice + backing chords) */
    for (i = 0; i < 128u; i++) {
        if (note_rel_ms[i] > 0u) {
            if (--note_rel_ms[i] == 0u && !note_held[i])
                voice_note_off_locked((uint8_t)i);
        }
        if (duet_rel_ms[i] > 0u) {
            if (--duet_rel_ms[i] == 0u && !duet_held[i])
                eas_raw(0x83u, i, 0u);
        }
    }
    if (chord_rel_ms > 0u) {
        if (--chord_rel_ms == 0u)
            clear_chord_locked();
    }

    /* 2. Visual alert & celebratory flash countdowns */
    if (wrong_flash_ms > 0u) {
        if (--wrong_flash_ms == 0u) {
            wrong_note = -1;
            ui_need_redraw = 1;
        }
    }
    if (correct_flash_ms > 0u) {
        if (--correct_flash_ms == 0u)
            ui_need_redraw = 1;
    }
    if (timing_flash_ms > 0u) {
        if (--timing_flash_ms == 0u) {
            timing_status = TIME_NONE;
            ui_need_redraw = 1;
        }
    }
    if (timing_red_ms > 0u)
        timing_red_ms--;

    /* 3. Woodblock Metronome */
    if (cfg.metronome) {
        if (metro_led_ms > 0u) {
            if (--metro_led_ms == 0u)
                ui_need_redraw = 1;
        }
        if (metro_ms > 0u) {
            metro_ms--;
        } else {
            uint32_t bpm = cfg.tempo ? (uint32_t)cfg.tempo : 100u;
            uint32_t beat_ms = 60000u / bpm;
            metro_cur_beat = metro_beat;
            eas_raw(0x99u, metro_beat == 0u ? 76u : 77u, metro_beat == 0u ? 108u : 76u);
            metro_led_ms = metro_beat == 0u ? 130u : 85u;
            metro_beat = (uint8_t)((metro_beat + 1u) & 3u);
            metro_ms = beat_ms > 1u ? beat_ms - 1u : 1u;
            metro_ticks++;
            ui_need_redraw = 1;
        }
    } else {
        metro_led_ms = 0;
    }

    /* 4. Live "TOO SLOW!" timing alert while waiting for next note */
    if ((play_state == PLAY_LEARN || play_state == PLAY_ECHO_WAIT)
        && cfg.timing_mode != TIMING_OFF && timing_armed && !late_alerted) {
        uint32_t elapsed = now - step_anchor_ms;
        uint32_t tol = timing_tol_ms(step_expected_ms);
        if (elapsed > step_expected_ms + tol) {
            late_alerted = 1;
            timing_status = TIME_LATE;
            timing_flash_ms = 900u;
            timing_red_ms = 260u;
            alert_timing_sound_locked();
            ui_need_redraw = 1;
        }
    }

    /* 5. Celebration chime */
    if (celebrate_step > 0u) {
        static const uint8_t CHIME[4] = {N_C5, N_E5, N_G5, 84u};
        if (celebrate_ms > 0u) {
            celebrate_ms--;
        } else if (celebrate_step <= 4u) {
            uint8_t n = CHIME[celebrate_step - 1u];
            if (celebrate_step > 1u)
                eas_raw(0x80u, CHIME[celebrate_step - 2u], 0u);
            eas_raw(0x90u, n, 92u);
            celebrate_step++;
            celebrate_ms = (celebrate_step == 5u) ? 400u : 105u;
        } else {
            eas_raw(0x80u, CHIME[3], 0u);
            celebrate_step = 0;
        }
    }

    /* 6. Auto-Play for DEMO, ECHO Listen-Phase, and FINISH-THE-LINE Lead-In */
    if (play_state == PLAY_DEMO || play_state == PLAY_ECHO_DEMO || play_state == PLAY_FINISH_DEMO) {
        if (demo_gate_ms > 0u) {
            if (--demo_gate_ms == 0u && demo_cur_note >= 0) {
                voice_note_off_locked((uint8_t)demo_cur_note);
                demo_held[demo_cur_note] = 0;
                demo_cur_note = -1;
                ui_need_redraw = 1;
            }
        }
        if (play_timer_ms > 0u) {
            play_timer_ms--;
        } else {
            uint16_t stop_at = (play_state == PLAY_FINISH_DEMO)
                               ? (uint16_t)(finish_phrase_end > 0u ? finish_phrase_end - 1u : 0u)
                               : sec_end;
            if (play_step >= stop_at) {
                if (demo_cur_note >= 0) {
                    voice_note_off_locked((uint8_t)demo_cur_note);
                    demo_held[demo_cur_note] = 0;
                    demo_cur_note = -1;
                }
                if (play_state == PLAY_FINISH_DEMO) {
                    /* Hand over to child for the final punchline note! */
                    play_state = PLAY_FINISH_WAIT;
                    pass_event = PASS_FINISH_IT;
                } else if (play_state == PLAY_ECHO_DEMO) {
                    uint32_t bpm = cfg.tempo ? (uint32_t)cfg.tempo : 100u;
                    uint32_t gap = 60000u / bpm;
                    if (gap < 350u) gap = 350u;
                    if (gap > 750u) gap = 750u;
                    play_state = PLAY_ECHO_GAP;
                    play_step = sec_start;
                    play_timer_ms = gap;
                    pass_event = PASS_YOUR_TURN;
                } else if (cfg.loop_sec && cfg.pat_size != PAT_FULL) {
                    play_state = PLAY_PASS_DONE;
                    play_timer_ms = 550u;
                    pass_next_state = PLAY_DEMO;
                    play_step = sec_start;
                } else {
                    play_state = PLAY_IDLE;
                    play_step = sec_start;
                }
                ui_need_redraw = 1;
            } else {
                int16_t n = song_step_note(cfg.song, play_step);
                uint32_t step_ms = song_step_dur_ms(cfg.song, play_step);
                uint32_t gate = (step_ms * 82u) / 100u;
                uint16_t rel = (play_step >= sec_start) ? (uint16_t)(play_step - sec_start) : 0u;
                if (gate < 60u) gate = 60u;
                if (demo_cur_note >= 0) {
                    voice_note_off_locked((uint8_t)demo_cur_note);
                    demo_held[demo_cur_note] = 0;
                }
                if (n >= 0 && n < 128) {
                    voice_note_on_locked((uint8_t)n, 104u);
                    if (rel == 0u || (rel % 4u) == 0u)
                        play_backing_chord_locked((uint8_t)n);
                    demo_held[n] = 1;
                    demo_cur_note = n;
                    demo_gate_ms = (uint16_t)(gate > 65000u ? 65000u : gate);
                }
                demo_step_dur_ms = step_ms;
                play_timer_ms = step_ms;
                play_step++;
                ui_need_redraw = 1;
            }
        }
    }

    /* 7. Simon Says Demo Phase */
    if (play_state == PLAY_SIMON_DEMO) {
        if (demo_gate_ms > 0u) {
            if (--demo_gate_ms == 0u && demo_cur_note >= 0) {
                voice_note_off_locked((uint8_t)demo_cur_note);
                demo_held[demo_cur_note] = 0;
                demo_cur_note = -1;
                ui_need_redraw = 1;
            }
        }
        if (play_timer_ms > 0u) {
            play_timer_ms--;
        } else if (simon_pos >= simon_len) {
            if (demo_cur_note >= 0) {
                voice_note_off_locked((uint8_t)demo_cur_note);
                demo_held[demo_cur_note] = 0;
                demo_cur_note = -1;
            }
            simon_pos = 0;
            play_state = PLAY_SIMON_GAP;
            play_timer_ms = 320u;
            pass_event = PASS_YOUR_TURN;
            ui_need_redraw = 1;
        } else {
            uint8_t n = simon_seq[simon_pos];
            uint32_t bpm = cfg.tempo ? (uint32_t)cfg.tempo : 100u;
            uint32_t step_ms = 56000u / bpm;
            if (step_ms < 280u) step_ms = 280u;
            if (step_ms > 680u) step_ms = 680u;
            if (demo_cur_note >= 0) {
                voice_note_off_locked((uint8_t)demo_cur_note);
                demo_held[demo_cur_note] = 0;
            }
            voice_note_on_locked(n, 108u);
            demo_held[n] = 1;
            demo_cur_note = (int16_t)n;
            demo_gate_ms = (uint16_t)((step_ms * 75u) / 100u);
            play_timer_ms = step_ms;
            simon_pos++;
            ui_need_redraw = 1;
        }
    }

    /* 8. Echo / Simon gap -> hand over to player ("YOUR TURN!") */
    if (play_state == PLAY_ECHO_GAP || play_state == PLAY_SIMON_GAP) {
        if (play_timer_ms > 0u) {
            play_timer_ms--;
        } else {
            int was_simon = (play_state == PLAY_SIMON_GAP);
            reset_pass_feedback_locked();
            play_state = was_simon ? PLAY_SIMON_WAIT : PLAY_ECHO_WAIT;
            play_step = sec_start;
            simon_pos = 0;
            ui_need_redraw = 1;
        }
    }

    /* 9. Pass-done pause -> repeat pattern / grow / next Simon round */
    if (play_state == PLAY_PASS_DONE) {
        if (play_timer_ms > 0u) {
            play_timer_ms--;
        } else {
            reset_pass_feedback_locked();
            play_state = pass_next_state;
            play_step = sec_start;
            simon_pos = 0;
            if (play_state == PLAY_FINISH_DEMO)
                finish_phrase_end = song_next_phrase_end(cfg.song, sec_start, sec_end);
            play_timer_ms = (play_state == PLAY_ECHO_DEMO || play_state == PLAY_DEMO
                             || play_state == PLAY_FINISH_DEMO || play_state == PLAY_SIMON_DEMO) ? 20u : 0u;
            if (cfg.metronome && (play_state == PLAY_ECHO_DEMO || play_state == PLAY_DEMO))
                metronome_reset_locked();
            ui_need_redraw = 1;
        }
    }

    /* 10. Playback of saved full recording slot (exact captured timing + LEDs!) */
    if (play_state == PLAY_REC_PLAY && song_is_rec(cfg.song)) {
        uint8_t slot = (uint8_t)(cfg.song - REC_SONG_BASE);
        const rec_slot_t *r = &rec_slots[slot];
        if (play_timer_ms > 0u) {
            play_timer_ms--;
        } else {
            while (play_step < r->count && play_step < REC_MAX_EVENTS) {
                const rec_ev_t *ev = &r->ev[play_step];
                if (ev->vel > 0u) {
                    voice_note_on_locked(ev->note, ev->vel);
                    demo_held[ev->note] = 1;
                    demo_cur_note = (int16_t)ev->note;
                } else {
                    voice_note_off_locked(ev->note);
                    demo_held[ev->note] = 0;
                }
                play_step++;
                ui_need_redraw = 1;
                if (play_step < r->count && play_step < REC_MAX_EVENTS) {
                    uint16_t next_dt = r->ev[play_step].dt_ms;
                    if (next_dt > 0u) {
                        play_timer_ms = next_dt;
                        break;
                    }
                }
            }
            if (play_step >= r->count || play_step >= REC_MAX_EVENTS) {
                clear_all_notes_locked();
                play_state = PLAY_IDLE;
                play_step = 0;
                ui_need_redraw = 1;
            }
        }
    }
}

/* --- Settings, Stars, Custom Songs & Recordings persistence --- */
static void config_defaults(void)
{
    cfg.magic = CFG_MAGIC;
    cfg.song = 0;
    cfg.voice = 0;
    cfg.mode = MODE_LEARN;
    cfg.sustain_idx = DEFAULT_SUSTAIN_IDX;
    cfg.tempo = 96;
    cfg.octave = 0;
    cfg.ble_off = 0;
    cfg.touch_vel = 0;
    cfg.rec_slot = 0;
    cfg.guide_next = 1;
    cfg.memory_mode = 0;
    cfg.metronome = 0;
    cfg.timing_mode = TIMING_EASY;
    cfg.pat_size = PAT_FULL;
    cfg.loop_sec = 1;
    cfg.wrong_sound = 1;
    cfg.chords = 1;                      /* gentle backing chords ON */
    cfg.color_stickers = 1;              /* rainbow sticker dots ON */
    cfg.duet_mode = 0;                   /* OFF by default (external MIDI shares piano or switch to Duet) */
    cfg.idle_anim = 1;                   /* gentle idle key wave ON */
    cfg.sleep_idx = DEFAULT_SLEEP_IDX;   /* 5m auto-dim backlight */
    cfg.classic_view = 0;                /* Falling Notes piano roll ON by default */
    cfg.rsv[0] = cfg.rsv[1] = 0;
    cfg_dirty = 0;
}

static void config_load(void)
{
    uint32_t i;
    int got = plat_store_load(OBJ_SETTINGS, &cfg, sizeof cfg);
    if (got >= 20 && cfg.magic == CFG_MAGIC_V1) {
        cfg.magic = CFG_MAGIC;
        if (cfg.mode == 2u) cfg.mode = MODE_FREE;
        cfg.memory_mode = 0;
        cfg.metronome = 0;
        cfg.timing_mode = TIMING_EASY;
        cfg.pat_size = PAT_FULL;
        cfg.loop_sec = 1;
        cfg.wrong_sound = 1;
        cfg.chords = 1;
        cfg.color_stickers = 1;
        cfg.duet_mode = 0;
        cfg.idle_anim = 1;
        cfg.sleep_idx = DEFAULT_SLEEP_IDX;
        cfg_dirty = 0;
    } else if (got >= 20 && cfg.magic == CFG_MAGIC_V2) {
        cfg.magic = CFG_MAGIC;
        if (cfg.mode == 3u) cfg.mode = MODE_FREE;
        if (cfg.song >= NSONGS && cfg.song < NSONGS + NREC_SLOTS)
            cfg.song = (uint8_t)(REC_SONG_BASE + (cfg.song - NSONGS));
        cfg.chords = 1;
        cfg.color_stickers = 1;
        cfg.duet_mode = 0;
        cfg.idle_anim = 1;
        cfg.sleep_idx = DEFAULT_SLEEP_IDX;
        cfg_dirty = 0;
    } else if (got != (int)sizeof cfg || cfg.magic != CFG_MAGIC) {
        config_defaults();
    } else {
        if (cfg.song >= TOTAL_SONGS) cfg.song = 0;
        if (cfg.voice >= NVOICES) cfg.voice = 0;
        if (cfg.mode >= NMODES) cfg.mode = MODE_LEARN;
        if (cfg.sustain_idx >= NSUSTAIN) cfg.sustain_idx = DEFAULT_SUSTAIN_IDX;
        if (cfg.tempo < 50u || cfg.tempo > 160u) cfg.tempo = 100u;
        if (cfg.octave < -2 || cfg.octave > 2) cfg.octave = 0;
        if (cfg.ble_off > 1u) cfg.ble_off = 0;
        if (cfg.touch_vel > 1u) cfg.touch_vel = 0;
        if (cfg.rec_slot >= NREC_SLOTS) cfg.rec_slot = 0;
        if (cfg.guide_next > 1u) cfg.guide_next = 1;
        if (cfg.memory_mode > 1u) cfg.memory_mode = 0;
        if (cfg.metronome > 1u) cfg.metronome = 0;
        if (cfg.timing_mode >= NTIMING) cfg.timing_mode = TIMING_EASY;
        if (cfg.pat_size >= NPATS) cfg.pat_size = PAT_FULL;
        if (cfg.loop_sec > 1u) cfg.loop_sec = 1;
        if (cfg.wrong_sound > 1u) cfg.wrong_sound = 1;
        if (cfg.chords > 1u) cfg.chords = 1;
        if (cfg.color_stickers > 1u) cfg.color_stickers = 1;
        if (cfg.duet_mode >= NDUET_MODES) cfg.duet_mode = 0;
        if (cfg.idle_anim > 1u) cfg.idle_anim = 1;
        if (cfg.sleep_idx >= NSLEEP) cfg.sleep_idx = DEFAULT_SLEEP_IDX;
        cfg_dirty = 0;
    }

    for (i = 0; i < NREC_SLOTS; i++) {
        if (plat_store_load((uint32_t)(OBJ_REC0 + i), &rec_slots[i], sizeof rec_slots[i])
                != (int)sizeof rec_slots[i]
            || rec_slots[i].magic != REC_MAGIC
            || rec_slots[i].count > REC_MAX_EVENTS) {
            rec_slots[i].magic = 0;
            rec_slots[i].count = 0;
            rec_slots[i].voice = 0;
        }
    }

    if (plat_store_load(OBJ_STARS, &stars, sizeof stars) != (int)sizeof stars
        || stars.magic != STARS_MAGIC) {
        stars.magic = STARS_MAGIC;
        stars.simon_best = 0;
        stars.best_streak = 0;
        stars.total_completed = 0;
        for (i = 0; i < 64u; i++)
            stars.song_stars[i] = 0;
    }
    stars_dirty = 0;

    for (i = 0; i < NCUSTOM_BANKS; i++) {
        if (plat_store_load((uint32_t)(OBJ_CUSTOM0 + i), &custom_banks[i], sizeof custom_banks[i])
                != (int)sizeof custom_banks[i]
            || custom_banks[i].magic != CUST_MAGIC) {
            uint32_t j;
            custom_banks[i].magic = 0;
            for (j = 0; j < NCUSTOM_PER_BANK; j++)
                custom_banks[i].songs[j].count = 0;
        }
    }

    sec_idx = 0;
    grow_lvl = 0;
    last_activity_ms = plat_ms();
    is_asleep = 0;
    refresh_section_locked();
}

static int config_save(void)
{
    int r = plat_store_save(OBJ_SETTINGS, &cfg, sizeof cfg);
    if (r == 0)
        cfg_dirty = 0;
    return r;
}

static void stars_flush_if_dirty(void)
{
    if (!stars_dirty)
        return;
    stars_dirty = 0;
    plat_store_save(OBJ_STARS, &stars, sizeof stars);
}
